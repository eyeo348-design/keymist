# Keymist documentation

- [Architecture overview](architecture/overview.md) — how the planned modules fit together.
- [Project structure](architecture/PROJECT_STRUCTURE.md) — directory layout, module boundaries, conventions, and dependency direction.
- [Module interfaces](architecture/MODULE_INTERFACES.md) — current module contracts, ownership, threading, errors, and deferred interfaces.
- [Module dependencies](architecture/MODULE_DEPENDENCIES.md) — current target graph, allowed and forbidden dependency directions, and architecture checks.
- [Module communication](architecture/MODULE_COMMUNICATION.md) — synchronous editing flows, persistence/settings boundaries, media probing async flow, and threading rules.
- [Event system assessment](architecture/EVENT_SYSTEM.md) — why a dedicated event system is deliberately deferred, current communication mechanisms, notification categories, and conditions that would justify introducing one later.
- [Command system](architecture/COMMAND_SYSTEM.md) — Qt-independent command IDs, metadata, registry, contexts, availability, structured errors, platform-aware shortcuts, Qt action integration, undo boundary, and guidance for adding commands.
- [Logging system](architecture/LOGGING_SYSTEM.md) — the core logger: levels, formatting, configuration, rotation, thread safety, and Qt forwarding.
- [Error handling](architecture/ERROR_HANDLING.md) — error values, codes, categories, `Result`, propagation, exceptions policy, logging integration, and boundaries.
- [Core types](architecture/CORE_TYPES.md) — identifiers, rational and time values, ranges, geometry, color, version, byte sizes, numeric decisions, and validation rules.
- [UUID system](architecture/UUID_SYSTEM.md) — RFC 9562 UUIDv4/v7 values, secure randomness, parsing, monotonic generation, strongly typed IDs, and persistence guidance.
- [Timebase system](architecture/TIMEBASE_SYSTEM.md) — exact timebases, timestamps, frame and sample rates, rounding policies, project-time bridges, frame alignment, and half-open frame ranges.
- [Rational frame rate](architecture/RATIONAL_FRAME_RATE.md) — exact rational FPS, normalization, parsing, decimal presentation precision, preset separation, timebase/media/serialization integration, and CFR/VFR and drop-frame boundaries.
- [Frame rate and video standards](architecture/FRAME_RATE_AND_VIDEO_STANDARDS.md) — exact frame rates, resolutions, aspect and pixel ratios, scan modes, built-in profiles, custom preset identity, sequence settings, source metadata, capability states, validation, and persistence boundaries.
- [Project data model](architecture/PROJECT_DATA_MODEL.md) — in-memory project ownership, stable identities, metadata and settings, sequences, tracks, clips, timeline placement, media assets, bins, validation severities, threading, and serialization boundaries.
- [Timeline data model](architecture/TIMELINE_DATA_MODEL.md) — exact timeline and source time, clip kinds, placement, implicit gaps, effective duration, markers, link groups, same-track overlap policy, and timeline validation.
- [Project serialization](architecture/PROJECT_SERIALIZATION.md) — JSON project format, schema, encoding rules, version policy, media paths, safe save, transactional load, resource limits, and persistence boundaries.
- [Media data model](architecture/MEDIA_DATA_MODEL.md) — Qt-independent media sources, stable identity, availability, metadata status, formats, codecs, streams, video/audio/image metadata, validation, project integration, and future probing boundaries.
- [Application lifecycle](architecture/APPLICATION_LIFECYCLE.md) — states, startup order, failure handling, shutdown, resource cleanup, Qt integration, runtime directories, and exit codes.
- [Application services](architecture/APPLICATION_SERVICES.md) — project lifecycle sessions, unsaved-change protection, transactional project replacement, two-phase media import and probing coordination, sequence-level timeline operations, service ownership and lifetimes, errors, command integration, background operations, and testing strategy.
- [Application configuration](architecture/APPLICATION_CONFIGURATION.md) — application settings versus project settings, the INI backend, storage locations, defaults, validation, schema versioning, recent projects, and lifecycle integration.
- [Application settings UI](architecture/APPLICATION_SETTINGS_UI.md) — the settings dialog, exposed categories, draft model, Apply/Cancel/OK semantics, read-only behavior, and manual verification.
- [Building Keymist](../BUILDING.md) — consolidated developer guide to configure, build, test, and troubleshoot.
- [Coding standards](../CODING_STANDARDS.md) — naming, formatting, ownership, error handling, logging, Qt, and testing conventions.
- [Building from source](development/building.md) — prerequisites and build instructions for Windows and Linux.
- [Debug and Release configurations](development/BUILD_CONFIGURATIONS.md) — optimization, debug symbols, runtime libraries, sanitizers, and flag inspection.
- [CMake build system](development/CMAKE_SETUP.md) - presets, build options, extending the build, and troubleshooting.
- [Unit testing](development/UNIT_TESTING.md) - GoogleTest, CTest discovery, test organization, isolation, and commands.
- [Core testing](development/CORE_TESTING.md) - Core-specific test target, organization, fixtures, sanitizers, and platform instructions.
- [GitHub Actions CI](development/GITHUB_ACTIONS.md) - workflow triggers, build matrix, Qt and GoogleTest setup, caching, and troubleshooting.
- [Dependency management](development/DEPENDENCY_MANAGEMENT.md) - strategy, dependency registry, versions, license status, and offline builds.
- [License audit](development/LICENSE_AUDIT.md) - Qt, FFmpeg, and GoogleTest licensing analysis, risk classification, and commercial distribution scenarios.
- [Licensing policy](development/LICENSING_POLICY.md) - dependency acceptance rules, verification, linking, and patent review requirements.
- [MSVC Windows setup](development/MSVC_WINDOWS_SETUP.md) — Visual Studio components, MSVC and SDK checks, presets, diagnostics, and deployment preparation.
- [Linux toolchain setup](development/LINUX_TOOLCHAIN_SETUP.md) — GCC and Clang requirements, Linux presets, Qt packages, and distribution commands.
- [Qt 6 Widgets setup](development/QT6_SETUP.md) — Qt requirements, installation, discovery, and running the application.
- [C++20 setup and verification](development/CPP20_SETUP.md) — compiler requirements, standard enforcement, and the C++20 check.
- [Decision records](decisions/README.md) — why foundational choices were made.
- [Third-party notices](../THIRD_PARTY_NOTICES.md) — third-party components, copyright notices, licenses, and redistribution obligations.

Documentation describes the intended design as well as what exists today. At
version 0.1.0 the repository foundation, the `keymist_core` logging,
error-handling, core-type, UUID, timebase, and frame-rate/video-standards
foundations, the Qt-independent in-memory project data model with its timeline
data model, the Qt-independent JSON project-file library, the Qt-independent
media data model, the application lifecycle, the application configuration
service, the Qt-independent application services layer for project sessions,
media import, and timeline coordination, the Qt-independent command system with
its application commands, and a minimal Qt Widgets application with an
application settings dialog are implemented.
