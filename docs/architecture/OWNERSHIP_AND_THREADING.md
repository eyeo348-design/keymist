# Ownership and Threading Rules

**Status: architectural rules document.** This document establishes the mandatory
ownership and threading policy for Keymist. It is derived from the existing
implementation and applies to all future Core, application, UI, project,
timeline, media, playback, preview, audio, and rendering work.

It does not introduce a new playback, rendering, or media-processing engine.
Systems that do not exist yet (decoding, preview, export, audio) are described
as future requirements only.

## Related documentation

- [Architecture overview](overview.md)
- [Module communication](MODULE_COMMUNICATION.md)
- [Module dependencies](MODULE_DEPENDENCIES.md)
- [Module interfaces](MODULE_INTERFACES.md)
- [Application lifecycle](APPLICATION_LIFECYCLE.md)
- [Application services](APPLICATION_SERVICES.md)
- [Command system](COMMAND_SYSTEM.md)
- [Error handling](ERROR_HANDLING.md)
- [Logging system](LOGGING_SYSTEM.md)
- [Media probing](MEDIA_PROBING.md)
- [Event system](EVENT_SYSTEM.md) — deliberately deferred; no event bus exists

---

## 1. Ownership philosophy

Keymist's ownership model is **explicit, acyclic, and single-owner where
possible**. The following principles apply everywhere:

| Principle | Rule |
|-----------|------|
| **Explicit ownership** | Every dynamically allocated object has exactly one logical owner at any time. Ownership is expressed in code through `std::unique_ptr`, Qt parent-child ownership, or composition by value — never through convention alone. |
| **No global state** | No service locator, dependency-injection container, global registry accessor, or application-wide singleton. Dependencies are passed explicitly through constructors or small interfaces. |
| **Acyclic ownership** | Object graphs must not contain ownership cycles. If two objects need to refer to each other, one owns and the other observes (raw pointer, `std::weak_ptr`, or non-owning reference). |
| **Lifetime follows containment** | A child cannot outlive its owner by design. Destruction order is deterministic: reverse of construction order, or reverse of initialization order for lifecycle steps. |
| **No hidden allocation** | RAII wrappers own external resources (FFmpeg contexts, file handles, sockets). Allocation and release functions are paired at the wrapper boundary. |
| **Failures do not leak** | Constructors that partially fail must leave no owned resources behind; smart pointers and containers handle this automatically. Manual `new`/`delete` is avoided outside Qt's ownership model. |

## 2. Ownership hierarchy

```text
main()
  |
  v
Application (QApplication, Qt)
  |-- ApplicationLifecycle      state machine, ordered startup, cleanup stack
  |-- ApplicationPaths          resolved once at startup
  |-- ConfigurationService      unique_ptr; Qt Core adapter over keymist.ini
  |-- ApplicationServices       unique_ptr; Qt-free composition aggregate
  |   |-- ProjectSession        owns active ProjectDocument + dirty state
  |   |-- ProbeService          owns worker pool + bounded queue + cache
  |   |-- MediaImportService    borrows ProjectSession + ProbeService
  |   |-- TimelineService       borrows ProjectSession
  |-- CommandRegistry           unique_ptr; Qt-free command definitions
  |-- ui::MainWindow            unique_ptr; Qt Widgets presentation shell
  |   |-- Workspace             unique_ptr; dock panels + layout state
  |   |-- CommandAction*        Qt-parented to window; reads registry, no behavior
  |   |-- QMenu / QToolBar      Qt-parented to window or menu bar
  |   `-- QDockWidget*          Qt-parented to main window dock areas
  `-- Logger                    process-wide facade; initialized early, shut down last
```

