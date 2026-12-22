# Project serialization and file I/O

This document specifies the Keymist project file: how an in-memory
`ProjectDocument` becomes a file, how a file becomes a validated document, the
schema and version policy, media path handling, resource limits, and the safety
rules around saving and loading.

The implementation lives in the `keymist_project_io` library under
`src/project_io/`. It is Qt-free, uses only the C++20 standard library and the
existing Keymist modules, and never opens, probes, decodes, or relinks media.

## 1. Scope

Implemented:

- `serializeProject()`: `ProjectDocument` → canonical UTF-8 JSON string.
- `deserializeProject()`: JSON string → staged `ProjectDocument` plus a
  `ValidationReport`.
- `saveProject()`: serialize, write to a temporary file in the destination
  directory, verify, and atomically replace the destination.
- `loadProject()`: read a bounded file, then deserialize and validate it.
- `resolveMediaPath()`: lexical resolution of a stored media path against the
  project file location.

Deliberately not implemented:

- Autosave, recovery sessions, backup rotation, and backup management UI.
- Schema migrations. Version 1.0 rejects older majors instead of migrating.
- Media relinking UI, import UI, media existence checks, or filesystem scanning.
- Dirty tracking, undo/redo, and document change notification.
- Compression, binary encoding, archives, databases, or embedded media bytes.
- Streaming parse/save. A project is small enough for one bounded in-memory
  image.

## 2. Format selection

The project file is **UTF-8 JSON**, written compactly (no indentation) with a
stable field order and one final newline. The schema is explicit and owned by
`keymist_project_io`; it is not a reflection of C++ layout.

Why JSON:

- Every persisted value already has an exact representation: UUIDs as text,
  rational timing as two integers, editing time as integer 240 kHz ticks, and
  wall-clock time as seconds plus nanoseconds. No value needs a floating-point
  round trip.
- A text format is inspectable, diffable, and recoverable with ordinary tools
  when a project fails to open.
- It avoids a hand-written binary format, an archive container, and any new
  compression or serialization dependency.

Rejected alternatives:

- **Custom binary**: faster and smaller, but every field would need a manual
  layout, endianness policy, and compatibility discipline for no current
  benefit. Media bytes are not stored, so files remain small.
- **Archive/container**: ZIP-like packaging implies media archiving, compression,
  and a second format to secure and migrate. The project references media
  instead of embedding it.
- **Third-party JSON or serialization library**: the required subset is small
  (strict objects, arrays, strings, exact integers, booleans). An in-tree reader
  and writer keep strict limits, deterministic output, and zero new licensing
  surface. See `ProjectIoError.h`, `JsonValue.*`, and `ProjectSchema.*`.

## 3. Library boundary

`keymist_project` remains the pure in-memory domain model: no files, no JSON, no
serialization types. `keymist_project_io` depends on `keymist_project`,
`keymist_media`, and `keymist_core`, and is the only place that knows the file
schema.

```text
keymist_project_io -> keymist_project -> keymist_media -> keymist_core
                   -> keymist_media
                   -> keymist_core
```

Public header: `keymist/project_io/ProjectFile.h`. Implementation files under
`src/project_io/src/`:

| File | Responsibility |
| --- | --- |
| `JsonValue.h/.cpp` | Strict JSON parser and deterministic writer, UTF-8 validation, resource limits. |
| `ProjectSchema.h/.cpp` | Stable on-disk spellings and parsing for every persisted enum. |
| `ProjectWriter.cpp` | `ProjectDocument` → JSON. |
| `ProjectReader.cpp` | JSON → staged domain values → validated document. |
| `ProjectFile.cpp` | File reading, temporary-file save, atomic replace, media path resolution. |
| `ProjectIoError.h` | Shared error factory using the project-file error codes. |

The `ProjectLoadResult` value carries the document and the validation report:

```cpp
struct ProjectLoadResult
{
    project::ProjectDocument document;
    project::ValidationReport validation;
};
```

## 4. Public API and failure behavior

```cpp
Result<std::string> serializeProject(const ProjectDocument &project);
Result<ProjectLoadResult> deserializeProject(std::string_view json);
Result<void> saveProject(const ProjectDocument &project,
                         const std::filesystem::path &path);
Result<ProjectLoadResult> loadProject(const std::filesystem::path &path);
std::filesystem::path resolveMediaPath(const std::filesystem::path &storedPath,
                                       const std::filesystem::path &projectFilePath);
```

