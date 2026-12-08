#pragma once

#include "keymist/core/types/TimeValue.h"
#include "keymist/media/AudioStreamMetadata.h"
#include "keymist/media/MediaFormat.h"
#include "keymist/media/MediaTypes.h"
#include "keymist/media/VideoStreamMetadata.h"

#include <cstdint>
#include <optional>
#include <string>

namespace keymist::media
{

// One elementary stream inside a source. A source can contain several streams
// of the same type (for example, several audio languages or multiple video
// angles), so a stream is never identified by its type alone.
//
// index is source-local and is the stream's identity inside this source. It is
// not a project-wide identifier and may change if the underlying file is
// replaced. Stream ordering and display name are separate concepts.
//
// Video and audio metadata are optional and must match the stream type:
// - Video streams may carry VideoStreamMetadata and must not carry audio data.
// - Audio streams may carry AudioStreamMetadata and must not carry video data.
// - Subtitle, data, and unknown streams are represented generically with codec,
//   language, and title only.
struct MediaStream
{
    std::uint32_t index = 0;
    StreamType type = StreamType::Unknown;
    std::optional<CodecInfo> codec;
    std::optional<std::string> language;
    std::optional<std::string> title;
    std::optional<core::types::TimeValue> duration;
    std::optional<std::uint64_t> bitrateBitsPerSecond;
    MetadataStatus status = MetadataStatus::Unknown;
    std::optional<VideoStreamMetadata> video;
    std::optional<AudioStreamMetadata> audio;

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] bool carriesVideo() const noexcept
    {
        return video.has_value();
    }

    [[nodiscard]] bool carriesAudio() const noexcept
    {
        return audio.has_value();
    }

    friend bool operator==(const MediaStream &lhs, const MediaStream &rhs) = default;
};

} // namespace keymist::media
