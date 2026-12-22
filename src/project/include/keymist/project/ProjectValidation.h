#pragma once

#include "keymist/project/ProjectDocument.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keymist::project
{

// How serious a validation finding is.
enum class ValidationSeverity : int
{
    // The project graph is structurally broken: duplicate identities, a broken
    // bin hierarchy, or a dangling reference. The document cannot be trusted.
    Fatal = 0,

    // An object or value violates its own invariants. The graph may still be
    // traversable, but the object must be fixed.
    Error = 1,

    // Recoverable information: missing external media, unknown metadata, or
    // overlapping clips. The project remains structurally valid.
    Warning = 2,
};

constexpr std::string_view toString(ValidationSeverity severity) noexcept
{
    switch (severity)
    {
    case ValidationSeverity::Fatal:
        return "Fatal";
    case ValidationSeverity::Error:
        return "Error";
    case ValidationSeverity::Warning:
        return "Warning";
    }

    return "UnknownValidationSeverity";
}

enum class ValidationCode : int
{
    InvalidProjectIdentity = 0,
    InvalidMetadata,
    InvalidProjectSettings,
    InvalidSequenceIdentity,
    InvalidSequence,
    InvalidTrackIdentity,
    InvalidTrack,
    InvalidClip,
    InvalidMediaBin,
    InvalidMediaAsset,
    DuplicateSequenceId,
    DuplicateTrackId,
    DuplicateClipId,
    DuplicateMediaId,
    DuplicateBinId,
    DuplicateTrackOrder,
    MissingRootBin,
    MultipleRootBins,
    UnknownParentBin,
    BinHierarchyCycle,
    AssetInUnknownBin,
    UnknownMediaSourceReference,
    InvalidMediaSource,
    DuplicateMediaSourceId,
    UnknownMediaReference,
    MediaFileMissing,
    MediaFileUnavailable,
    UnknownMediaMetadata,
    SourceRangeExceedsDuration,
    OverlappingClips,
    IncompatibleClipType,
    TimelineRangeOverflow,
    InvalidMarker,
    DuplicateMarkerId,
    ClipMarkerOutOfRange,
    InvalidSequenceEnd,
    ContentBeyondSequenceEnd,
    InvalidLinkGroup,
    LinkGroupDuplicateTrack,
    IncompleteLinkGroup,
    LinkedClipsOutOfSync,
};

constexpr std::string_view toString(ValidationCode code) noexcept
{
    switch (code)
    {
    case ValidationCode::InvalidProjectIdentity:
        return "InvalidProjectIdentity";
    case ValidationCode::InvalidMetadata:
        return "InvalidMetadata";
    case ValidationCode::InvalidProjectSettings:
        return "InvalidProjectSettings";
    case ValidationCode::InvalidSequenceIdentity:
        return "InvalidSequenceIdentity";
    case ValidationCode::InvalidSequence:
        return "InvalidSequence";
    case ValidationCode::InvalidTrackIdentity:
        return "InvalidTrackIdentity";
    case ValidationCode::InvalidTrack:
        return "InvalidTrack";
    case ValidationCode::InvalidClip:
        return "InvalidClip";
    case ValidationCode::InvalidMediaBin:
        return "InvalidMediaBin";
    case ValidationCode::InvalidMediaAsset:
        return "InvalidMediaAsset";
    case ValidationCode::DuplicateSequenceId:
        return "DuplicateSequenceId";
    case ValidationCode::DuplicateTrackId:
        return "DuplicateTrackId";
    case ValidationCode::DuplicateClipId:
        return "DuplicateClipId";
    case ValidationCode::DuplicateMediaId:
        return "DuplicateMediaId";
    case ValidationCode::DuplicateBinId:
        return "DuplicateBinId";
    case ValidationCode::DuplicateTrackOrder:
        return "DuplicateTrackOrder";
    case ValidationCode::MissingRootBin:
        return "MissingRootBin";
    case ValidationCode::MultipleRootBins:
        return "MultipleRootBins";
    case ValidationCode::UnknownParentBin:
        return "UnknownParentBin";
    case ValidationCode::BinHierarchyCycle:
        return "BinHierarchyCycle";
    case ValidationCode::AssetInUnknownBin:
        return "AssetInUnknownBin";
    case ValidationCode::UnknownMediaSourceReference:
        return "UnknownMediaSourceReference";
    case ValidationCode::InvalidMediaSource:
        return "InvalidMediaSource";
    case ValidationCode::DuplicateMediaSourceId:
        return "DuplicateMediaSourceId";
    case ValidationCode::UnknownMediaReference:
        return "UnknownMediaReference";
    case ValidationCode::MediaFileMissing:
        return "MediaFileMissing";
    case ValidationCode::MediaFileUnavailable:
        return "MediaFileUnavailable";
    case ValidationCode::UnknownMediaMetadata:
        return "UnknownMediaMetadata";
    case ValidationCode::SourceRangeExceedsDuration:
        return "SourceRangeExceedsDuration";
    case ValidationCode::OverlappingClips:
        return "OverlappingClips";
    case ValidationCode::IncompatibleClipType:
        return "IncompatibleClipType";
    case ValidationCode::TimelineRangeOverflow:
        return "TimelineRangeOverflow";
    case ValidationCode::InvalidMarker:
        return "InvalidMarker";
    case ValidationCode::DuplicateMarkerId:
        return "DuplicateMarkerId";
    case ValidationCode::ClipMarkerOutOfRange:
        return "ClipMarkerOutOfRange";
    case ValidationCode::InvalidSequenceEnd:
        return "InvalidSequenceEnd";
    case ValidationCode::ContentBeyondSequenceEnd:
        return "ContentBeyondSequenceEnd";
    case ValidationCode::InvalidLinkGroup:
        return "InvalidLinkGroup";
    case ValidationCode::LinkGroupDuplicateTrack:
        return "LinkGroupDuplicateTrack";
    case ValidationCode::IncompleteLinkGroup:
        return "IncompleteLinkGroup";
    case ValidationCode::LinkedClipsOutOfSync:
        return "LinkedClipsOutOfSync";
    }

    return "UnknownValidationCode";
}

// One finding. objectId and context are diagnostic strings, not identities.
struct ValidationIssue
{
    ValidationSeverity severity = ValidationSeverity::Warning;
    ValidationCode code = ValidationCode::InvalidMetadata;
    std::string message;
    std::string objectId;
    std::string context;

    friend bool operator==(const ValidationIssue &lhs,
                           const ValidationIssue &rhs) = default;
};

// A deterministic, read-only result. Validation never mutates the project and
// never repairs it.
class ValidationReport final
{
public:
    ValidationReport() = default;

    void add(ValidationIssue issue)
    {
        issues_.push_back(std::move(issue));
    }

    [[nodiscard]] const std::vector<ValidationIssue> &issues() const noexcept
    {
        return issues_;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return issues_.empty();
    }

    [[nodiscard]] std::size_t count(ValidationSeverity severity) const noexcept;

    [[nodiscard]] bool hasFatalErrors() const noexcept
    {
        return count(ValidationSeverity::Fatal) > 0;
    }

    [[nodiscard]] bool hasErrors() const noexcept
    {
        return hasFatalErrors() || count(ValidationSeverity::Error) > 0;
    }

    [[nodiscard]] bool hasWarnings() const noexcept
    {
        return count(ValidationSeverity::Warning) > 0;
    }

    // True when there are no fatal or error findings. Warnings do not make a
    // project invalid.
    [[nodiscard]] bool isValid() const noexcept
    {
        return !hasErrors();
    }

    [[nodiscard]] bool contains(ValidationCode code) const noexcept;

private:
    std::vector<ValidationIssue> issues_;
};

// Validates the whole document without modifying it. All checks are pure,
// deterministic, and independent of the filesystem, clock, network, and GPU.
[[nodiscard]] ValidationReport
validateProject(const ProjectDocument &project);

} // namespace keymist::project