- Serialization validates the document first. `ProjectDocument::isValid()`
  failure or any `Fatal`/`Error` validation finding returns
  `ErrorCode::InvalidProject`. Warnings, such as missing media, do not block
  writing.
- Deserialization returns a new document. It never accepts an existing document
  to mutate, so a failed load cannot partially update the active project.
- Loading rejects any fatal or error-level validation finding with
  `ErrorCode::ProjectFileInvalid`. A document that is valid but has warnings
  (missing media, unavailable media, unknown metadata) loads successfully and
  returns those warnings in `ProjectLoadResult::validation`.
- Errors are structured `Error` values. The project-file codes are:

| Code | Value | Meaning |
| --- | --- | --- |
| `ProjectFileInvalid` | 201 | Malformed JSON, schema violation, unknown field, duplicate key, invalid enum text, or error-level validation. |
| `ProjectFileUnsupportedVersion` | 202 | Unsupported file format major or minor version. |
| `ProjectFileTooLarge` | 203 | File or input exceeds `kMaxProjectFileBytes`. |
| `ProjectFileResourceLimit` | 204 | A string or collection exceeds its configured limit. |

Filesystem failures reuse the existing file codes: `FileNotFound`,
`FileAccessDenied`, `FileReadFailed`, `FileWriteFailed`, and
`InvalidArgument`. Domain construction failures are reported as
`ProjectFileInvalid` with context names such as `$.project.sequences[0].tracks`.

## 5. Schema

Top-level shape:

```json
{
  "format": "keymist-project",
  "formatVersion": "1.0.0",
  "project": {
    "id": "018f0a1e-7b2c-7a4d-8e9f-000000000010",
    "metadata": {
      "name": "Example",
      "createdAt": { "seconds": 1700000000, "nanoseconds": 123456789 },
      "modifiedAt": { "seconds": 1700000100, "nanoseconds": 987654321 },
      "applicationVersion": "0.1.0",
      "description": "",
      "author": ""
    },
    "settings": {
      "defaultSequence": {
        "format": {
          "resolution": { "width": 1920, "height": 1080 },
          "frameRate": { "numerator": 30000, "denominator": 1001 },
          "scan": { "mode": "progressive", "fieldOrder": "progressive" },
          "pixelAspectRatio": { "numerator": 1, "denominator": 1 },
          "colorimetry": "bt709"
        }
      }
    },
    "sequences": [
      {
        "id": "018f0a1e-7b2c-7a4d-8e9f-000000000040",
        "name": "Main Sequence",
        "config": { "format": { "...": "same shape as defaultSequence.format" } },
        "explicitEnd": 7200000,
        "tracks": [
          {
            "id": "018f0a1e-7b2c-7a4d-8e9f-000000000050",
            "name": "V1",
            "type": "video",
            "order": 0,
            "enabled": true,
            "locked": false,
            "muted": false,
            "clips": [
              {
                "id": "018f0a1e-7b2c-7a4d-8e9f-000000000070",
                "mediaId": "018f0a1e-7b2c-7a4d-8e9f-000000000020",
                "type": "video",
                "timelineStart": 1200000,
                "sourceRange": { "start": 24000, "end": 504000 },
                "linkGroup": "018f0a1e-7b2c-7a4d-8e9f-000000000060",
                "name": "Linked video",
                "enabled": true,
                "markers": [
                  {
                    "id": "018f0a1e-7b2c-7a4d-8e9f-000000000080",
                    "name": "Clip mark",
                    "position": 24240
                  }
                ]
              }
            ]
          }
        ],
        "markers": []
      }
    ],
    "mediaLibrary": {
      "rootBinId": "018f0a1e-7b2c-7a4d-8e9f-000000000030",
      "bins": [
        {
          "id": "018f0a1e-7b2c-7a4d-8e9f-000000000030",
          "name": "Media",
          "parentId": null
        }
      ],
      "assets": [
        {
          "id": "018f0a1e-7b2c-7a4d-8e9f-000000000020",
          "sourceId": "018f0a1e-7b2c-7a4d-8e9f-000000000001",
          "displayName": "Clip",
          "binId": "018f0a1e-7b2c-7a4d-8e9f-000000000032",
          "importedAt": { "seconds": 1700000050, "nanoseconds": 42 }
        }
      ]
    },
    "mediaCatalog": {
      "sources": [
        {
          "id": "018f0a1e-7b2c-7a4d-8e9f-000000000001",
          "originalFileName": "clip one.mp4",
          "sourceType": "localFile",
          "category": "video",
          "location": {
            "originalPath": "assets/素材/clip one.mp4",
            "currentPath": "D:/Media/クリップ one.mp4",
            "availability": "available"
          },
          "fileIdentity": {
            "sizeBytes": 123456789,
            "lastModified": { "seconds": 1700000000, "nanoseconds": 123456789 },
            "canonicalPath": "D:\\Media\\クリップ one.mp4",
            "fingerprint": "sha256:0123456789abcdef"
          },
          "format": {
            "identifier": "mp4",
            "displayName": "MPEG-4",
            "mimeType": "video/mp4",
            "fileExtension": "mp4"
          },
          "duration": 4800000,
          "status": "detected",
          "image": { "...": "image metadata when present" },
          "streams": [
            {
              "index": 0,
              "type": "video",
              "codec": { "identifier": "h264", "displayName": "H.264" },
              "language": "und",
              "title": "Main video",
              "duration": 4800000,
              "bitrateBitsPerSecond": 5000000,
              "status": "detected",
              "video": {
                "resolution": { "width": 1920, "height": 1080 },
                "nominalFrameRate": { "numerator": 30000, "denominator": 1001 },
                "averageFrameRate": { "numerator": 60000, "denominator": 1001 },
                "frameRateMode": "variable",
                "timebase": { "numerator": 1001, "denominator": 30000 },
                "scan": { "mode": "interlaced", "fieldOrder": "topFieldFirst" },
                "pixelAspectRatio": { "numerator": 4, "denominator": 3 },
                "color": { "colorimetry": "bt2020", "matrix": "bt2020NonConstant", "range": "full" },
                "bitDepth": 10,
                "pixelFormat": "yuv420p10le",
                "bitrateBitsPerSecond": 5000000,
                "duration": 4800000,
                "timestampRange": { "start": -1000, "end": 4800000 }
              }
            }
          ]
        }
      ]
    }
  }
}
```

