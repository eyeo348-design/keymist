#include "ProjectSchema.h"

#include "ProjectIoError.h"

#include <string>
#include <string_view>

namespace keymist::project_io::detail
{

namespace
{

template <typename T>
core::errors::Result<T> unknownValue(std::string_view kind,
                                     std::string_view text)
{
    std::string detail = "unknown ";
    detail += kind;
    detail += " value '";
    detail += text;
    detail += "'";

    return core::errors::Result<T>::failure(ioError(
        core::errors::ErrorCode::ProjectFileInvalid,
        "Invalid project file", std::move(detail)));
}

} // namespace

std::string_view toText(project::TrackType value) noexcept
{
    switch (value)
    {
    case project::TrackType::Video:
        return "video";
    case project::TrackType::Audio:
        return "audio";
    }

    return "unknown";
}

std::string_view toText(project::ClipType value) noexcept
{
    switch (value)
    {
    case project::ClipType::Video:
        return "video";
    case project::ClipType::Audio:
        return "audio";
    }

    return "unknown";
}

std::string_view toText(media::MediaCategory value) noexcept
{
    switch (value)
    {
    case media::MediaCategory::Video:
        return "video";
    case media::MediaCategory::Audio:
        return "audio";
    case media::MediaCategory::Image:
        return "image";
    case media::MediaCategory::Other:
        return "other";
    case media::MediaCategory::Unknown:
        return "unknown";
    }

    return "unknown";
}

std::string_view toText(media::MediaSourceType value) noexcept
{
    switch (value)
    {
    case media::MediaSourceType::LocalFile:
        return "localFile";
    case media::MediaSourceType::ImageSequence:
        return "imageSequence";
    case media::MediaSourceType::Generated:
        return "generated";
    case media::MediaSourceType::Unknown:
        return "unknown";
    }

    return "unknown";
}

std::string_view toText(media::MediaAvailability value) noexcept
{
    switch (value)
    {
    case media::MediaAvailability::Unknown:
        return "unknown";
    case media::MediaAvailability::Unverified:
        return "unverified";
    case media::MediaAvailability::Available:
        return "available";
    case media::MediaAvailability::Missing:
        return "missing";
    case media::MediaAvailability::Offline:
        return "offline";
    case media::MediaAvailability::Unreadable:
        return "unreadable";
    case media::MediaAvailability::Unsupported:
        return "unsupported";
    }

    return "unknown";
}

std::string_view toText(media::StreamType value) noexcept
{
    switch (value)
    {
    case media::StreamType::Video:
        return "video";
    case media::StreamType::Audio:
        return "audio";
    case media::StreamType::Subtitle:
        return "subtitle";
    case media::StreamType::Data:
        return "data";
    case media::StreamType::Unknown:
        return "unknown";
    }

    return "unknown";
}

std::string_view toText(media::MetadataStatus value) noexcept
{
    switch (value)
    {
    case media::MetadataStatus::Unknown:
        return "unknown";
    case media::MetadataStatus::NotAnalyzed:
        return "notAnalyzed";
    case media::MetadataStatus::Partial:
        return "partial";
    case media::MetadataStatus::Detected:
        return "detected";
    case media::MetadataStatus::Failed:
        return "failed";
    case media::MetadataStatus::Unavailable:
        return "unavailable";
    }

    return "unknown";
}

std::string_view toText(media::MatrixCoefficients value) noexcept
{
    switch (value)
    {
    case media::MatrixCoefficients::Unknown:
        return "unknown";
    case media::MatrixCoefficients::Identity:
        return "identity";
    case media::MatrixCoefficients::Bt601:
        return "bt601";
    case media::MatrixCoefficients::Bt709:
        return "bt709";
    case media::MatrixCoefficients::Bt2020NonConstant:
        return "bt2020NonConstant";
    }

    return "unknown";
}

std::string_view toText(media::ColorRange value) noexcept
{
    switch (value)
    {
    case media::ColorRange::Unknown:
        return "unknown";
    case media::ColorRange::Limited:
        return "limited";
    case media::ColorRange::Full:
        return "full";
    }

    return "unknown";
}

std::string_view toText(media::ChannelLayout value) noexcept
{
    switch (value)
    {
    case media::ChannelLayout::Unknown:
        return "unknown";
    case media::ChannelLayout::Mono:
        return "mono";
    case media::ChannelLayout::Stereo:
        return "stereo";
    case media::ChannelLayout::Layout2_1:
        return "layout2_1";
    case media::ChannelLayout::Layout5_1:
        return "layout5_1";
    case media::ChannelLayout::Layout7_1:
        return "layout7_1";
    case media::ChannelLayout::Custom:
        return "custom";
    }

    return "unknown";
}

std::string_view toText(media::ImageAlpha value) noexcept
{
    switch (value)
    {
    case media::ImageAlpha::Unknown:
        return "unknown";
    case media::ImageAlpha::None:
        return "none";
    case media::ImageAlpha::Present:
        return "present";
    }

    return "unknown";
}

std::string_view toText(media::ImageOrientation value) noexcept
{
    switch (value)
    {
    case media::ImageOrientation::Unknown:
        return "unknown";
    case media::ImageOrientation::Normal:
        return "normal";
    case media::ImageOrientation::Rotate90Clockwise:
        return "rotate90Clockwise";
    case media::ImageOrientation::Rotate180:
        return "rotate180";
    case media::ImageOrientation::Rotate270Clockwise:
        return "rotate270Clockwise";
    case media::ImageOrientation::MirroredHorizontal:
        return "mirroredHorizontal";
    case media::ImageOrientation::MirroredVertical:
        return "mirroredVertical";
    }

    return "unknown";
}

std::string_view toText(media::AnimationStatus value) noexcept
{
    switch (value)
    {
    case media::AnimationStatus::Unknown:
        return "unknown";
    case media::AnimationStatus::Static:
        return "static";
    case media::AnimationStatus::Animated:
        return "animated";
    }

    return "unknown";
}

std::string_view toText(core::video::Colorimetry value) noexcept
{
    switch (value)
    {
    case core::video::Colorimetry::Unspecified:
        return "unspecified";
    case core::video::Colorimetry::Bt709:
        return "bt709";
    case core::video::Colorimetry::Bt2020:
        return "bt2020";
    case core::video::Colorimetry::Bt2100Pq:
        return "bt2100Pq";
    case core::video::Colorimetry::Bt2100Hlg:
        return "bt2100Hlg";
    }

    return "unspecified";
}

std::string_view toText(core::video::FrameRateMode value) noexcept
{
    switch (value)
    {
    case core::video::FrameRateMode::Constant:
        return "constant";
    case core::video::FrameRateMode::Variable:
        return "variable";
    case core::video::FrameRateMode::Unknown:
        return "unknown";
    }

    return "unknown";
}

std::string_view toText(core::video::ScanMode value) noexcept
{
    switch (value)
    {
    case core::video::ScanMode::Progressive:
        return "progressive";
    case core::video::ScanMode::Interlaced:
        return "interlaced";
    case core::video::ScanMode::Psf:
        return "psf";
    }

    return "progressive";
}

std::string_view toText(core::video::FieldOrder value) noexcept
{
    switch (value)
    {
    case core::video::FieldOrder::NotApplicable:
        return "notApplicable";
    case core::video::FieldOrder::TopFieldFirst:
        return "topFieldFirst";
    case core::video::FieldOrder::BottomFieldFirst:
        return "bottomFieldFirst";
    }

    return "notApplicable";
}

core::errors::Result<project::TrackType> parseTrackType(std::string_view text)
{
    if (text == "video")
    {
        return core::errors::Result<project::TrackType>::success(
            project::TrackType::Video);
    }

    if (text == "audio")
    {
        return core::errors::Result<project::TrackType>::success(
            project::TrackType::Audio);
    }

    return unknownValue<project::TrackType>("track type", text);
}

core::errors::Result<project::ClipType> parseClipType(std::string_view text)
{
    if (text == "video")
    {
        return core::errors::Result<project::ClipType>::success(
            project::ClipType::Video);
    }

    if (text == "audio")
    {
        return core::errors::Result<project::ClipType>::success(
            project::ClipType::Audio);
    }

    return unknownValue<project::ClipType>("clip type", text);
}

core::errors::Result<media::MediaCategory>
parseMediaCategory(std::string_view text)
{
    if (text == "video")
    {
        return core::errors::Result<media::MediaCategory>::success(
            media::MediaCategory::Video);
    }

    if (text == "audio")
    {
        return core::errors::Result<media::MediaCategory>::success(
            media::MediaCategory::Audio);
    }

    if (text == "image")
    {
        return core::errors::Result<media::MediaCategory>::success(
            media::MediaCategory::Image);
    }

    if (text == "other")
    {
        return core::errors::Result<media::MediaCategory>::success(
            media::MediaCategory::Other);
    }

    if (text == "unknown")
    {
        return core::errors::Result<media::MediaCategory>::success(
            media::MediaCategory::Unknown);
    }

    return unknownValue<media::MediaCategory>("media category", text);
}

core::errors::Result<media::MediaSourceType>
parseMediaSourceType(std::string_view text)
{
    if (text == "localFile")
    {
        return core::errors::Result<media::MediaSourceType>::success(
            media::MediaSourceType::LocalFile);
    }

    if (text == "imageSequence")
    {
        return core::errors::Result<media::MediaSourceType>::success(
            media::MediaSourceType::ImageSequence);
    }

    if (text == "generated")
    {
        return core::errors::Result<media::MediaSourceType>::success(
            media::MediaSourceType::Generated);
    }

    if (text == "unknown")
    {
        return core::errors::Result<media::MediaSourceType>::success(
            media::MediaSourceType::Unknown);
    }

    return unknownValue<media::MediaSourceType>("media source type", text);
}

core::errors::Result<media::MediaAvailability>
parseMediaAvailability(std::string_view text)
{
    if (text == "unknown")
    {
        return core::errors::Result<media::MediaAvailability>::success(
            media::MediaAvailability::Unknown);
    }

    if (text == "unverified")
    {
        return core::errors::Result<media::MediaAvailability>::success(
            media::MediaAvailability::Unverified);
    }

    if (text == "available")
    {
        return core::errors::Result<media::MediaAvailability>::success(
            media::MediaAvailability::Available);
    }

    if (text == "missing")
    {
        return core::errors::Result<media::MediaAvailability>::success(
            media::MediaAvailability::Missing);
    }

    if (text == "offline")
    {
        return core::errors::Result<media::MediaAvailability>::success(
            media::MediaAvailability::Offline);
    }

    if (text == "unreadable")
    {
        return core::errors::Result<media::MediaAvailability>::success(
            media::MediaAvailability::Unreadable);
    }

    if (text == "unsupported")
    {
        return core::errors::Result<media::MediaAvailability>::success(
            media::MediaAvailability::Unsupported);
    }

    return unknownValue<media::MediaAvailability>("media availability", text);
}

core::errors::Result<media::StreamType> parseStreamType(std::string_view text)
{
    if (text == "video")
    {
        return core::errors::Result<media::StreamType>::success(
            media::StreamType::Video);
    }

    if (text == "audio")
    {
        return core::errors::Result<media::StreamType>::success(
            media::StreamType::Audio);
    }

    if (text == "subtitle")
    {
        return core::errors::Result<media::StreamType>::success(
            media::StreamType::Subtitle);
    }

    if (text == "data")
    {
        return core::errors::Result<media::StreamType>::success(
            media::StreamType::Data);
    }

    if (text == "unknown")
    {
        return core::errors::Result<media::StreamType>::success(
            media::StreamType::Unknown);
    }

    return unknownValue<media::StreamType>("stream type", text);
}

core::errors::Result<media::MetadataStatus>
parseMetadataStatus(std::string_view text)
{
    if (text == "unknown")
    {
        return core::errors::Result<media::MetadataStatus>::success(
            media::MetadataStatus::Unknown);
    }

    if (text == "notAnalyzed")
    {
        return core::errors::Result<media::MetadataStatus>::success(
            media::MetadataStatus::NotAnalyzed);
    }

    if (text == "partial")
    {
        return core::errors::Result<media::MetadataStatus>::success(
            media::MetadataStatus::Partial);
    }

    if (text == "detected")
    {
        return core::errors::Result<media::MetadataStatus>::success(
            media::MetadataStatus::Detected);
    }

    if (text == "failed")
    {
        return core::errors::Result<media::MetadataStatus>::success(
            media::MetadataStatus::Failed);
    }

    if (text == "unavailable")
    {
        return core::errors::Result<media::MetadataStatus>::success(
            media::MetadataStatus::Unavailable);
    }

    return unknownValue<media::MetadataStatus>("metadata status", text);
}

core::errors::Result<media::MatrixCoefficients>
parseMatrixCoefficients(std::string_view text)
{
    if (text == "unknown")
    {
        return core::errors::Result<media::MatrixCoefficients>::success(
            media::MatrixCoefficients::Unknown);
    }

    if (text == "identity")
    {
        return core::errors::Result<media::MatrixCoefficients>::success(
            media::MatrixCoefficients::Identity);
    }

    if (text == "bt601")
    {
        return core::errors::Result<media::MatrixCoefficients>::success(
            media::MatrixCoefficients::Bt601);
    }

    if (text == "bt709")
    {
        return core::errors::Result<media::MatrixCoefficients>::success(
            media::MatrixCoefficients::Bt709);
    }

    if (text == "bt2020NonConstant")
    {
        return core::errors::Result<media::MatrixCoefficients>::success(
            media::MatrixCoefficients::Bt2020NonConstant);
    }

    return unknownValue<media::MatrixCoefficients>("matrix coefficients", text);
}

core::errors::Result<media::ColorRange> parseColorRange(std::string_view text)
{
    if (text == "unknown")
    {
        return core::errors::Result<media::ColorRange>::success(
            media::ColorRange::Unknown);
    }

    if (text == "limited")
    {
        return core::errors::Result<media::ColorRange>::success(
            media::ColorRange::Limited);
    }

    if (text == "full")
    {
        return core::errors::Result<media::ColorRange>::success(
            media::ColorRange::Full);
    }

    return unknownValue<media::ColorRange>("color range", text);
}

core::errors::Result<media::ChannelLayout>
parseChannelLayout(std::string_view text)
{
    if (text == "unknown")
    {
        return core::errors::Result<media::ChannelLayout>::success(
            media::ChannelLayout::Unknown);
    }

    if (text == "mono")
    {
        return core::errors::Result<media::ChannelLayout>::success(
            media::ChannelLayout::Mono);
    }

    if (text == "stereo")
    {
        return core::errors::Result<media::ChannelLayout>::success(
            media::ChannelLayout::Stereo);
    }

    if (text == "layout2_1")
    {
        return core::errors::Result<media::ChannelLayout>::success(
            media::ChannelLayout::Layout2_1);
    }

    if (text == "layout5_1")
    {
        return core::errors::Result<media::ChannelLayout>::success(
            media::ChannelLayout::Layout5_1);
    }

    if (text == "layout7_1")
    {
        return core::errors::Result<media::ChannelLayout>::success(
            media::ChannelLayout::Layout7_1);
    }

    if (text == "custom")
    {
        return core::errors::Result<media::ChannelLayout>::success(
            media::ChannelLayout::Custom);
    }

    return unknownValue<media::ChannelLayout>("channel layout", text);
}

core::errors::Result<media::ImageAlpha> parseImageAlpha(std::string_view text)
{
    if (text == "unknown")
    {
        return core::errors::Result<media::ImageAlpha>::success(
            media::ImageAlpha::Unknown);
    }

    if (text == "none")
    {
        return core::errors::Result<media::ImageAlpha>::success(
            media::ImageAlpha::None);
    }

    if (text == "present")
    {
        return core::errors::Result<media::ImageAlpha>::success(
            media::ImageAlpha::Present);
    }

    return unknownValue<media::ImageAlpha>("image alpha", text);
}

core::errors::Result<media::ImageOrientation>
parseImageOrientation(std::string_view text)
{
    if (text == "unknown")
    {
        return core::errors::Result<media::ImageOrientation>::success(
            media::ImageOrientation::Unknown);
    }

    if (text == "normal")
    {
        return core::errors::Result<media::ImageOrientation>::success(
            media::ImageOrientation::Normal);
    }

    if (text == "rotate90Clockwise")
    {
        return core::errors::Result<media::ImageOrientation>::success(
            media::ImageOrientation::Rotate90Clockwise);
    }

    if (text == "rotate180")
    {
        return core::errors::Result<media::ImageOrientation>::success(
            media::ImageOrientation::Rotate180);
    }

    if (text == "rotate270Clockwise")
    {
        return core::errors::Result<media::ImageOrientation>::success(
            media::ImageOrientation::Rotate270Clockwise);
    }

    if (text == "mirroredHorizontal")
    {
        return core::errors::Result<media::ImageOrientation>::success(
            media::ImageOrientation::MirroredHorizontal);
    }

    if (text == "mirroredVertical")
    {
        return core::errors::Result<media::ImageOrientation>::success(
            media::ImageOrientation::MirroredVertical);
    }

    return unknownValue<media::ImageOrientation>("image orientation", text);
}

core::errors::Result<media::AnimationStatus>
parseAnimationStatus(std::string_view text)
{
    if (text == "unknown")
    {
        return core::errors::Result<media::AnimationStatus>::success(
            media::AnimationStatus::Unknown);
    }

    if (text == "static")
    {
        return core::errors::Result<media::AnimationStatus>::success(
            media::AnimationStatus::Static);
    }

    if (text == "animated")
    {
        return core::errors::Result<media::AnimationStatus>::success(
            media::AnimationStatus::Animated);
    }

    return unknownValue<media::AnimationStatus>("animation status", text);
}

core::errors::Result<core::video::Colorimetry>
parseColorimetry(std::string_view text)
{
    if (text == "unspecified")
    {
        return core::errors::Result<core::video::Colorimetry>::success(
            core::video::Colorimetry::Unspecified);
    }

    if (text == "bt709")
    {
        return core::errors::Result<core::video::Colorimetry>::success(
            core::video::Colorimetry::Bt709);
    }

    if (text == "bt2020")
    {
        return core::errors::Result<core::video::Colorimetry>::success(
            core::video::Colorimetry::Bt2020);
    }

    if (text == "bt2100Pq")
    {
        return core::errors::Result<core::video::Colorimetry>::success(
            core::video::Colorimetry::Bt2100Pq);
    }

    if (text == "bt2100Hlg")
    {
        return core::errors::Result<core::video::Colorimetry>::success(
            core::video::Colorimetry::Bt2100Hlg);
    }

    return unknownValue<core::video::Colorimetry>("colorimetry", text);
}

core::errors::Result<core::video::FrameRateMode>
parseFrameRateMode(std::string_view text)
{
    if (text == "constant")
    {
        return core::errors::Result<core::video::FrameRateMode>::success(
            core::video::FrameRateMode::Constant);
    }

    if (text == "variable")
    {
        return core::errors::Result<core::video::FrameRateMode>::success(
            core::video::FrameRateMode::Variable);
    }

    if (text == "unknown")
    {
        return core::errors::Result<core::video::FrameRateMode>::success(
            core::video::FrameRateMode::Unknown);
    }

    return unknownValue<core::video::FrameRateMode>("frame rate mode", text);
}

core::errors::Result<core::video::ScanMode>
parseScanMode(std::string_view text)
{
    if (text == "progressive")
    {
        return core::errors::Result<core::video::ScanMode>::success(
            core::video::ScanMode::Progressive);
    }

    if (text == "interlaced")
    {
        return core::errors::Result<core::video::ScanMode>::success(
            core::video::ScanMode::Interlaced);
    }

    if (text == "psf")
    {
        return core::errors::Result<core::video::ScanMode>::success(
            core::video::ScanMode::Psf);
    }

    return unknownValue<core::video::ScanMode>("scan mode", text);
}

core::errors::Result<core::video::FieldOrder>
parseFieldOrder(std::string_view text)
{
    if (text == "notApplicable")
    {
        return core::errors::Result<core::video::FieldOrder>::success(
            core::video::FieldOrder::NotApplicable);
    }

    if (text == "topFieldFirst")
    {
        return core::errors::Result<core::video::FieldOrder>::success(
            core::video::FieldOrder::TopFieldFirst);
    }

    if (text == "bottomFieldFirst")
    {
        return core::errors::Result<core::video::FieldOrder>::success(
            core::video::FieldOrder::BottomFieldFirst);
    }

    return unknownValue<core::video::FieldOrder>("field order", text);
}

} // namespace keymist::project_io::detail
