# Architecture documentation index

This directory is the architecture documentation index for Keymist. It contains
the system architecture reference, module contracts, technical design documents,
and architecture decision records.

## How to use this index

- Start with [**ARCHITECTURE.md**](ARCHITECTURE.md) for the main system
  architecture reference: layers, dependency direction, workflows, ownership,
  threading, and diagrams.
- Use the individual documents below for implementation-level detail on a
  specific subsystem.
- Documents marked **Current** describe behavior that exists in the repository
  and is tested where noted. Documents marked **Proposed/deferred** describe
  future boundaries only; no header, target, or behavior exists yet.

## Main architecture document

| Document | Status | Purpose | Audience |
|----------|--------|---------|----------|
| [ARCHITECTURE.md](ARCHITECTURE.md) | Current | Main system architecture: layers, dependency direction, workflows, ownership, threading, diagrams | All developers, new contributors, maintainers |

## Module and boundary documentation

| Document | Status | Purpose | Audience |
|----------|--------|---------|----------|
| [overview](overview.md) | Current | High-level architecture, guiding principles, planned modules, dependency direction | All developers |
| [Project structure](PROJECT_STRUCTURE.md) | Current | Physical layout, target layout, naming conventions, where code belongs | All developers |
| [Module interfaces](MODULE_INTERFACES.md) | Current + deferred | Public contracts, ownership, deferred interfaces | Module authors, reviewers |
| [Module dependencies](MODULE_DEPENDENCIES.md) | Current | Allowed dependency directions, CMake target graph, enforcement | Module authors, CI |
| [Module communication](MODULE_COMMUNICATION.md) | Current + proposed | Call/value/async/error/cancellation flows, async boundaries | Module authors, UI authors |

## Core foundations

| Document | Status | Purpose | Audience |
|----------|--------|---------|----------|
| [Core types](CORE_TYPES.md) | Current | Identifiers, rational, time, geometry, color value layer | Core and module authors |
| [UUID system](UUID_SYSTEM.md) | Current | RFC 9562 UUIDs, strong identifiers, secure random | Core and module authors |
| [Timebase system](TIMEBASE_SYSTEM.md) | Current | Timebase, timestamp, frame/sample conversion, exact timing | Core, timeline, media authors |
| [Frame rate and video standards](FRAME_RATE_AND_VIDEO_STANDARDS.md) | Current | Video formats, resolutions, presets, capabilities | Core, media, project authors |
| [Rational frame rate](RATIONAL_FRAME_RATE.md) | Current | Exact rational frame rates, presets, parsing, serialization boundaries | Core, media, project authors |
| [Error handling](ERROR_HANDLING.md) | Current | `Result`, `Error`, codes, categories, reporting | All developers |
| [Logging system](LOGGING_SYSTEM.md) | Current | Centralized thread-safe logger | All developers |

## Domain model

| Document | Status | Purpose | Audience |
|----------|--------|---------|----------|
| [Project data model](PROJECT_DATA_MODEL.md) | Current | In-memory project, media library, metadata, validation | Project, application, UI authors |
| [Timeline data model](TIMELINE_DATA_MODEL.md) | Current | Sequences, tracks, clips, markers, link groups, gaps | Project, timeline, UI authors |
| [Media data model](MEDIA_DATA_MODEL.md) | Current | Media sources, streams, formats, availability | Media, project, import authors |
| [Project serialization](PROJECT_SERIALIZATION.md) | Current | JSON project file, schema, safe save/load | Project I/O, application authors |

## Application layer

| Document | Status | Purpose | Audience |
|----------|--------|---------|----------|
| [Application lifecycle](APPLICATION_LIFECYCLE.md) | Current | Startup, shutdown, state machine, exit codes | Application, UI authors |
| [Application services](APPLICATION_SERVICES.md) | Current | Project session, media import, timeline coordination | Application, command authors |
| [Command system](COMMAND_SYSTEM.md) | Current | Command IDs, registry, shortcuts, execution | Command, UI authors |
| [Event system](EVENT_SYSTEM.md) | Deferred | Notification assessment; no event bus implemented | Future notification authors |
| [Application configuration](APPLICATION_CONFIGURATION.md) | Current | `keymist.ini`, schema, validation, migrations | Configuration, settings authors |
| [Application settings UI](APPLICATION_SETTINGS_UI.md) | Current | `SettingsDialog`, `SettingsDraft`, pages | UI, settings authors |

## Ownership and threading

| Document | Status | Purpose | Audience |
|----------|--------|---------|----------|
| [Ownership and threading](OWNERSHIP_AND_THREADING.md) | Current | Object lifetime, thread rules, shutdown, examples | All developers |

## What is not yet documented as implemented

The following documents describe **deferred or proposed** boundaries. No header,
target, or behavior exists yet for them:

- **Event system** — [EVENT_SYSTEM.md](EVENT_SYSTEM.md): deliberately deferred;
  no event bus or observer registry exists.
- **Media decoding / preview / playback / export / audio / effects** — covered
  as proposed future work in [MODULE_INTERFACES.md](MODULE_INTERFACES.md#3-deferred-interfaces-proposed-not-implemented)
  and [ARCHITECTURE.md section 6](ARCHITECTURE.md#6-professional-editing-application-architecture).
  None of these systems exist in the current codebase.

## Document conventions

- **Current** = implemented in the repository and tested where noted.
- **Proposed / deferred** = a documented future boundary only; no header,
  target, or behavior exists yet.
- Documents describe the **actual repository**, not an imagined future version.
- Planned functionality is never documented as if it already exists.
- Internal links use relative paths within the repository.

## Where to add new documentation

| Kind of document | Location |
|------------------|----------|
| Architecture or structure document | `docs/architecture/` |
| Build, compiler, or packaging guide | `docs/development/` |
| Architecture decision record | `docs/decisions/` |
| User documentation | `docs/user/` |

See [Project structure](PROJECT_STRUCTURE.md#8-where-new-modules-should-be-introduced)
for guidance on introducing new modules.