The example is reformatted for readability. The writer emits the same members in
the same order on one line, with no insignificant whitespace, followed by a
single `\n`.

Schema rules:

- Identities are canonical UUID text and are never regenerated, reordered, or
  derived from array positions. Nil identities are rejected.
- Editing times and durations are integer **ticks** in the 240 kHz editing
  timebase. Times are decoded into `TimeValue`; nanoseconds and seconds are never
  used for editing time.
- Rational values and frame rates are `{numerator, denominator}` integer pairs,
  normalized by the existing domain factories. No floating-point value is read or
  written.
- Wall-clock times are `{seconds, nanoseconds}` with
  `0 <= nanoseconds < 1000000000`.
- Versions (`formatVersion`, `applicationVersion`) are dotted text such as
  `"1.0.0"`.
- Enums use the stable lowercase spellings in `ProjectSchema.cpp`. Numeric enum
  values are never persisted.
- Optional members are omitted when absent. Required members are always written.
  An empty vector is written as `[]`, never omitted.
- `parentId` of the media library root bin is `null`.
- Media paths are stored as UTF-8 path text exactly as the domain value exposes
  it. See section 7.
- Object keys are matched exactly. Unknown fields, duplicate keys, missing
  required members, and wrong JSON types are rejected. This keeps a newer
  writer's data from being silently discarded by an older reader.

## 6. Version policy

The header `formatVersion` is authoritative. The reader requires major **1** and
minor **0**; the patch component is accepted and ignored. The header version is
also what the reader supplies to the loaded `ProjectMetadata`; a file cannot
claim a different metadata format version. The writer refuses to write a
document whose format version is not the supported 1.0.

| File version | Result |
| --- | --- |
| `1.0.x` | Accepted. |
| `1.1.0` or any newer minor | Rejected with `ProjectFileUnsupportedVersion`; the file may contain fields this reader does not understand. |
| `2.0.0` or any newer major | Rejected with `ProjectFileUnsupportedVersion`. |
| `0.x.y` | Rejected with `ProjectFileUnsupportedVersion`; no down-migration exists. |