| Layer | Owns | Never owns |
|-------|------|------------|
| `core` | value types, errors, logging, UUIDs, timebase, frame-rate | Qt, UI, project, application, services |
| `media` | media sources, probe cache, probe workers | project, timeline, UI, application |
| `project` | ProjectDocument, sequences, tracks, clips, media library, edits | project_io, services, UI |
| `project_io` | serialization state during load/save (temporary only) | domain values after construction |
| `application` | ProjectSession, ProbeService, MediaImportService, TimelineService, settings draft | domain models after construction, Qt widgets |
| `commands` | command IDs, metadata, availability, shortcuts, registry state | command behavior, service instances |
| `ui` | widgets, docks, actions, layout, presentation state | command behavior, domain data, settings storage |
| `app` | composition root, executable, lifecycle, window | domain logic, module internals |

## 3. C++ ownership rules

### 3.1 Smart pointer defaults

| Situation | Mandatory default | Exception |
|-----------|-------------------|-----------|
| Exclusive dynamic ownership | `std::unique_ptr<T>` | None; shared ownership must be justified and documented |
| Observing a shared object without extending lifetime | `std::weak_ptr<T>` | Raw non-owning pointer when the observed object's lifetime is known to exceed all observers |
| Non-owning reference to an object guaranteed to outlive the user | `T &` or `T *` (non-owning) | Never use raw pointers to represent unclear ownership |
| Lightweight data passed around | By value (`T`) | Large buffers or polymorphic objects |
| Multiple genuine co-owners | `std::shared_ptr<T>` | Only when lifetime is genuinely shared and no single owner can be identified |
| Custom release semantics (FFmpeg contexts, file handles) | `std::unique_ptr<T, Deleter>` | RAII wrapper class with named destructor when the deleter is non-trivial |

### 3.2 Rules

1. **Prefer `std::unique_ptr` for exclusive ownership.** The configuration service,
   application services aggregate, command registry, main window, and workspace
   are current examples.

2. **Use `std::shared_ptr` only when shared lifetime is genuinely necessary.**
   Never create unnecessary shared ownership. `ProbeTask` uses `std::shared_ptr`
   internally because a task handle may outlive the `ProbeService` that created it.

3. **Use `std::weak_ptr` to observe shared objects without extending lifetime.**
   This applies to any `std::shared_ptr`-backed object where an observer must not
   keep the object alive.

4. **Prefer value semantics for lightweight data.** `ProjectDocument`, `MediaSource`,
   `SequenceConfig`, `FrameRate`, `Timebase`, `Error`, and `Result` are ordinary
   copyable/movable values. Return by value; move when transferring.

5. **Never use raw pointers to represent unclear ownership.** A raw pointer or
   reference always means "I do not own this; someone else guarantees it outlives
   me." Document that guarantee.

6. **Avoid circular ownership relationships.** If two objects reference each other,
   one owns and the other observes.

7. **Document lifetime guarantees of non-owning references.** Every constructor
   that takes a reference or raw pointer must state (in a comment) what must
   outlive what.

8. **Do not combine QObject parent ownership with smart-pointer ownership in a
   way that risks double deletion.** Either Qt parents the object (and no
   `std::unique_ptr` owns it) or C++ owns it (and no Qt parent is set). See
   section 6.4.

9. **Avoid manual `new`/`delete`.** The only exception is inside Qt's ownership
   model or inside an RAII wrapper.

10. **Do not add a custom memory manager.**

### 3.3 RAII for external resources

External resources that require explicit release must be wrapped:

- FFmpeg `AVFormatContext`, `AVCodecContext`, `AVPacket`, `AVFrame`,
  `AVBufferRef`, hardware acceleration contexts, and codec contexts are owned by
  `std::unique_ptr<T, Deleter>` where `Deleter` calls the correct FFmpeg release
  function (`avformat_close_input`, `avcodec_free_context`, `av_packet_free`,
  `av_frame_free`, `av_buffer_unref`, etc.). Do not assume all FFmpeg objects
  share the same lifetime rules — verify each release function.

- File handles, audio device resources, GPU resources, and memory-mapped regions
  are wrapped the same way: one allocation function, one release function, one
  owner.

## 4. Core ownership

### 4.1 Principles

- `keymist_core` remains independent of Qt Widgets and `QObject` ownership.
- Core owns its domain objects explicitly, by value or by `std::unique_ptr`.
- Core avoids retaining references to temporary objects.
- Core avoids depending on UI object lifetimes.
- Core defines object lifetime and destruction responsibilities in its headers.

