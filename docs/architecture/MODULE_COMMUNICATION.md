# Module communication

This document describes how Keymist modules currently communicate, how
ownership and results cross module boundaries, and which asynchronous patterns
are allowed. Proposed future flows are explicitly marked **proposed** and are
not implemented in the current source tree.

Related documents:

- [Module interfaces](MODULE_INTERFACES.md)
- [Module dependencies](MODULE_DEPENDENCIES.md)
- [Error handling](ERROR_HANDLING.md)
- [Media probing](MEDIA_PROBING.md) and
  [Application services](APPLICATION_SERVICES.md)

## 1. Communication model

Keymist uses four mechanisms only:

1. **Direct synchronous calls** through concrete public classes or free
   functions. This is the default for domain rules, validation, settings
   editing, command execution, and all project mutation.
2. **Value return types** (`Result<T>`, `Result<T, E>`, validation reports,
   option structs). Inputs are usually passed by `const&`; results are returned
   by value or moved. Domain values are ordinary copyable/movable values.
3. **Explicit ownership through constructors.** Services store references to
   dependencies that must outlive them, or `std::unique_ptr` for owned
   dependencies. The owning `ApplicationServices` aggregate orders construction
   and destruction so borrowed objects die last.
4. **One bounded asynchronous mechanism** in the current codebase:
   `media::probe::ProbeService` workers (and the thin
   `MediaImportService::prepareImportAsync` wrapper). There is no general
   asynchronous framework, event bus, or service locator.

Module boundaries do not exchange raw owning pointers, callbacks with implicit
capture, or shared mutable domain state across threads.

## 2. Synchronous domain and editing flow

The approved path for timeline mutations is:

`user action -> command handler / application service -> EditOperations -> project::edit -> ProjectSession::replaceProject -> observers read new state`

`keymist_commands::CommandRegistry` is not the mutation path. It owns command
identity, metadata, availability, shortcuts, and dispatch. Its handlers at the
composition level call application services; the command registry never
contains timeline or clip rules, and internal domain edit operations never go
through the registry.

```mermaid
sequenceDiagram
    participant UI as UI / Command handler
    participant EO as application::EditOperations
    participant PE as project::edit
    participant PS as application::ProjectSession
    participant UH as application::UndoHistory
    participant Domain as ProjectDocument / Sequence / Track / Clip

    UI->>EO: moveClip(sequenceId, clipId, newStart)
    EO->>PS: project() (const pointer)
    PS-->>EO: current ProjectDocument copy
    EO->>PE: moveClip(candidate, MoveClipData)
    PE->>Domain: find + Clip::withTimelineStart + Track::replaceClip
    Domain-->>PE: mutated candidate
    PE-->>EO: Result<EditOperation> (forward + inverse)
    EO->>PS: replaceProject(candidate)
    PS->>Domain: validate candidate
    alt valid
        PS-->>EO: success (session now modified)
        EO-->>UI: Result<EditOperation>
        UI->>UH: record(sequenceId, operation)
    else invalid
        PS-->>EO: error (session unchanged)
        EO-->>UI: error
    end
```

Rules:

- The candidate document is a copy. Domain edit operations mutate only that
  candidate; `ProjectSession::replaceProject()` validates the complete document
  before publishing it. A failure leaves the active document and dirty state
  untouched.
- `EditOperation` stores both forward and inverse parameters, including the
  original clip identity, source range, timeline position, name, link group,
  markers, and enabled state. Undo/redo applies those stored parameters through
  the same `EditOperations::applyInverse()` / `applyForward()` entry points and
  the same `project::edit` functions used by the original edit.
- `UndoHistory::undo()`/`redo()` delegate execution to an `EditOperations`
  supplied by the caller and advance the history position only after the
  mutation succeeds. A failed replay leaves the history position unchanged.
- All of these calls are synchronous and must run on the thread that owns the
  `ProjectSession` (normally the GUI/application thread). No project reference
  is retained by `EditOperations` between calls.

### Command system interaction

`CommandRegistry::execute()` validates registry state, command existence,
required context, and availability before invoking the handler. Handler failures
travel back as `core::errors::Result<void>`; exceptions are converted to
`InternalFailure` at the registry boundary. Commands that edit the timeline
should capture explicit references to `EditOperations`/`UndoHistory` at
composition time and perform the edit in the handler; the registry itself
remains UI- and domain-agnostic.

### Persistence flow

`project_io` exposes free functions over value types:

- `serializeProject(document) -> Result<std::string>`
- `deserializeProject(json) -> Result<ProjectLoadResult>`
- `saveProject(document, path) -> Result<void>` (atomic temporary-file replace)
- `loadProject(path) -> Result<ProjectLoadResult>`