Changing the schema in an incompatible way requires a major bump. Compatible
additive changes require a minor bump and corresponding reader support. No
automatic migration is implemented, so a failed version check never alters the
file or a document. A future migration must be explicit, deterministic, and
tested against kept fixtures.

Patch releases signal fixes that do not change the schema.

## 7. Media path portability

`MediaLocation` stores an `originalPath` and a `currentPath`. Both are persisted
as UTF-8 path text and restored exactly, including Unicode and platform
separators. The file does not store a separate "stored" or "resolved" path; that
would be transient derived data.

`resolveMediaPath(storedPath, projectFilePath)`:

- Empty input returns an empty path.
- An absolute path (Windows drive, UNC, or POSIX) is returned lexically
  normalized.
- A relative path is joined to the directory containing the project file and
  lexically normalized. `..` segments are resolved textually and may escape the
  project directory; that is a policy decision for the caller, not a hidden
  rejection.
- If the project path has no parent, a relative path is only normalized.
- The function never checks existence, never reads the filesystem, never follows
  symbolic links, and never relinks a source.

A missing or unavailable media file is a **warning**, not a load failure. Loading
never checks media, never deletes an asset, and never substitutes a path.
Availability is restored as stored; a caller that wants to re-evaluate it must
do so explicitly and then update the catalog.

## 8. Safe save

`saveProject()` never writes the destination in place and never truncates an
existing valid project before the new bytes are durable:

1. Serialize and validate the document in memory.
2. Verify that the destination parent exists and is a directory, and that the
   destination is not a directory.
3. Create a unique temporary file in the **same directory** as the destination
   (for example `project.keymist.tmp-<stamp>-<attempt>`). This keeps the final
   replace on one filesystem.
