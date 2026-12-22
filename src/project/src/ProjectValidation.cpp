#include "keymist/project/ProjectValidation.h"

#include "keymist/core/types/TimeValue.h"
#include "keymist/media/MediaTypes.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace keymist::project
{

namespace
{

template <typename Id> std::string idText(const Id &id)
{
    return id.isValid() ? id.toString() : std::string("<invalid>");
}

void addIssue(ValidationReport &report, ValidationSeverity severity,
              ValidationCode code, std::string message,
              std::string objectId = {}, std::string context = {})
{
    report.add(ValidationIssue{severity, code, std::move(message),
                               std::move(objectId), std::move(context)});
}

void validateMarkers(const std::vector<Marker> &markers,
                     const std::string &ownerContext, ValidationReport &report)
{
    for (std::size_t index = 0; index < markers.size(); ++index)
    {
        const Marker &marker = markers[index];

        if (!marker.isValid())
        {
            addIssue(report, ValidationSeverity::Error,
                     ValidationCode::InvalidMarker,
                     "marker violates its invariants", idText(marker.id()),
                     ownerContext);
        }

        for (std::size_t other = index + 1; other < markers.size(); ++other)
        {
            if (marker.id().isValid() && marker.id() == markers[other].id())
            {
                addIssue(report, ValidationSeverity::Fatal,
                         ValidationCode::DuplicateMarkerId,
                         "duplicate marker identity", idText(marker.id()),
                         ownerContext);
            }
        }
    }
}

void validateMediaCatalog(const keymist::media::MediaCatalog &catalog,
                          ValidationReport &report)
{
    const auto &sources = catalog.sources();

    for (std::size_t index = 0; index < sources.size(); ++index)
    {
        const keymist::media::MediaSource &source = sources[index];

        if (!source.isValid())
        {
            addIssue(report, ValidationSeverity::Error,
                     ValidationCode::InvalidMediaSource,
                     "media source violates its invariants",
                     idText(source.id()), "media catalog");
        }

        for (std::size_t other = index + 1; other < sources.size(); ++other)
        {
            if (source.id() == sources[other].id())
            {
                addIssue(report, ValidationSeverity::Fatal,
                         ValidationCode::DuplicateMediaSourceId,
                         "duplicate media source identity", idText(source.id()),
                         "media catalog");
            }
        }
    }
}

const keymist::media::MediaSource *findSourceForAsset(
    const MediaAsset &asset, const keymist::media::MediaCatalog &catalog)
{
    return catalog.findSource(asset.sourceId());
}

void validateMediaLibrary(const MediaLibrary &library,
                          const keymist::media::MediaCatalog &catalog,
                          ValidationReport &report)
{
    const auto &bins = library.bins();

    if (!library.rootBinId().isValid())
    {
        addIssue(report, ValidationSeverity::Fatal,
                 ValidationCode::MissingRootBin,
                 "media library has no valid root bin");
    }
    else
    {
        const MediaBin *root = library.findBin(library.rootBinId());

        if (root == nullptr)
        {
            addIssue(report, ValidationSeverity::Fatal,
                     ValidationCode::MissingRootBin,
                     "media library root bin does not exist",
                     idText(library.rootBinId()));
        }
        else if (!root->isRoot())
        {
            addIssue(report, ValidationSeverity::Fatal,
                     ValidationCode::MultipleRootBins,
                     "media library root bin has a parent",
                     idText(root->id()));
        }
    }

    std::size_t rootCount = 0;

    for (const MediaBin &bin : bins)
    {
        if (bin.isRoot())
        {
            ++rootCount;
        }
    }

    if (rootCount != 1)
    {
        addIssue(report, ValidationSeverity::Fatal,
                 ValidationCode::MultipleRootBins,
                 "media library must contain exactly one root bin");
    }

    for (std::size_t index = 0; index < bins.size(); ++index)
    {
        const MediaBin &bin = bins[index];

        if (!bin.isValid())
        {
            addIssue(report, ValidationSeverity::Error,
                     ValidationCode::InvalidMediaBin,
                     "media bin violates its invariants", idText(bin.id()));
        }

        for (std::size_t other = index + 1; other < bins.size(); ++other)
        {
            if (bin.id() == bins[other].id())
            {
                addIssue(report, ValidationSeverity::Fatal,
                         ValidationCode::DuplicateBinId,
                         "duplicate media bin identity", idText(bin.id()));
            }
        }

        if (!bin.isRoot() &&
            library.findBin(*bin.parentId()) == nullptr)
        {
            addIssue(report, ValidationSeverity::Fatal,
                     ValidationCode::UnknownParentBin,
                     "media bin references a parent that does not exist",
                     idText(bin.id()));
        }

        std::size_t steps = 0;
        const MediaBin *current = &bin;

        while (!current->isRoot())
        {
            if (++steps > bins.size())
            {
                addIssue(report, ValidationSeverity::Fatal,
                         ValidationCode::BinHierarchyCycle,
                         "media bin hierarchy contains a cycle",
                         idText(bin.id()));
                break;
            }

            current = library.findBin(*current->parentId());

            if (current == nullptr)
            {
                break;
            }
        }
    }

    const auto &assets = library.assets();

    for (std::size_t index = 0; index < assets.size(); ++index)
    {
        const MediaAsset &asset = assets[index];

        if (!asset.isValid())
        {
            addIssue(report, ValidationSeverity::Error,
                     ValidationCode::InvalidMediaAsset,
                     "media asset violates its invariants", idText(asset.id()));
        }

        for (std::size_t other = index + 1; other < assets.size(); ++other)
        {
            if (asset.id() == assets[other].id())
            {
                addIssue(report, ValidationSeverity::Fatal,
                         ValidationCode::DuplicateMediaId,
                         "duplicate media asset identity", idText(asset.id()));
            }
        }

        if (library.findBin(asset.binId()) == nullptr)
        {
            addIssue(report, ValidationSeverity::Fatal,
                     ValidationCode::AssetInUnknownBin,
                     "media asset references a bin that does not exist",
                     idText(asset.id()));
        }

        const keymist::media::MediaSource *source =
            findSourceForAsset(asset, catalog);

        if (source == nullptr)
        {
            addIssue(report, ValidationSeverity::Fatal,
                     ValidationCode::UnknownMediaSourceReference,
                     "media asset references a source that does not exist in "
                     "this project",
                     idText(asset.id()));
            continue;
        }

        if (!source->isValid())
        {
            addIssue(report, ValidationSeverity::Error,
                     ValidationCode::InvalidMediaSource,
                     "media asset references an invalid media source",
                     idText(asset.id()));
        }

        const keymist::media::MediaAvailability availability =
            source->location().availability();

        if (availability == keymist::media::MediaAvailability::Missing)
        {
            addIssue(report, ValidationSeverity::Warning,
                     ValidationCode::MediaFileMissing,
                     "media file is marked missing; the asset and source are "
                     "preserved",
                     idText(asset.id()));
        }
        else if (keymist::media::requiresMediaAttention(availability))
        {
            addIssue(report, ValidationSeverity::Warning,
                     ValidationCode::MediaFileUnavailable,
                     "media file is unavailable; the asset and source are "
                     "preserved",
                     idText(asset.id()));
        }

        if (source->status() != keymist::media::MetadataStatus::Detected)
        {
            addIssue(report, ValidationSeverity::Warning,
                     ValidationCode::UnknownMediaMetadata,
                     "source metadata is incomplete; no values are assumed",
                     idText(asset.id()));
        }
    }
}

void validateClip(const Clip &clip, const MediaLibrary &library,
                  const keymist::media::MediaCatalog &catalog,
                  const std::string &trackContext, ValidationReport &report)
{
    if (!clip.isValid())
    {
        addIssue(report, ValidationSeverity::Error,
                 ValidationCode::InvalidClip,
                 "clip violates its invariants", idText(clip.id()),
                 trackContext);
    }
    else
    {
        constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
        const std::int64_t start = clip.timelineStart().ticks();
        const std::int64_t duration = clip.sourceDuration().ticks();

        if (start > 0 && duration > kMax - start)
        {
            addIssue(report, ValidationSeverity::Error,
                     ValidationCode::TimelineRangeOverflow,
                     "clip timeline range exceeds the representable maximum",
                     idText(clip.id()), trackContext);
        }
    }

    validateMarkers(clip.markers(), trackContext, report);

    for (const Marker &marker : clip.markers())
    {
        if (marker.isValid() &&
            !clip.sourceRange().contains(marker.position()))
        {
            addIssue(report, ValidationSeverity::Error,
                     ValidationCode::ClipMarkerOutOfRange,
                     "clip marker lies outside the clip's source range",
                     idText(marker.id()), trackContext);
        }
    }

    const MediaAsset *asset = library.findAsset(clip.mediaId());

    if (asset == nullptr)
    {
        addIssue(report, ValidationSeverity::Fatal,
                 ValidationCode::UnknownMediaReference,
                 "clip references media that does not exist in this project",
                 idText(clip.id()), trackContext);
        return;
    }

    const keymist::media::MediaSource *source =
        catalog.findSource(asset->sourceId());

    if (source == nullptr)
    {
        addIssue(report, ValidationSeverity::Fatal,
                 ValidationCode::UnknownMediaSourceReference,
                 "clip references an asset whose media source is missing",
                 idText(clip.id()), trackContext);
        return;
    }

    const auto &duration = source->duration();

    if (duration.has_value() && clip.sourceRange().end() > *duration)
    {
        addIssue(report, ValidationSeverity::Error,
                 ValidationCode::SourceRangeExceedsDuration,
                 "clip source range ends after the known source duration",
                 idText(clip.id()), trackContext);
    }
}

void validateClips(const Track &track, const MediaLibrary &library,
                   const keymist::media::MediaCatalog &catalog,
                   const std::string &trackContext, ValidationReport &report)
{
    const auto &clips = track.clips();

    for (std::size_t index = 0; index < clips.size(); ++index)
    {
        const Clip &clip = clips[index];
        validateClip(clip, library, catalog, trackContext, report);

        if (clip.isValid() &&
            !isClipTypeCompatibleWith(clip.type(), track.type()))
        {
            addIssue(report, ValidationSeverity::Error,
                     ValidationCode::IncompatibleClipType,
                     "clip type does not match the owning track type",
                     idText(clip.id()), trackContext);
        }

        for (std::size_t other = index + 1; other < clips.size(); ++other)
        {
            if (clips[index].id() == clips[other].id())
            {
                addIssue(report, ValidationSeverity::Fatal,
                         ValidationCode::DuplicateClipId,
                         "duplicate clip identity", idText(clips[index].id()),
                         trackContext);
            }
        }
    }

    std::vector<const Clip *> ordered;
    ordered.reserve(clips.size());

    for (const Clip &clip : clips)
    {
        if (clip.isValid())
        {
            ordered.push_back(&clip);
        }
    }

    std::sort(ordered.begin(), ordered.end(),
              [](const Clip *lhs, const Clip *rhs)
              {
                  if (lhs->timelineStart() != rhs->timelineStart())
                  {
                      return lhs->timelineStart() < rhs->timelineStart();
                  }

                  return lhs->id() < rhs->id();
              });

    for (std::size_t index = 1; index < ordered.size(); ++index)
    {
        const Clip &previous = *ordered[index - 1];
        const Clip &current = *ordered[index];
        const core::types::TimeValue previousEnd =
            previous.timelineStart() + previous.sourceRange().duration();

        if (current.timelineStart() < previousEnd)
        {
            addIssue(
                report, ValidationSeverity::Warning,
                ValidationCode::OverlappingClips,
                "clips overlap on the same track in the current model",
                idText(current.id()), trackContext);
        }
    }
}

void validateLinkGroups(const Sequence &sequence,
                        const std::string &sequenceContext,
                        ValidationReport &report)
{
    struct LinkMember
    {
        const Track *track = nullptr;
        const Clip *clip = nullptr;
    };

    std::map<core::types::LinkGroupId, std::vector<LinkMember>> groups;

    for (const Track &track : sequence.tracks())
    {
        for (const Clip &clip : track.clips())
        {
            if (!clip.linkGroup().has_value())
            {
                continue;
            }

            const core::types::LinkGroupId &groupId = *clip.linkGroup();

            if (!groupId.isValid())
            {
                addIssue(report, ValidationSeverity::Error,
                         ValidationCode::InvalidLinkGroup,
                         "clip has an invalid link group identity",
                         idText(clip.id()), sequenceContext);
                continue;
            }

            groups[groupId].push_back(LinkMember{&track, &clip});
        }
    }

    for (const auto &[groupId, members] : groups)
    {
        const std::string context =
            sequenceContext + ", link group " + idText(groupId);

        if (members.size() < 2)
        {
            addIssue(report, ValidationSeverity::Warning,
                     ValidationCode::IncompleteLinkGroup,
                     "link group contains fewer than two clips",
                     idText(groupId), sequenceContext);
        }

        const Clip &first = *members.front().clip;

        for (std::size_t index = 0; index < members.size(); ++index)
        {
            const Clip &clip = *members[index].clip;

            if (clip.timelineStart() != first.timelineStart() ||
                clip.timelineEnd() != first.timelineEnd())
            {
                addIssue(report, ValidationSeverity::Warning,
                         ValidationCode::LinkedClipsOutOfSync,
                         "linked clips do not share the same timeline start and "
                         "duration",
                         idText(clip.id()), context);
            }

            for (std::size_t other = index + 1; other < members.size();
                 ++other)
            {
                if (members[index].track->id() == members[other].track->id())
                {
                    addIssue(report, ValidationSeverity::Error,
                             ValidationCode::LinkGroupDuplicateTrack,
                             "link group contains more than one clip on the "
                             "same track",
                             idText(members[other].clip->id()), context);
                }
            }
        }
    }
}

void validateSequences(const ProjectDocument &project,
                       ValidationReport &report)
{
    const auto &library = project.mediaLibrary();
    const auto &catalog = project.mediaCatalog();
    const auto &sequences = project.sequences();

    for (std::size_t sequenceIndex = 0; sequenceIndex < sequences.size();
         ++sequenceIndex)
    {
        const Sequence &sequence = sequences[sequenceIndex];
        const std::string sequenceContext =
            "sequence " + idText(sequence.id());

        if (!sequence.id().isValid())
        {
            addIssue(report, ValidationSeverity::Fatal,
                     ValidationCode::InvalidSequenceIdentity,
                     "sequence identity must not be Nil");
        }

        if (!isValidObjectName(sequence.name()) ||
            !sequence.config().isValid())
        {
            addIssue(report, ValidationSeverity::Error,
                     ValidationCode::InvalidSequence,
                     "sequence violates its invariants",
                     idText(sequence.id()));
        }

        if (sequence.explicitEnd().has_value())
        {
            const core::types::TimeValue explicitEnd = *sequence.explicitEnd();

            if (explicitEnd.isNegative())
            {
                addIssue(report, ValidationSeverity::Error,
                         ValidationCode::InvalidSequenceEnd,
                         "explicit sequence end must not be negative",
                         idText(sequence.id()), sequenceContext);
            }
            else if (explicitEnd < sequence.contentEnd())
            {
                addIssue(report, ValidationSeverity::Warning,
                         ValidationCode::ContentBeyondSequenceEnd,
                         "clip content extends beyond the explicit sequence end",
                         idText(sequence.id()), sequenceContext);
            }
        }

        validateMarkers(sequence.markers(), sequenceContext, report);

        for (std::size_t other = sequenceIndex + 1; other < sequences.size();
             ++other)
        {
            if (sequence.id() == sequences[other].id())
            {
                addIssue(report, ValidationSeverity::Fatal,
                         ValidationCode::DuplicateSequenceId,
                         "duplicate sequence identity", idText(sequence.id()));
            }
        }

        const auto &tracks = sequence.tracks();

        for (std::size_t trackIndex = 0; trackIndex < tracks.size();
             ++trackIndex)
        {
            const Track &track = tracks[trackIndex];
            const std::string trackContext =
                sequenceContext + ", track " + idText(track.id());

            if (!track.id().isValid())
            {
                addIssue(report, ValidationSeverity::Fatal,
                         ValidationCode::InvalidTrackIdentity,
                         "track identity must not be Nil", {}, trackContext);
            }

            if (!isValidObjectName(track.name()) ||
                !isKnownTrackType(track.type()))
            {
                addIssue(report, ValidationSeverity::Error,
                         ValidationCode::InvalidTrack,
                         "track violates its invariants", idText(track.id()),
                         sequenceContext);
            }

            for (std::size_t other = trackIndex + 1; other < tracks.size();
                 ++other)
            {
                if (track.id() == tracks[other].id())
                {
                    addIssue(report, ValidationSeverity::Fatal,
                             ValidationCode::DuplicateTrackId,
                             "duplicate track identity", idText(track.id()),
                             sequenceContext);
                }

                if (track.type() == tracks[other].type() &&
                    track.order() == tracks[other].order())
                {
                    addIssue(report, ValidationSeverity::Error,
                             ValidationCode::DuplicateTrackOrder,
                             "two tracks of the same type share an order value",
                             idText(track.id()), sequenceContext);
                }
            }

            validateClips(track, library, catalog, trackContext, report);
        }

        validateLinkGroups(sequence, sequenceContext, report);
    }
}

} // namespace

std::size_t ValidationReport::count(ValidationSeverity severity) const noexcept
{
    std::size_t result = 0;

    for (const ValidationIssue &issue : issues_)
    {
        if (issue.severity == severity)
        {
            ++result;
        }
    }

    return result;
}

bool ValidationReport::contains(ValidationCode code) const noexcept
{
    return std::any_of(issues_.begin(), issues_.end(),
                       [code](const ValidationIssue &issue)
                       { return issue.code == code; });
}

ValidationReport validateProject(const ProjectDocument &project)
{
    ValidationReport report;

    if (!project.id().isValid())
    {
        addIssue(report, ValidationSeverity::Fatal,
                 ValidationCode::InvalidProjectIdentity,
                 "project identity must not be Nil");
    }

    if (!project.metadata().isValid())
    {
        addIssue(report, ValidationSeverity::Error,
                 ValidationCode::InvalidMetadata,
                 "project metadata violates its invariants");
    }

    if (!project.settings().isValid())
    {
        addIssue(report, ValidationSeverity::Error,
                 ValidationCode::InvalidProjectSettings,
                 "project settings violate their invariants");
    }

    validateMediaCatalog(project.mediaCatalog(), report);
    validateMediaLibrary(project.mediaLibrary(), project.mediaCatalog(), report);
    validateSequences(project, report);

    return report;
}

} // namespace keymist::project
