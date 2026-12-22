#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/ProjectValidation.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

namespace keymist::project_io
{

// The project file is UTF-8 JSON with a small, explicit schema. See
// docs/architecture/PROJECT_SERIALIZATION.md for the field-by-field format,
// version policy, and security limits.
//
// In-memory serialization and deserialization never touch the filesystem,
// media files, the clock, or the network. Saving writes a temporary file in the
// destination directory, verifies it, and only then replaces the destination.
// Loading parses into a new document; it never mutates an existing one.
//
// The document is not modified by saving. In particular, saveProject() does not
// update ProjectMetadata::modifiedAt(). The editor/application owns that
// decision and should call ProjectMetadata::withModifiedAt() before saving when
// a change is being committed.

// Maximum accepted project file size. Larger inputs are rejected before JSON
// parsing so a malformed or hostile file cannot force unbounded reading.
inline constexpr std::size_t kMaxProjectFileBytes = 64U * 1024U * 1024U;

// Maximum JSON container nesting accepted by the reader.
inline constexpr std::size_t kMaxJsonNestingDepth = 32U;

// Maximum decoded length of one JSON string, in UTF-8 bytes.
inline constexpr std::size_t kMaxJsonStringBytes = 1024U * 1024U;

// Maximum number of elements accepted in one JSON array or object. Per-entity
// collections additionally use their domain limits.
inline constexpr std::size_t kMaxJsonCollectionElements = 100000U;

// A successfully loaded project and the read-only validation report produced
// after construction. Warnings (missing media, incomplete metadata, overlapping
// clips) do not prevent loading. Fatal or error findings do prevent loading.
struct ProjectLoadResult
{
    project::ProjectDocument document;
    project::ValidationReport validation;
};

// Serializes a valid project to canonical, deterministic UTF-8 JSON. The output
// has no trailing whitespace, a final newline, and a stable field order.
//
// Fails with InvalidProject when the document has fatal or error validation
// findings. Warnings are allowed. No identity, timestamp, path, rational value,
// or tick count is regenerated, rounded, or converted through floating point.
[[nodiscard]] core::errors::Result<std::string>
serializeProject(const project::ProjectDocument &project);

// Parses and validates a project file image. On success the returned document
// is structurally valid; the report may contain warnings. Fatal parse errors,
// unsupported versions, limit violations, and error-level validation findings
// return an Error and no document.
[[nodiscard]] core::errors::Result<ProjectLoadResult>
deserializeProject(std::string_view json);

// Serializes and atomically saves a project. The previous file is preserved
// until the replacement succeeds. A failure leaves the previous file untouched
// and removes the temporary file.
[[nodiscard]] core::errors::Result<void>
saveProject(const project::ProjectDocument &project,
            const std::filesystem::path &path);

// Reads and validates a project file. A missing file, unreadable file, size
// limit violation, or invalid content returns an Error. No media file is opened
// or checked and no media path is relinked.
[[nodiscard]] core::errors::Result<ProjectLoadResult>
loadProject(const std::filesystem::path &path);

// Resolves a stored media path against the directory containing the project
// file. Absolute paths, including Windows drive and UNC paths, are returned
// lexically normalized. Relative paths are joined to the project directory and
// lexically normalized. The function never checks existence, follows symbolic
// links, or touches the filesystem.
[[nodiscard]] std::filesystem::path
resolveMediaPath(const std::filesystem::path &storedPath,
                 const std::filesystem::path &projectFilePath);

} // namespace keymist::project_io