`ProjectSession` calls these functions for create/open/save/save-as/close. Saving
is synchronous and may perform disk I/O, so callers must not invoke it on a
latency-sensitive UI path without accepting that cost; any future asynchronous
save must preserve the same session ownership and transactional rules. Loading
never mutates an existing session until it succeeds.

### Settings flow

`application::ApplicationSettingsGateway` is the synchronous application-facing
contract. `SettingsDraft` owns an editable snapshot and baseline, validates local
edits, and calls `applySettings()` transactionally. `keymist_configuration::
ConfigurationService` implements the contract over `QSettings`; `keymist_ui::
SettingsDialog` depends only on the gateway and draft, never on `QSettings`.
Calls occur on the owning/GUI thread. No background thread touches settings
storage.

## 3. Asynchronous media probing and import

`ProbeService` is the only worker pool in the current architecture. It owns
bounded worker threads, a bounded pending-task queue, per-file timeouts, and a
small result cache. `ProbeBackend` is synchronous and runs on a probe worker;
the external `ffprobe` implementation spawns a child process and terminates it on
timeout/cancellation.

```mermaid
sequenceDiagram
    participant Caller as Caller (UI / MediaImportService)
    participant MI as application::MediaImportService
    participant PS as ProjectSession
    participant Probe as media::probe::ProbeService
    participant Worker as Probe worker
    participant Backend as ProbeBackend
    participant ProbeCB as Completion callback

    Caller->>MI: prepareImportAsync(request, completion, options)
    MI->>PS: read active project (identity/bin check)
    MI->>Probe: submit controlled file path
    Probe-->>MI: shared_ptr<ProbeTask>
    MI-->>Caller: Result<shared_ptr<ProbeTask>>
    Worker->>Backend: probe(request, cancellation token)
    Backend-->>Worker: Result<payload, ProbeFailure> or cancelled
    Worker->>ProbeCB: completion(Result<PreparedMediaImport>) on worker thread
    Note over ProbeCB: must not touch ProjectSession or widgets;<br/>posts value back to owning thread
    ProbeCB->>Caller: value delivery (caller/UI marshals to owning thread)
    Caller->>MI: commitImport(prepared) on owning thread
    MI->>PS: copy document + validate + replaceProject
    PS-->>MI: Result<ImportedMedia>
```

Ownership and lifetime rules:

- `ProbeTask` is a copyable handle backed by shared state. It may outlive the
  service; if the service is destroyed first, the task is cancelled and `wait()`
  returns a terminated batch. `cancel()` is thread-safe.
- `ProbeService` destruction cancels queued/running work and joins all workers
  before returning. A completion callback that has not started when shutdown
  begins is suppressed; a progress callback already executing finishes before
  destruction returns. Callbacks never run after service destruction.
- Callbacks receive value data only. They must not access `ProjectSession`,
  project documents, or widgets. The application's owning thread performs
  `commitImport()` after marshalling the prepared value back.
- `PreparedMediaImport` captures the target `ProjectId`. `commitImport()`
  re-checks the active project, bin, and identity so a stale plan cannot modify a
  different project or a closed/replaced session.
- Progress is reported through `ProbeProgressCallback` on a worker thread
  (`completed`, `total`, `currentPath`); completion is delivered once per task
  through `ProbeCompletionCallback` or by polling/waiting on `ProbeTask`.
- Cancellation is cooperative: `ProbeCancellationToken` / `ProbeTask::cancel()`.
  Cancelled work produces a terminated `ProbeBatchResult` with `cancelled =
  true` (or a structured cancelled `ProbeFailure` for a single operation) and
  releases resources. No partial import is committed.

## 4. Error propagation

All modules use the single shared Core error system:

- Expected failures are returned as `core::errors::Result<T>` /
  `Result<T, E>`; callers inspect and transform them with `withContext()` or
  propagate them unchanged.
- The `core::errors::Error` carries a stable `ErrorCode`, module name, message,
  detail, and context chain. Upstream modules preserve root-cause codes when a
  downstream module's error crosses their boundary.
- Project validation uses `ValidationReport` with severity/code/issues for
  whole-document checks. `ProjectSession::replaceProject()` rejects any
  candidate with error/fatal findings and returns an `Error` derived from that
  report. Warnings are retained on the session and do not block mutation.
- Exceptions are not part of module contracts. The command registry catches
  handler exceptions and converts them to `InternalFailure`.
- Application edit failures use `ErrorCode::InvalidArgument` for invalid/unknown
  identities and `ErrorCode::ResourceUnavailable` when no project is open or
  history has nothing to undo/redo. Media probing keeps its structured
  `ProbeFailure` detail inside `Result<..., ProbeFailure>` and maps it to stable
  media error codes when crossing into `Error` results.

## 5. Threading rules