### 4.2 Stable IDs

Where long-lived references could become invalid (for example across project
replacement), Core uses stable strongly typed IDs (`ProjectId`, `SequenceId`,
`TrackId`, `ClipId`, `MediaId`, `MediaSourceId`, `BinId`) rather than raw
pointers to mutable objects. A background task holds an ID and a generation or
revision, not a pointer into the active project document.

## 5. Application Services ownership

### 5.1 Composition object

`ApplicationServices` is an explicit, non-copyable, non-movable composition
object. It owns `ProjectSession`, `ProbeService`, `MediaImportService`, and
`TimelineService` by value in dependency order:

```text
Construction:   ProjectSession -> ProbeService -> MediaImportService -> TimelineService
Destruction:    TimelineService -> MediaImportService -> ProbeService -> ProjectSession
```

This guarantees no borrowing service outlives the project session or probe
service, and that probe workers are stopped and joined before the session they
cannot legally access is released.

### 5.2 Service dependencies

- Services that borrow another service take a reference (`T &`) in their
  constructor. The reference must outlive the borrower; this is enforced by the
  construction/destruction order in `ApplicationServices`.
- `MediaImportService::prepareImportAsync()` is the only operation that runs
  work on another thread. It transfers validated value data (captured by value,
  no session or project reference) into a `ProbeService` job. The completion
  callback runs on a probe worker thread, may only receive/produce values, and
  must not touch `ProjectSession`, `ProjectDocument`, catalog, or library state.
- `commitImport()` runs on the owning thread and revalidates project identity,
  bin, and prepared identities before publishing.

### 5.3 Event subscriptions and callbacks

- There is no event bus, observer registry, or global subscription mechanism.
  Event subscriptions cannot call destroyed objects because none exist.
- Request-scoped callbacks (`ProbeProgressCallback`, `ProbeCompletionCallback`)
  run on worker threads, receive value data only, and must not access destroyed
  objects. `ProbeService` suppresses completion callbacks that have not started
  when shutdown begins and joins all workers before destruction returns.
- Command handlers capture their real dependencies explicitly (an `Application`
  host reference or an exact application-service reference). They do not look
  dependencies up globally.

### 5.4 Background tasks and shutdown

- `ProbeService` owns a bounded worker pool and bounded pending-task queue.
- On destruction, `ProbeService` cancels queued/running work and joins all
  workers before returning. A `ProbeTask` handle that outlives the service can
  still be waited on and returns a terminated/cancelled batch.
- No worker thread is ever detached. Every thread created by Keymist or by a
  Keymist-owned component is joined before the resources it uses are released.

## 6. Qt UI ownership

### 6.1 General Qt policy

| Situation | Rule |
|-----------|------|
| Widget lifetime | Respect Qt parent-child ownership. A child widget is destroyed when its parent is destroyed. |
| `QMainWindow` | Owns its central widget, menu bar, tool bars, status bar, and dock widgets through Qt parenting. `MainWindow` additionally owns a `std::unique_ptr<Workspace>`. |
| `QDockWidget` | Parented to the main window; independently dockable, floatable, closable. Visibility changes emit `Workspace::panelVisibilityChanged`. |
| `QAction` (`CommandAction`) | Qt-parented to the window. Reads metadata/availability/shortcut from the command registry; does not own the registry. |
| `QMenu` / `QToolBar` | Qt-parented to the window or menu bar. |
| Timers | `QTimer` with a `QObject` parent, or single-shot timers tied to a context object that is destroyed before the timer fires. |
| Event filters | Installed on a `QObject` whose lifetime exceeds the filter, or removed in the filter's destructor. |
| Signal/slot connections | Prefer Qt automatic connection type with `QObject` lifetime tracking (pointer-based overloads). Disconnect or use context-aware overloads when the receiver may be destroyed first. |
| Qt models/views | Owned by the view or by the UI controller that created them; never shared across the UI/domain boundary as raw pointers. |

