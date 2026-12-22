#include "keymist/project_io/ProjectFile.h"

#include "JsonValue.h"
#include "ProjectIoError.h"
#include "ProjectSchema.h"

#include "keymist/core/types/Rational.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/types/Version.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/media/MediaSource.h"
#include "keymist/project/Clip.h"
#include "keymist/project/Marker.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/Sequence.h"
#include "keymist/project/Track.h"

#include <chrono>
#include <exception>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::project_io
{

namespace
{

using detail::JsonWriter;
using namespace keymist;
using project::kProjectFormatVersion;
using project::ProjectDocument;
using project::ValidationIssue;
using project::ValidationReport;

bool isSupportedFormatVersion(const core::types::Version &version) noexcept
{
    return version.major() == kProjectFormatVersion.major() &&
           version.minor() == kProjectFormatVersion.minor();
}

std::string firstValidationIssue(const ValidationReport &report)
{
    if (report.empty())
    {
        return "project validation failed";
    }

    const ValidationIssue &issue = report.issues().front();
    std::string text = std::string(toString(issue.severity));
    text += " ";
    text += std::string(toString(issue.code));
    text += ": ";
    text += issue.message;

    if (!issue.objectId.empty())
    {
        text += " [object ";
        text += issue.objectId;
        text += "]";
    }

    if (!issue.context.empty())
    {
        text += " (";
        text += issue.context;
        text += ")";
    }

    return text;
}

bool pathToUtf8(const std::filesystem::path &path, std::string &out)
{
    try
    {
        const std::u8string text = path.u8string();
        out.assign(reinterpret_cast<const char *>(text.data()), text.size());
        return true;
    }
    catch (const std::exception &)
    {
        return false;
    }
}

void writePath(JsonWriter &writer, const std::filesystem::path &path)
{
    std::string text;

    if (!pathToUtf8(path, text))
    {
        writer.setError("path cannot be represented as UTF-8");
        return;
    }

    writer.string(text);
}

void writeVersion(JsonWriter &writer, const core::types::Version &version)
{
    writer.string(version.toString());
}

void writeRational(JsonWriter &writer, const core::types::Rational &value)
{
    writer.beginObject();
    writer.key("numerator");
    writer.number(value.numerator());
    writer.key("denominator");
    writer.number(value.denominator());
    writer.endObject();
}

void writeFrameRate(JsonWriter &writer, const core::time::FrameRate &value)
{
    writeRational(writer, value.framesPerSecond());
}

void writeTimebase(JsonWriter &writer, const core::time::Timebase &value)
{
    writeRational(writer, value.secondsPerTick());
}

void writeVideoResolution(JsonWriter &writer,
                          const core::video::VideoResolution &value)
{
    writer.beginObject();
    writer.key("width");
    writer.number(value.width());
    writer.key("height");
    writer.number(value.height());
    writer.endObject();
}

void writeVideoScan(JsonWriter &writer, const core::video::VideoScan &value)
{
    writer.beginObject();
    writer.key("mode");
    writer.string(detail::toText(value.mode()));
    writer.key("fieldOrder");
    writer.string(detail::toText(value.fieldOrder()));
    writer.endObject();
}

void writeVideoFormat(JsonWriter &writer, const core::video::VideoFormat &value)
{
    writer.beginObject();
    writer.key("resolution");
    writeVideoResolution(writer, value.resolution());
    writer.key("frameRate");
    writeFrameRate(writer, value.frameRate());
    writer.key("scan");
    writeVideoScan(writer, value.scan());
    writer.key("pixelAspectRatio");
    writeRational(writer, value.pixelAspectRatio().ratio());
    writer.key("colorimetry");
    writer.string(detail::toText(value.colorimetry()));
    writer.endObject();
}

void writeSequenceConfig(JsonWriter &writer,
                         const core::video::SequenceConfig &value)
{
    writer.beginObject();
    writer.key("format");
    writeVideoFormat(writer, value.format());
    writer.endObject();
}

void writeWallClock(JsonWriter &writer, project::WallClockTime value)
{
    using namespace std::chrono;

    const auto sinceEpoch = value.time_since_epoch();
    const auto totalNanoseconds = duration_cast<nanoseconds>(sinceEpoch);
    const auto wholeSeconds = floor<seconds>(totalNanoseconds);
    const auto remainder =
        duration_cast<nanoseconds>(totalNanoseconds - wholeSeconds);

    writer.beginObject();
    writer.key("seconds");
    writer.number(static_cast<std::int64_t>(wholeSeconds.count()));
    writer.key("nanoseconds");
    writer.number(static_cast<std::int64_t>(remainder.count()));
    writer.endObject();
}

void writeColorMetadata(JsonWriter &writer,
                        const media::ColorMetadata &value)
{
    writer.beginObject();

    if (value.colorimetry.has_value())
    {
        writer.key("colorimetry");
        writer.string(detail::toText(*value.colorimetry));
    }

    if (value.matrix.has_value())
    {
        writer.key("matrix");
        writer.string(detail::toText(*value.matrix));
    }

    if (value.range.has_value())
    {
        writer.key("range");
        writer.string(detail::toText(*value.range));
    }

    writer.endObject();
}

void writeMarker(JsonWriter &writer, const project::Marker &value)
{
    writer.beginObject();
    writer.key("id");
    writer.string(value.id().toString());
    writer.key("name");
    writer.string(value.name());
    writer.key("position");
    writer.number(value.position().ticks());
    writer.endObject();
}

void writeMarkers(JsonWriter &writer,
                  const std::vector<project::Marker> &markers)
{
    writer.beginArray();

    for (const project::Marker &marker : markers)
    {
        writeMarker(writer, marker);
    }

    writer.endArray();
}

void writeClip(JsonWriter &writer, const project::Clip &value)
{
    writer.beginObject();
    writer.key("id");
    writer.string(value.id().toString());
    writer.key("mediaId");
    writer.string(value.mediaId().toString());
    writer.key("type");
    writer.string(detail::toText(value.type()));
    writer.key("timelineStart");
    writer.number(value.timelineStart().ticks());
    writer.key("sourceRange");

    writer.beginObject();
    writer.key("start");
    writer.number(value.sourceRange().start().ticks());
    writer.key("end");
    writer.number(value.sourceRange().end().ticks());
    writer.endObject();

    if (value.linkGroup().has_value())
    {
        writer.key("linkGroup");
        writer.string(value.linkGroup()->toString());
    }

    writer.key("name");
    writer.string(value.name());
    writer.key("enabled");
    writer.boolean(value.isEnabled());
    writer.key("markers");
    writeMarkers(writer, value.markers());
    writer.endObject();
}

void writeTrack(JsonWriter &writer, const project::Track &value)
{
    writer.beginObject();
    writer.key("id");
    writer.string(value.id().toString());
    writer.key("name");
    writer.string(value.name());
    writer.key("type");
    writer.string(detail::toText(value.type()));
    writer.key("order");
    writer.number(value.order());
    writer.key("enabled");
    writer.boolean(value.isEnabled());
    writer.key("locked");
    writer.boolean(value.isLocked());
    writer.key("muted");
    writer.boolean(value.isMuted());
    writer.key("clips");
    writer.beginArray();

    for (const project::Clip &clip : value.clips())
    {
        writeClip(writer, clip);
    }

    writer.endArray();
    writer.endObject();
}

void writeSequence(JsonWriter &writer, const project::Sequence &value)
{
    writer.beginObject();
    writer.key("id");
    writer.string(value.id().toString());
    writer.key("name");
    writer.string(value.name());
    writer.key("config");
    writeSequenceConfig(writer, value.config());

    if (value.explicitEnd().has_value())
    {
        writer.key("explicitEnd");
        writer.number(value.explicitEnd()->ticks());
    }

    writer.key("tracks");
    writer.beginArray();

    for (const project::Track &track : value.tracks())
    {
        writeTrack(writer, track);
    }

    writer.endArray();
    writer.key("markers");
    writeMarkers(writer, value.markers());
    writer.endObject();
}

void writeMediaFormat(JsonWriter &writer, const media::MediaFormat &value)
{
    writer.beginObject();
    writer.key("identifier");
    writer.string(value.identifier());
    writer.key("displayName");
    writer.string(value.displayName());

    if (value.mimeType().has_value())
    {
        writer.key("mimeType");
        writer.string(*value.mimeType());
    }

    if (value.fileExtension().has_value())
    {
        writer.key("fileExtension");
        writer.string(*value.fileExtension());
    }

    writer.endObject();
}

void writeCodecInfo(JsonWriter &writer, const media::CodecInfo &value)
{
    writer.beginObject();
    writer.key("identifier");
    writer.string(value.identifier);
    writer.key("displayName");
    writer.string(value.displayName);
    writer.endObject();
}

void writeImageAnimationMetadata(
    JsonWriter &writer, const media::ImageAnimationMetadata &value)
{
    writer.beginObject();
    writer.key("status");
    writer.string(detail::toText(value.status));

    if (value.frameCount.has_value())
    {
        writer.key("frameCount");
        writer.number(*value.frameCount);
    }

    if (value.duration.has_value())
    {
        writer.key("duration");
        writer.number(value.duration->ticks());
    }

    if (value.loops.has_value())
    {
        writer.key("loops");
        writer.boolean(*value.loops);
    }

    writer.endObject();
}

void writeImageMetadata(JsonWriter &writer, const media::ImageMetadata &value)
{
    writer.beginObject();

    if (value.resolution.has_value())
    {
        writer.key("resolution");
        writeVideoResolution(writer, *value.resolution);
    }

    if (value.pixelAspectRatio.has_value())
    {
        writer.key("pixelAspectRatio");
        writeRational(writer, value.pixelAspectRatio->ratio());
    }

    if (value.bitDepth.has_value())
    {
        writer.key("bitDepth");
        writer.number(*value.bitDepth);
    }

    writer.key("color");
    writeColorMetadata(writer, value.color);
    writer.key("alpha");
    writer.string(detail::toText(value.alpha));
    writer.key("orientation");
    writer.string(detail::toText(value.orientation));
    writer.key("animation");
    writeImageAnimationMetadata(writer, value.animation);
    writer.endObject();
}

void writeVideoStreamMetadata(JsonWriter &writer,
                              const media::VideoStreamMetadata &value)
{
    writer.beginObject();

    if (value.resolution.has_value())
    {
        writer.key("resolution");
        writeVideoResolution(writer, *value.resolution);
    }

    if (value.nominalFrameRate.has_value())
    {
        writer.key("nominalFrameRate");
        writeFrameRate(writer, *value.nominalFrameRate);
    }

    if (value.averageFrameRate.has_value())
    {
        writer.key("averageFrameRate");
        writeFrameRate(writer, *value.averageFrameRate);
    }

    writer.key("frameRateMode");
    writer.string(detail::toText(value.frameRateMode));

    if (value.timebase.has_value())
    {
        writer.key("timebase");
        writeTimebase(writer, *value.timebase);
    }

    if (value.scan.has_value())
    {
        writer.key("scan");
        writeVideoScan(writer, *value.scan);
    }

    if (value.pixelAspectRatio.has_value())
    {
        writer.key("pixelAspectRatio");
        writeRational(writer, value.pixelAspectRatio->ratio());
    }

    writer.key("color");
    writeColorMetadata(writer, value.color);

    if (value.bitDepth.has_value())
    {
        writer.key("bitDepth");
        writer.number(*value.bitDepth);
    }

    if (value.pixelFormat.has_value())
    {
        writer.key("pixelFormat");
        writer.string(*value.pixelFormat);
    }

    if (value.bitrateBitsPerSecond.has_value())
    {
        writer.key("bitrateBitsPerSecond");
        writer.number(*value.bitrateBitsPerSecond);
    }

    if (value.duration.has_value())
    {
        writer.key("duration");
        writer.number(value.duration->ticks());
    }

    if (value.timestampRange.has_value())
    {
        writer.key("timestampRange");
        writer.beginObject();
        writer.key("start");
        writer.number(value.timestampRange->start().ticks());
        writer.key("end");
        writer.number(value.timestampRange->end().ticks());
        writer.endObject();
    }

    writer.endObject();
}

void writeAudioStreamMetadata(JsonWriter &writer,
                              const media::AudioStreamMetadata &value)
{
    writer.beginObject();

    if (value.sampleRate.has_value())
    {
        writer.key("sampleRate");
        writer.number(value.sampleRate->hertz());
    }

    if (value.channelCount.has_value())
    {
        writer.key("channelCount");
        writer.number(*value.channelCount);
    }

    writer.key("channelLayout");
    writer.string(detail::toText(value.channelLayout));

    if (value.bitDepth.has_value())
    {
        writer.key("bitDepth");
        writer.number(*value.bitDepth);
    }

    if (value.sampleFormat.has_value())
    {
        writer.key("sampleFormat");
        writer.string(*value.sampleFormat);
    }

    if (value.bitrateBitsPerSecond.has_value())
    {
        writer.key("bitrateBitsPerSecond");
        writer.number(*value.bitrateBitsPerSecond);
    }

    if (value.duration.has_value())
    {
        writer.key("duration");
        writer.number(value.duration->ticks());
    }

    if (value.timebase.has_value())
    {
        writer.key("timebase");
        writeTimebase(writer, *value.timebase);
    }

    if (value.sampleCount.has_value())
    {
        writer.key("sampleCount");
        writer.number(*value.sampleCount);
    }

    writer.endObject();
}

void writeMediaStream(JsonWriter &writer, const media::MediaStream &value)
{
    writer.beginObject();
    writer.key("index");
    writer.number(value.index);
    writer.key("type");
    writer.string(detail::toText(value.type));

    if (value.codec.has_value())
    {
        writer.key("codec");
        writeCodecInfo(writer, *value.codec);
    }

    if (value.language.has_value())
    {
        writer.key("language");
        writer.string(*value.language);
    }

    if (value.title.has_value())
    {
        writer.key("title");
        writer.string(*value.title);
    }

    if (value.duration.has_value())
    {
        writer.key("duration");
        writer.number(value.duration->ticks());
    }

    if (value.bitrateBitsPerSecond.has_value())
    {
        writer.key("bitrateBitsPerSecond");
        writer.number(*value.bitrateBitsPerSecond);
    }

    writer.key("status");
    writer.string(detail::toText(value.status));

    if (value.video.has_value())
    {
        writer.key("video");
        writeVideoStreamMetadata(writer, *value.video);
    }

    if (value.audio.has_value())
    {
        writer.key("audio");
        writeAudioStreamMetadata(writer, *value.audio);
    }

    writer.endObject();
}

void writeMediaFileIdentity(JsonWriter &writer,
                            const media::MediaFileIdentity &value)
{
    writer.beginObject();

    if (value.sizeBytes.has_value())
    {
        writer.key("sizeBytes");
        writer.number(*value.sizeBytes);
    }

    if (value.lastModified.has_value())
    {
        writer.key("lastModified");
        writeWallClock(writer, *value.lastModified);
    }

    if (value.canonicalPath.has_value())
    {
        writer.key("canonicalPath");
        writer.string(*value.canonicalPath);
    }

    if (value.fingerprint.has_value())
    {
        writer.key("fingerprint");
        writer.string(*value.fingerprint);
    }

    writer.endObject();
}

void writeMediaLocation(JsonWriter &writer, const media::MediaLocation &value)
{
    writer.beginObject();
    writer.key("originalPath");
    writePath(writer, value.originalPath());
    writer.key("currentPath");
    writePath(writer, value.currentPath());
    writer.key("availability");
    writer.string(detail::toText(value.availability()));
    writer.endObject();
}

void writeMediaSource(JsonWriter &writer, const media::MediaSource &value)
{
    writer.beginObject();
    writer.key("id");
    writer.string(value.id().toString());
    writer.key("originalFileName");
    writer.string(value.originalFileName());
    writer.key("sourceType");
    writer.string(detail::toText(value.sourceType()));
    writer.key("category");
    writer.string(detail::toText(value.category()));
    writer.key("location");
    writeMediaLocation(writer, value.location());
    writer.key("fileIdentity");
    writeMediaFileIdentity(writer, value.fileIdentity());

    if (value.format().has_value())
    {
        writer.key("format");
        writeMediaFormat(writer, *value.format());
    }

    if (value.duration().has_value())
    {
        writer.key("duration");
        writer.number(value.duration()->ticks());
    }

    writer.key("status");
    writer.string(detail::toText(value.status()));

    if (value.image().has_value())
    {
        writer.key("image");
        writeImageMetadata(writer, *value.image());
    }

    writer.key("streams");
    writer.beginArray();

    for (const media::MediaStream &stream : value.streams())
    {
        writeMediaStream(writer, stream);
    }

    writer.endArray();
    writer.endObject();
}

void writeMediaCatalog(JsonWriter &writer,
                       const media::MediaCatalog &value)
{
    writer.beginObject();
    writer.key("sources");
    writer.beginArray();

    for (const media::MediaSource &source : value.sources())
    {
        writeMediaSource(writer, source);
    }

    writer.endArray();
    writer.endObject();
}

void writeMediaBin(JsonWriter &writer, const project::MediaBin &value)
{
    writer.beginObject();
    writer.key("id");
    writer.string(value.id().toString());
    writer.key("name");
    writer.string(value.name());
    writer.key("parentId");

    if (value.parentId().has_value())
    {
        writer.string(value.parentId()->toString());
    }
    else
    {
        writer.null();
    }

    writer.endObject();
}

void writeMediaAsset(JsonWriter &writer, const project::MediaAsset &value)
{
    writer.beginObject();
    writer.key("id");
    writer.string(value.id().toString());
    writer.key("sourceId");
    writer.string(value.sourceId().toString());
    writer.key("displayName");
    writer.string(value.displayName());
    writer.key("binId");
    writer.string(value.binId().toString());
    writer.key("importedAt");
    writeWallClock(writer, value.importedAt());
    writer.endObject();
}

void writeMediaLibrary(JsonWriter &writer,
                       const project::MediaLibrary &value)
{
    writer.beginObject();
    writer.key("rootBinId");
    writer.string(value.rootBinId().toString());
    writer.key("bins");
    writer.beginArray();

    for (const project::MediaBin &bin : value.bins())
    {
        writeMediaBin(writer, bin);
    }

    writer.endArray();
    writer.key("assets");
    writer.beginArray();

    for (const project::MediaAsset &asset : value.assets())
    {
        writeMediaAsset(writer, asset);
    }

    writer.endArray();
    writer.endObject();
}

void writeProjectMetadata(JsonWriter &writer,
                          const project::ProjectMetadata &value)
{
    writer.beginObject();
    writer.key("name");
    writer.string(value.name());
    writer.key("createdAt");
    writeWallClock(writer, value.createdAt());
    writer.key("modifiedAt");
    writeWallClock(writer, value.modifiedAt());
    writer.key("applicationVersion");
    writeVersion(writer, value.applicationVersion());
    writer.key("description");
    writer.string(value.description());
    writer.key("author");
    writer.string(value.author());
    writer.endObject();
}

void writeProjectSettings(JsonWriter &writer,
                          const project::ProjectSettings &value)
{
    writer.beginObject();
    writer.key("defaultSequence");
    writeSequenceConfig(writer, value.defaultSequenceConfig());
    writer.endObject();
}

void writeDocument(JsonWriter &writer, const project::ProjectDocument &value)
{
    writer.beginObject();
    writer.key("format");
    writer.string("keymist-project");
    writer.key("formatVersion");
    writeVersion(writer, value.metadata().formatVersion());
    writer.key("project");
    writer.beginObject();
    writer.key("id");
    writer.string(value.id().toString());
    writer.key("metadata");
    writeProjectMetadata(writer, value.metadata());
    writer.key("settings");
    writeProjectSettings(writer, value.settings());
    writer.key("sequences");
    writer.beginArray();

    for (const project::Sequence &sequence : value.sequences())
    {
        writeSequence(writer, sequence);
    }

    writer.endArray();
    writer.key("mediaLibrary");
    writeMediaLibrary(writer, value.mediaLibrary());
    writer.key("mediaCatalog");
    writeMediaCatalog(writer, value.mediaCatalog());
    writer.endObject();
    writer.endObject();
}

} // namespace

core::errors::Result<std::string>
serializeProject(const ProjectDocument &project)
{
    if (!project.isValid())
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::InvalidProject,
            "Cannot serialize project",
            "the document violates its in-memory invariants"));
    }

    if (!isSupportedFormatVersion(project.metadata().formatVersion()))
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::ProjectFileUnsupportedVersion,
            "Cannot serialize project",
            "the project metadata uses an unsupported format version"));
    }

    const ValidationReport report = validateProject(project);

    if (report.hasErrors())
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::InvalidProject,
            "Cannot serialize invalid project", firstValidationIssue(report)));
    }

    detail::JsonWriter writer(kMaxJsonStringBytes);
    writeDocument(writer, project);

    if (!writer.ok())
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::InvalidProject,
            "Cannot serialize project", writer.error()));
    }

    std::string output = writer.take();
    output.push_back('\n');

    if (output.size() > kMaxProjectFileBytes)
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::ProjectFileTooLarge,
            "Cannot serialize project",
            "the serialized project exceeds the file size limit"));
    }

    return core::errors::Result<std::string>::success(std::move(output));
}

} // namespace keymist::project_io