| Context | Allowed work | Forbidden |
| --- | --- | --- |
| GUI / owning thread | UI updates, `CommandRegistry`, `ProjectSession`, `EditOperations`, `UndoHistory`, `TimelineService`, `SettingsDraft`, settings gateway, `commitImport()` | Blocking media decode/render/I/O; touching widgets from workers |
| Probe worker thread | `ProbeBackend::probe()`, normalization, cache read/write, progress/completion callbacks with value data | Accessing `ProjectSession`, `ProjectDocument`, `TimelineService`, widgets, or command registry |
| Future decode/render workers (proposed) | Bounded decode/composite/encode jobs on immutable frame/sample state and snapshots | Holding project or UI locks during decode/render; mutating project state; unbounded queues |

- Project documents and application services are single-owner, non-thread-safe
  values. Concurrent reads are safe only while no thread mutates them.
- No lock is held while decoding, rendering, probing, or performing file I/O.
  `ProbeService` uses its internal locks only for task queue/state/cache
  bookkeeping, not around backend execution beyond bounded state transitions.
- Worker callbacks never call into UI or project state directly. Adapters
  marshal value results to the owning thread and check object lifetime before
  updating UI (for example Qt queued invocation tied to a context object).

## 6. Proposed asynchronous boundaries (not implemented)

The following contracts are documented so future work fits the existing model;
no code or CMake target exists for them yet. They must not introduce a second
result/error framework or a global event bus.

### Timeline evaluation and preview (proposed)

- Proposed flow:
  `Playback Controller -> Timeline Evaluator -> Media Decoder -> Frame/audio processing -> Video Compositor/Audio Mixer -> Preview Renderer -> UI Preview`
- Proposed contracts:
  - Timeline evaluator: pure function of `(ProjectDocument snapshot, SequenceId,
    timeline time/range, stream kind)` returning active clip/effect layers and
    source-time mappings; shared by preview and export.
  - Media source access/decoder: request by `MediaId`/`MediaSourceId`, source
    time range, target format; returns owned frame/sample buffers with
    timestamps; cooperative cancellation token; errors via `Result`.
  - Frame request/result: value request with generation/sequence number and a
    result carrying frame timestamp/layers; stale generation results are
    discarded by the requester, never by overwriting newer state.
  - Frame cache: bounded, owned by the playback/preview layer, keyed by
    evaluated frame identity; eviction never invalidates domain data.
  - Preview scheduling: latest-request-wins on the UI side; cancel obsolete
    requests; keep at most a bounded number of frames in flight.

### Audio (proposed)

- Audio decoder produces bounded sample buffers in a documented format (sample
  rate, channel layout, sample type) with timeline/source timestamps.
- Audio mixer consumes bounded per-track streams, applies clip/track gain/mute,
  and produces the output mix. The audio output device owns the only real-time
  callback context; UI/decoders communicate through bounded lock-free or
  short-locked queues.
- The audio output clock is the master clock during playback unless a future
  video-sync policy explicitly selects otherwise; video presentation times are
  derived from the audio clock with bounded drift correction. No unbounded
  buffering or allocation on the audio callback path.

### Rendering and export (proposed)

- Export takes an immutable project snapshot, an export configuration, and a
  render range. It calls the same timeline evaluator and compositor/mixer used
  by preview with a deterministic, sequential policy.
- Video frames and audio samples stream to encoder/muxer stages with bounded
  queues and explicit backpressure. Temporary files are owned by the export job
  and removed on cancellation or failure.
- Platform/FFmpeg encoders sit behind an encoder/muxer adapter owned by the
  render/export layer, subject to the project's FFmpeg licensing restrictions and
  per-platform availability checks. Export reports progress, cancellation, and
  completion through the existing `Result`/error system and a job handle that
  remains valid until completion or explicit release.

### Effects, transitions, text (proposed)

- Effect definitions are data attached to clips/tracks and persisted through the
  project schema with stable parameter identities and deterministic evaluation
  order. Preview and export evaluate them through the shared evaluator; the
  current release does not implement an effect graph or plugin framework.
- A Core-facing `TextRasterizer` contract (input: text, style/font metrics,
  layout constraints; output: rasterized image/alpha or glyph run) may isolate
  text rendering from Core. Its implementation belongs in a Qt adapter using
  `QTextLayout`/`QTextDocument` (including Arabic/RTL shaping); Core and project
  code never include Qt text classes, and no handwritten shaping is permitted.

### Project recovery/autosave (proposed)

- Recovery would reuse `project_io` atomic save and validation: an autosave
  service owned by the application layer would write snapshot files off the UI
  thread and update the session only on the owning thread. Migration hooks stay
  in `project_io`, invoked before validation during load; the domain model keeps
  no file-format knowledge.