### 6.2 Qt parent vs C++ smart pointer — never both

Do not set a Qt parent on an object that a `std::unique_ptr` also owns, and do
not `std::unique_ptr`-own an object that Qt parents. Choose one:

```cpp
// Correct: Qt owns through parenting
auto *label = new QLabel(parentWidget);   // no unique_ptr

// Correct: C++ owns exclusively; no Qt parent
std::unique_ptr<Workspace> workspace = std::make_unique<Workspace>(window);

// Incorrect: double deletion risk
std::unique_ptr<QLabel> label(new QLabel(parentWidget));  // Qt will also delete
```

### 6.3 `MainWindow` ownership

`MainWindow` is owned by `std::unique_ptr` by `Application`. It owns:

- `std::unique_ptr<Workspace>` — C++ ownership for the dock workspace.
- Qt-parented widgets: toolbars, menus, labels, separators, status bar labels.
- `CommandAction *` pointers stored in `commandActions_` — these are Qt-parented
  to the window; the vector is a non-owning observer list for targeted refresh.
  `MainWindow` does not `delete` them.

`MainWindow` never opens settings storage, mutates projects, or owns command
behavior. The registry must outlive the window and its actions. During normal
shutdown the main window is released before the command registry is shut down
and released.

### 6.4 Signal/slot lifetime

- Use the pointer-based `connect(sender, &Sender::signal, receiver,
  &Receiver::slot)` overload so Qt automatically disconnects when either object
  is destroyed.
- Do not connect signals to lambdas capturing raw `this` or raw pointers unless
  the captured object is guaranteed to outlive the connection. Capture
  `QPointer<QObject>` or a context object whose destruction breaks the
  connection.
- Cross-thread UI delivery uses `Qt::QueuedConnection` tied to a receiver that
  outlives the posted call, or posts to the owning thread through a
  context-bound invocation that checks widget lifetime before updating.

## 7. FFmpeg and external resource ownership

Keymist does not link any FFmpeg library today (probing runs the external
`ffprobe` executable in a child process). If FFmpeg is linked in the future:

| Resource | Release function | Owner |
|----------|------------------|-------|
| `AVFormatContext` | `avformat_close_input()` / `avformat_free_context()` | `std::unique_ptr<AVFormatContext, Deleter>` |
| `AVCodecContext` | `avcodec_free_context()` | `std::unique_ptr<AVCodecContext, Deleter>` |
| `AVPacket` | `av_packet_free()` | `std::unique_ptr<AVPacket, Deleter>` |
| `AVFrame` | `av_frame_free()` | `std::unique_ptr<AVFrame, Deleter>` |
| `AVBufferRef` | `av_buffer_unref()` | `std::unique_ptr<AVBufferRef, Deleter>` |
| Hardware accel context | `av_hwdevice_ctx_create()` / `av_buffer_unref()` | `std::unique_ptr<AVBufferRef, Deleter>` |
| File handle | platform `CloseHandle` / `fclose` / `close` | RAII wrapper |
| Audio device | platform-specific close | RAII wrapper |

Each wrapper verifies the correct allocation and release function for its
resource type. Decode/encode resources are owned by the decode/encode job, not
shared globally.

## 8. Threading architecture

### 8.1 Thread model summary

| Thread | Responsibility | Forbidden work |
|--------|--------------|----------------|
| **GUI / owning thread** | Widget creation/update, user input, visual state, `CommandRegistry`, `ProjectSession`, `EditOperations`, `UndoHistory`, `TimelineService`, `SettingsDraft`, settings gateway, `commitImport()` | Blocking media decode/render/I/O, long-running computation, touching widgets from workers |
| **Probe worker** | `ProbeBackend::probe()`, normalization, cache read/write, value-only progress/completion callbacks | Accessing `ProjectSession`, `ProjectDocument`, `TimelineService`, widgets, command registry |
| **Future decode/render (proposed)** | Bounded decode/composite/encode jobs on immutable snapshots | Holding project/UI locks during decode, mutating project state, unbounded queues |