4. Write every byte, flush, close, and check the stream state.
5. Reopen the temporary file and compare its bytes with the serialized image.
6. Atomically replace the destination:
   - Windows: `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.
   - POSIX: `rename()`.
7. Report success only after the replacement succeeds.

On any failure the temporary file is removed, the previous destination is left
untouched, and an error is returned. A failed save neither changes the
document's contents nor its `modifiedAt`.

`saveProject()` is not a transaction in the database sense: a process crash or
power loss during the replace is outside the guarantee. It is designed so that a
normal write, flush, verify, permission, lock, or replace failure cannot destroy
the previous project.

**Who updates `modifiedAt`:** the caller. Saving is not an edit and does not
change metadata. Before committing a change, the editor should call
`ProjectMetadata::withModifiedAt()` (or construct new metadata) and set it on the
document. This keeps "what was saved" identical to "what the user saw".

## 9. Transactional load

`loadProject()` reads a bounded byte image and calls `deserializeProject()`. The
deserializer:

1. Rejects input larger than `kMaxProjectFileBytes` before parsing.
2. Parses JSON with depth, string, and collection limits.
3. Validates the header format name and version.
4. Reads every value into local variables and staged domain values. Nothing is
   written into an existing document.
5. Constructs the document through the full domain factories, which re-check
   invariants and preserve all loaded identities.
6. Runs `validateProject()` on the new document.
7. Returns the document plus report for warnings, or an error for fatal/error
   findings.

A parse error, unsupported version, schema violation, resource-limit violation,
factory failure, or error-level validation finding returns an `Error` and no
document. A partially read document is never exposed. The caller can keep its
current document open and show a diagnostic.

Malformed input is untrusted input. The reader performs no `eval`, plugin load,
network access, external command, or media open, and it does not resolve paths
while parsing.

## 10. Resource limits

| Limit | Constant | Default |
| --- | --- | --- |
| Maximum project file / input size | `kMaxProjectFileBytes` | 64 MiB |
| Maximum JSON nesting depth | `kMaxJsonNestingDepth` | 32 |
| Maximum decoded JSON string size | `kMaxJsonStringBytes` | 1 MiB |
| Maximum elements in one array or object | `kMaxJsonCollectionElements` | 100,000 |

Integers are parsed with `std::from_chars` into the destination type. Overflow,
leading zeros, a leading `+`, a decimal point, an exponent, or a negative value
where unsigned is required is rejected. Domain limits still apply on top of the
JSON limits: name lengths, track/clip counts, and validation rules are enforced by
the factories and `validateProject()`.

Strings must be valid UTF-8. Invalid byte sequences, unpaired surrogate escapes,
and embedded NUL characters are rejected.

## 11. Persistent versus transient data

Persisted (part of the document and round-tripped exactly):

- Project identity, metadata, format and application versions, timestamps.
- Project settings, every sequence, sequence configuration, explicit end.
- Tracks in order, track state, clips, clip source ranges, timeline placement,
  clip state, link groups, and clip markers.
- Sequence markers.
- Media library root, bins, parent relationships, assets, and import times.
- Media catalog sources, technical metadata, stream metadata, file identity, and
  stored media paths and availability.

Not persisted (transient or regenerable):

- Selection, playhead, panel layout, zoom, scroll position, and undo history.
- Dirty flags and modified indicators. `modifiedAt` is persisted as metadata, but
  the decision to update it belongs to the editor.
- Resolved media paths, existence checks, and availability re-evaluation.
- Thumbnails, waveforms, proxies, decoded frames, playback buffers, and render
  caches.
- Application preferences, window geometry, recent-project lists, and logs.
- Media bytes. The file stores references and metadata only.

## 12. Determinism and performance

- The writer emits members in a fixed order, uses exact integer formatting, and
  emits no locale-dependent text. Equal documents produce byte-identical output.
- Serialization makes one output string and does not copy the document, media
  bytes, or catalogs. Catalogs and collections are traversed once.
- Deserialization builds staged values and moves them into the document; it does
  not retain the JSON tree after returning.
- No streaming parser is used. At the 64 MiB limit, a single bounded in-memory
  image is simpler and safer than an incremental parser, and the file excludes
  media payloads.

## 13. Threading

`keymist_project_io` adds no global mutable state, threads, or caches. All
functions are reentrant for distinct inputs. The document remains a single-owner
value: the caller must not mutate it concurrently with serialization. Saving may
be called from a worker thread if the caller guarantees exclusive access to the
document and destination path.

## 14. Errors and logging

`keymist_project_io` returns `Result` values and never throws for expected
failures. It does not log; callers decide whether and where to report. Error
details include JSON paths and validation issue text to make a failed load
diagnosable. Domain errors keep their original codes and gain context such as
`loading project` or `saving project`.

## 15. Testing

Tests live in `tests/project_io/` and use only in-memory values, fixed UUIDs, and
the shared `TemporaryDirectory`. No media file is opened, probed, decoded, or
downloaded, and no test depends on the wall clock.

Covered:

- Full rich-document round trip with exact equality, including identities,
  fractional frame rates, timebases, ticks, Unicode paths, link groups, markers,
  bins, assets, image metadata, and stream metadata.
- Deterministic output, stable re-serialization, single trailing newline, and
  platform-independent line endings.
- Version acceptance and rejection (patch, newer minor, newer major, older
  major), malformed JSON, duplicate keys, unknown fields, wrong format name,
  missing sections, invalid UTF-8, and nesting/string limits.
- Save/load through a real temporary directory, destination-directory failures,
  destination-is-directory failure, missing, corrupt, and truncated files.
- A failed save preserving the previous file byte-for-byte and its timestamp, and
  leaving no temporary file behind.
- Save not mutating the document or `modifiedAt`.
- Missing media loading as a warning.
- Relative, traversal, absolute, Windows drive, UNC, empty, and no-parent media
  path resolution.

## 16. Known limitations

- No schema migration: version 1.0 files only.
- No backup rotation, autosave, recovery, or crash journal.
- No media existence check or automatic relink; availability is whatever the
  file says.
- No incremental or streaming I/O and no compression.
- The atomic replace relies on the platform rename primitive; a crash exactly
  during replacement is not covered.
- File version 1.0 does not store effects, keyframes, transitions, nested
  sequences, or audio routing because those domain models do not exist yet. Adding
  any of them requires a documented schema change and version review.
- The JSON reader/writer are private to `keymist_project_io`; they are not a
  general-purpose JSON library and intentionally reject extensions such as
  comments, trailing commas, and duplicate keys.