### 8.2 Mandatory UI thread rules

1. **Never decode media on the UI thread.**
2. **Never perform long-running rendering on the UI thread.**
3. **Never perform blocking disk operations on the UI thread when avoidable.** Synchronous save/load is permitted on the owning thread because it is transactional and fast relative to playback, but callers must accept the cost.
4. **Never block the UI while waiting for background tasks.**
5. **Never directly manipulate UI objects from worker threads.** Workers produce values; the owning thread consumes them.
6. **Deliver background results through safe, documented mechanisms** (value return, `std::future`, `ProbeTask::wait()`, or Qt queued connections to a live receiver).

### 8.3 Core threading independence

`keymist_core` must not depend on Qt's event loop or the GUI thread. Core
components are classified as:

| Classification | Meaning | Example |
|----------------|---------|---------|
| **Thread-confined** | Must be used on one thread only | `ProjectSession`, `ApplicationServices`, `CommandRegistry` |
| **Thread-safe** | Safe for concurrent use without external locking | `ProbeCache` (internally mutexed), `Logger` |
| **Immutable after construction** | Safe for concurrent reads once built | `FrameRate`, `Timebase`, `SequenceConfig`, `MediaSource` |
| **Externally synchronized** | Caller provides locking | None currently; future shared caches may qualify |
| **Safe for concurrent reads** | Reads safe while no writer mutates | `ProjectDocument` (read-only access while stable) |
| **Single-writer / multiple-reader** | One writer at a time; readers see stable state | Project document under `ProjectSession` ownership |

Do not label a component thread-safe without verifying its implementation.
Document synchronization requirements for mutable shared state.

### 8.4 Background execution policy

Bounded background execution is preferred. Do not create unlimited threads or one
thread per small task. Evaluate `ProbeService` before introducing a new thread
pool or task scheduler. Do not implement a speculative general-purpose job
framework.

Future background tasks (media probing, thumbnail generation, waveform
generation, preview decoding, proxy generation, audio processing, rendering,
export, cache management, file operations) must specify:

- **Task submission** — through an existing bounded queue or a new bounded pool
  owned by the component that needs it.
- **Cancellation** — cooperative cancellation token (`std::stop_token` or
  `ProbeCancellationToken`-style). `std::jthread` with `std::stop_token` is the
  preferred C++20 mechanism for owned threads.
- **Completion** — `std::future`, `ProbeTask::wait()`, polling, or a
  value-only callback delivered to the owning thread.
- **Error propagation** — `Result<T, E>` preserved across the thread boundary;
  exceptions caught at the thread boundary and converted to errors.
- **Progress reporting** — bounded, value-only, on worker threads.
- **Resource limits** — bounded queue depth, bounded worker count, per-task
  timeouts.
- **Task prioritization** — latest-request-wins for preview; FIFO for export.
- **Shutdown behavior** — stop accepting new work, request cancellation, join
  with a documented timeout, release resources. Never detach.

## 9. Project and Timeline synchronization

### 9.1 Authoritative mutation policy

Project mutation has a **single writer**: `ProjectSession` owns the active
`ProjectDocument` and all mutation goes through it. Timeline edits use
`EditOperations` + `project::edit` + `ProjectSession::replaceProject()`:

```text
user action -> command handler / application service -> EditOperations -> project::edit ->
ProjectSession::replaceProject(candidate) -> observers read new state
```

- The candidate document is a copy. Domain edit operations mutate only the
  candidate; `replaceProject()` validates the complete document before
  publishing. A failure leaves the active document and dirty state untouched.
- All project mutation calls are synchronous and must run on the thread that owns
  the `ProjectSession` (normally the GUI/application thread).
- `EditOperations` retains no project reference between calls.

### 9.2 Concurrent reads

Concurrent reads of an immutable or stable project snapshot are safe only while
no thread mutates it. Background readers must:

1. Take an immutable snapshot (copy or const reference to a stable document),
2. Hold no pointer into mutable project objects after the snapshot ends,
3. Use stable IDs and revision/version checks to prevent stale asynchronous
   results from modifying outdated project state.

A background task must not retain unsafe pointers to mutable project objects. It
holds an ID and revalidates against the active session before committing.

### 9.3 Lock-free where possible

Do not introduce locks everywhere. Prefer immutable snapshots for background
readers and single-writer mutation. Avoid holding locks during:

- Disk I/O
- Media decoding
- Rendering
- Export
- Long-running computations
- External callbacks

## 10. Thread communication and synchronization

### 10.1 Approved mechanisms

| Mechanism | When to use |
|-----------|-------------|
| Direct synchronous call | Default; domain rules, validation, settings editing, command execution |
| `Result<T, E>` return | Expected failures across any boundary |
| `std::unique_ptr` / value transfer | Ownership transfer between threads |
| `std::atomic` | Simple lock-free flags (cancelled, running, generation counters) |
| `std::mutex` | Short-held locks for small shared state (queue, cache, statistics) |
| `std::shared_mutex` | Rarely; only when read-heavy shared state is provably needed |
| `std::condition_variable` | Worker wake/sleep in bounded pools |
| `std::jthread` + `std::stop_token` | Owned worker threads with cooperative cancellation |
| `Qt::QueuedConnection` | Cross-thread delivery to live `QObject` receivers |
| Immutable value transfer | Preferred payload type across threads |

### 10.2 Locking rules

1. **Lock acquisition order is fixed and documented.** If multiple locks are
   ever needed, always acquire them in the same order (documented in code).
2. **Lock scope and duration are minimal.** Lock only the data structure, never
   around I/O, decoding, or callbacks.
3. **Avoid nested locks.** If unavoidable, document the order and never reverse
   it.
4. **Never call callbacks while holding a lock.** Release the lock, then invoke.
5. **Avoid synchronous cross-thread calls.** Prefer asynchronous delivery with
   a result handle.
6. **Never block on the UI thread.** UI thread waits on background tasks are
   forbidden.
7. **Avoid deadlocks between Qt and standard C++ synchronization.** Do not hold
   a `std::mutex` while waiting on a Qt event, and do not call into Qt while
   holding a lock a worker needs.
8. **Exceptions do not escape thread boundaries.** Catch at the thread entry
   point and convert to `Result` or log.
9. **Safe cancellation** — cooperative, checked at well-defined points; no
   `std::thread::terminate` or forced cancellation.
10. **Safe resource destruction** — join all threads before releasing the
    resources they use.

Use the simplest mechanism that correctly solves the problem. `std::atomic` is
preferred over `std::mutex` for single flags; `std::mutex` is preferred over
lock-free algorithms for complex state.

## 11. Cancellation and shutdown

### 11.1 Shutdown sequence

The deterministic shutdown sequence is:

1. **Stop accepting new background tasks.** `ProbeService` stops accepting new
   work; future render/export jobs stop accepting new submissions.
2. **Request cancellation of cancellable tasks.** `std::stop_token` or
   `ProbeTask::cancel()`; cooperative, with a documented timeout.
3. **Stop playback and active media processing safely.** Decoders finish the
   current frame or abort cleanly; no partial frames are committed.
4. **Wait for required cleanup operations.** Join worker threads with a bounded
   timeout; never wait indefinitely without documented justification.
5. **Invalidate or disconnect callbacks where necessary.** `ProbeService`
   suppresses not-yet-started completion callbacks; Qt connections disconnect
   automatically when `QObject`s are destroyed.
6. **Release owned resources.** `std::unique_ptr` destructors and RAII wrappers
   release FFmpeg contexts, file handles, and device resources.
7. **Destroy services in a documented order.** Reverse initialization order:
   main window -> command registry -> application services -> configuration ->
   logging (logging last so diagnostics remain available during cleanup).
8. **Destroy UI components safely.** Qt parent-child destruction handles
   widget trees; `MainWindow` is released before the command registry.
9. **Ensure no worker accesses destroyed objects.** Workers are joined before
   their resources are released; callbacks are suppressed after shutdown begins.

### 11.2 Rules

- **Never detach a worker thread** that may access application-owned resources.
- **Avoid indefinite waits** without a documented justification.
- **Background exceptions must not escape uncontrolled thread boundaries.** Catch
  at thread entry and report through the existing error/logging facilities.
- **`completeShutdown()` is idempotent** and always ends in the `Stopped` state.
- **The application does not continue with a partially initialized state.** A
  failed required startup step stops startup; cleanup runs for steps that
  succeeded, in reverse order.

## 12. Prohibited patterns

| Pattern | Reason |
|---------|--------|
| Raw owning pointers (`T *` with `delete` in destructor) | Obscures ownership; leak and double-delete risk |
| `std::shared_ptr` by default | Unnecessary shared lifetime; cycles possible |
| Manual `new`/`delete` outside Qt/RAII | Error-prone; no exception safety |
| Global service locator or singleton | Hidden dependencies; untestable |
| Owning pointers across module boundaries | Violates acyclic dependency direction |
| Capturing raw `this` in cross-thread callbacks | Use-after-free risk |
| Blocking the UI thread on background work | UI unresponsiveness |
| Holding locks during I/O, decode, render, or callbacks | Deadlock and priority-inversion risk |
| Detaching threads | Unjoinable; may outlive resources |
| Event bus / global observer system | Hidden coupling; lifetime and ordering complexity (deferred by EVENT_SYSTEM.md) |
| Floating-point authoritative timing or frame rates | Exactness required; see RATIONAL_FRAME_RATE.md |
| Second shortcut system | Command system is the single shortcut source |
| Settings commands for every settings field | `SettingsDraft` / gateway contract covers this |

## 13. Approved examples

### 13.1 C++20 exclusive ownership

```cpp
class ProbeService final
{
public:
    explicit ProbeService(Config config);
    ~ProbeService();  // cancels + joins workers

    ProbeService(const ProbeService &) = delete;
    ProbeService &operator=(const ProbeService &) = delete;

    Result<std::shared_ptr<ProbeTask>> probeAsync(
        std::vector<std::filesystem::path> paths,
        ProbeOptions options,
        ProbeCompletionCallback completion,
        ProbeProgressCallback progress);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;   // exclusive ownership of workers/queue/cache
    std::mutex mutex_;              // guards queue/state/cache bookkeeping only
    std::condition_variable cv_;    // worker wake/sleep
};
```

### 13.2 Stable ID observation across threads

```cpp
// Background task holds an ID, not a pointer into the active project.
struct PreviewRequest
{
    ProjectId projectId;      // stable identity
    SequenceId sequenceId;
    std::chrono::microseconds timelineTime;
    std::uint64_t projectRevision;  // staleness check
};
```

### 13.3 Qt parent ownership

```cpp
// Qt owns through parenting; no smart pointer.
auto *toolbar = new QToolBar(this);
toolbar->setObjectName(QStringLiteral("mainToolBar"));
addToolBar(Qt::TopToolBarArea, toolbar);

// C++ owns exclusively; no Qt parent.
std::unique_ptr<Workspace> workspace = std::make_unique<Workspace>(*this);
```

### 13.4 FFmpeg RAII wrapper (future)

```cpp
struct AvFormatContextDeleter
{
    void operator()(AVFormatContext *ctx) const noexcept
    {
        if (ctx)
        {
            avformat_close_input(&ctx);   // also frees ctx when appropriate
        }
    }
};

using AvFormatContextPtr = std::unique_ptr<AVFormatContext, AvFormatContextDeleter>;
```

### 13.5 Cooperative cancellation with `std::jthread`

```cpp
class DecodeWorker final
{
public:
    void start()
    {
        thread_ = std::jthread([this](std::stop_token st) {
            while (!st.stop_requested())
            {
                auto frame = decodeNextFrame(st);  // checks token
                if (!frame) break;
                deliver(std::move(*frame));        // value to owning thread
            }
        });
    }

    void requestStop() { thread_.request_stop(); }
    ~DecodeWorker() { requestStop(); }  // jthread joins on destruction

private:
    std::jthread thread_;
};
```

### 13.6 Command-to-service delegation

```cpp
// Handler captures explicit service reference, forwards Result unchanged.
auto handler = [&timelineService]() -> core::errors::Result<void>
{
    return timelineService.addSequence(request);
};
```

## 14. Future implementation requirements

When future modules are implemented, they must:

1. **Declare their thread-safety classification** in their public header comment
   (thread-confined, thread-safe, immutable, externally synchronized, safe for
   concurrent reads, or single-writer/multiple-reader).

2. **Document every constructor that takes a reference or pointer** with the
   lifetime guarantee required of the argument.

3. **Use `std::unique_ptr` for owned dynamic resources**, `std::weak_ptr` or
   non-owning references for observed resources, and value semantics for
   lightweight data.

4. **Never hold project or UI locks during decode, render, I/O, or callbacks.**

5. **Route background results to the owning thread before mutating project or
   UI state.**

6. **Implement cooperative cancellation and bounded queues** for any background
   work.

7. **Join all threads before releasing resources** in their destruction path.

8. **Add deterministic tests** for destruction, ownership transfer, cancellation,
   and shutdown; avoid timing-dependent assertions.

9. **Update this document and MODULE_COMMUNICATION.md** when the threading or
   ownership model changes.

## 15. Enforcement

- **Compiler warnings** are enabled (`KEYMIST_ENABLE_WARNINGS=ON`) but never
  treated as errors; fix new warnings in touched code.
- **Static analysis** (MSVC `/analyze`, Clang-Tidy, GCC `-Wall -Wextra`) is
  recommended for ownership and threading review; no new tool dependency is
  added by this document.
- **Thread-safety annotations** (`[[gsl::suppress]]`, `[[acquire]]`, etc.) are
  not currently used; annotate only when a concrete race risk is identified.
- **Code review checklist:**
  - [ ] Every dynamic allocation has one identifiable owner.
  - [ ] No `std::shared_ptr` without a documented reason.
  - [ ] No raw owning pointers.
  - [ ] No QObject parented inside a `std::unique_ptr` (or vice versa).
  - [ ] No cross-thread access to UI or project state from workers.
  - [ ] No locks held during I/O, decode, render, or callbacks.
  - [ ] All worker threads joined before resource release.
  - [ ] Destruction order is reverse of construction/initialization order.
  - [ ] Exceptions do not escape thread boundaries.
  - [ ] Cancellation is cooperative and timeouts are documented.

## 16. Limitations and open questions

- FFmpeg is not linked; external `ffprobe` is used for probing only. FFmpeg
  resource ownership rules (section 7) apply when decoding is added.
- The exact FFmpeg distribution, build configuration, and licensing compliance
  remain open (see LICENSE_AUDIT.md).
- Timeline evaluation, preview, audio, and rendering threading models are not
  yet implemented; section 8.1 classifies them as proposed.
- `std::jthread` and `std::stop_token` are available under C++20 but are not yet
  used in the codebase beyond `ProbeService`'s internal thread management.
- No thread-safety annotations or static-analysis tooling are currently
  enforced in CI.

## 17. Related architecture decisions

- **Event System (EVENT_SYSTEM.md):** deliberately deferred; no event bus or
  observer registry exists. Notifications use direct calls, Qt signals/slots,
  and request-scoped callbacks.
- **Command System (COMMAND_SYSTEM.md):** commands are user-action dispatch and
  validation metadata, not undoable transactions. The registry is UI-thread
  only and has no internal locks.
- **Application Lifecycle (APPLICATION_LIFECYCLE.md):** ordered startup and
  reverse-order cleanup; cleanup actions are registered only after success and
  run exactly once.
- **Application Services (APPLICATION_SERVICES.md):** single-owner composition
  aggregate; `commitImport()` and project mutation run on the owning thread.
- **Module Communication (MODULE_COMMUNICATION.md):** four mechanisms only —
  direct calls, value returns, explicit ownership through constructors, and one
  bounded asynchronous mechanism (`ProbeService`).
