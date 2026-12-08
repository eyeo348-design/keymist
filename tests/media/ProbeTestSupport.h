#pragma once

#include "TestExecutable.h"

#include "keymist/core/errors/Result.h"
#include "keymist/media/probe/ProbeBackend.h"
#include "keymist/media/probe/ProbeNormalizer.h"
#include "keymist/media/probe/ProbedMedia.h"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::media::probe::test_support
{

inline constexpr std::string_view kValidVideoJson = R"json(
{
  "streams": [
    {
      "index": 0,
      "codec_name": "h264",
      "codec_long_name": "H.264 / AVC / MPEG-4 AVC / MPEG-4 part 10",
      "codec_type": "video",
      "width": 1920,
      "height": 1080,
      "r_frame_rate": "30000/1001",
      "avg_frame_rate": "30000/1001",
      "time_base": "1/1000",
      "duration": "10.010000",
      "bit_rate": "5000000",
      "pix_fmt": "yuv420p",
      "color_range": "tv",
      "color_space": "bt709",
      "color_primaries": "bt709",
      "color_transfer": "bt709",
      "field_order": "progressive",
      "sample_aspect_ratio": "1:1",
      "nb_frames": "300",
      "tags": { "language": "eng", "title": "Main" }
    }
  ],
  "format": {
    "format_name": "mov,mp4,m4a,3gp,3g2,mj2",
    "format_long_name": "QuickTime / MOV",
    "duration": "10.010000",
    "size": "123456",
    "bit_rate": "5000000"
  }
}
)json";

inline constexpr std::string_view kVfrVideoJson = R"json(
{
  "streams": [
    {
      "index": 0,
      "codec_name": "hevc",
      "codec_type": "video",
      "width": 3840,
      "height": 2160,
      "r_frame_rate": "30000/1001",
      "avg_frame_rate": "2997/100",
      "time_base": "1/90000",
      "duration": "4.004000",
      "pix_fmt": "yuv420p10le",
      "field_order": "progressive"
    }
  ],
  "format": {
    "format_name": "matroska,webm",
    "format_long_name": "Matroska / WebM",
    "duration": "4.004000",
    "size": "9000"
  }
}
)json";

inline constexpr std::string_view kMultiAudioJson = R"json(
{
  "streams": [
    {
      "index": 1,
      "codec_name": "aac",
      "codec_type": "audio",
      "sample_rate": "48000",
      "channels": 2,
      "channel_layout": "stereo",
      "sample_fmt": "fltp",
      "bit_rate": "192000",
      "time_base": "1/48000",
      "duration": "5.000000",
      "tags": { "language": "eng", "title": "Stereo mix" }
    },
    {
      "index": 2,
      "codec_name": "ac3",
      "codec_type": "audio",
      "sample_rate": "48000",
      "channels": 6,
      "channel_layout": "5.1(side)",
      "bit_rate": "384000",
      "time_base": "1/48000",
      "duration": "5.000000",
      "tags": { "language": "deu" }
    },
    {
      "index": 3,
      "codec_name": "pcm_s16le",
      "codec_type": "audio",
      "sample_rate": "44100",
      "channels": 1,
      "channel_layout": "mono",
      "bits_per_sample": 16,
      "sample_fmt": "s16",
      "time_base": "1/44100",
      "duration": "5.000000"
    }
  ],
  "format": {
    "format_name": "matroska,webm",
    "format_long_name": "Matroska / WebM",
    "duration": "5.000000",
    "size": "60000"
  }
}
)json";

inline constexpr std::string_view kMixedStreamsJson = R"json(
{
  "streams": [
    {
      "index": 0,
      "codec_name": "h264",
      "codec_type": "video",
      "width": 1280,
      "height": 720,
      "r_frame_rate": "25/1",
      "avg_frame_rate": "25/1",
      "time_base": "1/12800",
      "duration": "2.000000",
      "pix_fmt": "yuv420p",
      "field_order": "progressive"
    },
    {
      "index": 1,
      "codec_name": "aac",
      "codec_type": "audio",
      "sample_rate": "48000",
      "channels": 2,
      "channel_layout": "stereo",
      "time_base": "1/48000",
      "duration": "2.000000"
    },
    {
      "index": 2,
      "codec_name": "subrip",
      "codec_type": "subtitle",
      "duration": "2.000000",
      "tags": { "language": "eng" }
    },
    {
      "index": 3,
      "codec_name": "bin_data",
      "codec_type": "data",
      "duration": "2.000000"
    },
    {
      "index": 4,
      "codec_name": "attachment",
      "codec_type": "attachment",
      "tags": { "filename": "font.ttf" }
    }
  ],
  "format": {
    "format_name": "matroska,webm",
    "format_long_name": "Matroska / WebM",
    "duration": "2.000000",
    "size": "8000"
  }
}
)json";

inline constexpr std::string_view kImageJson = R"json(
{
  "streams": [
    {
      "index": 0,
      "codec_name": "png",
      "codec_type": "video",
      "width": 800,
      "height": 600,
      "r_frame_rate": "25/1",
      "avg_frame_rate": "25/1",
      "time_base": "1/25",
      "duration": "0.000000",
      "pix_fmt": "rgba",
      "nb_frames": "1",
      "tags": { "rotate": "90" }
    }
  ],
  "format": {
    "format_name": "png_pipe",
    "format_long_name": "Piped PNG (portable network graphics) image",
    "duration": "0.000000",
    "size": "4321"
  }
}
)json";

inline constexpr std::string_view kAnimatedImageJson = R"json(
{
  "streams": [
    {
      "index": 0,
      "codec_name": "gif",
      "codec_type": "video",
      "width": 320,
      "height": 240,
      "r_frame_rate": "10/1",
      "avg_frame_rate": "10/1",
      "time_base": "1/100",
      "duration": "2.000000",
      "pix_fmt": "bgra",
      "nb_frames": "20"
    }
  ],
  "format": {
    "format_name": "gif",
    "format_long_name": "GIF (Graphics Interchange Format)",
    "duration": "2.000000",
    "size": "20000"
  }
}
)json";

inline constexpr std::string_view kMissingFieldsJson = R"json(
{
  "streams": [
    {
      "index": 0,
      "codec_type": "video",
      "width": 640,
      "bit_rate": "0"
    }
  ]
}
)json";

inline constexpr std::string_view kDuplicateIndexJson = R"json(
{
  "streams": [
    {
      "index": 0,
      "codec_name": "h264",
      "codec_type": "video",
      "width": 640,
      "height": 360,
      "r_frame_rate": "30/1",
      "avg_frame_rate": "30/1",
      "time_base": "1/30"
    },
    {
      "index": 0,
      "codec_name": "aac",
      "codec_type": "audio",
      "sample_rate": "48000",
      "channels": 2,
      "channel_layout": "stereo"
    }
  ],
  "format": { "format_name": "mp4", "format_long_name": "MP4" }
}
)json";

inline constexpr std::string_view kConflictingJson = R"json(
{
  "streams": [
    {
      "index": 0,
      "codec_name": "h264",
      "codec_type": "video",
      "width": 1920,
      "height": 1080,
      "r_frame_rate": "30000/1001",
      "avg_frame_rate": "25/1",
      "time_base": "1/1000",
      "duration": "1.0000001",
      "pix_fmt": "yuv420p",
      "field_order": "tt"
    },
    {
      "index": 1,
      "codec_name": "aac",
      "codec_type": "audio",
      "sample_rate": "48000",
      "channels": 6,
      "channel_layout": "stereo",
      "time_base": "1/48000"
    }
  ],
  "format": {
    "format_name": "mp4",
    "format_long_name": "MP4",
    "duration": "1.0000001"
  }
}
)json";

inline ProbeNormalizationContext
makeContext(std::filesystem::path path = "C:/media/sample.mp4",
            std::uint64_t size = 1234)
{
    ProbeNormalizationContext context;
    context.path = std::move(path);
    context.fileIdentity.sizeBytes = size;
    context.fileIdentity.lastModified =
        std::chrono::system_clock::time_point(std::chrono::seconds(1700000000));
    context.fileIdentity.canonicalPath = "C:/media/sample.mp4";
    context.depth = ProbeDepth::Basic;
    context.backendIdentifier = "ffprobe";
    context.backendVersion = "6.0-test";
    context.maxStreams = 256;
    context.maxJsonDepth = 32;
    context.probedAt =
        std::chrono::system_clock::time_point(std::chrono::seconds(1700000001));
    return context;
}

inline ProbedMedia parseMedia(std::string_view json,
                              ProbeNormalizationContext context = makeContext())
{
    const auto result = normalizeFfprobeJson(json, context);

    if (!result)
    {
        ADD_FAILURE() << "normalization failed: "
                      << (result.error().error.has_value()
                              ? result.error().error->format()
                              : std::string("no error"));
        return ProbedMedia{};
    }

    return result.value();
}

inline std::filesystem::path fakeProbePath()
{
    const std::filesystem::path executable = tests::testExecutablePath();

    if (!executable.empty())
    {
#ifdef _WIN32
        return executable.parent_path() / "keymist_fake_ffprobe.exe";
#else
        return executable.parent_path() / "keymist_fake_ffprobe";
#endif
    }

    return std::filesystem::current_path() / "keymist_fake_ffprobe";
}

inline void writeFile(const std::filesystem::path &path, std::string_view bytes)
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

class FakeProbeBackend final : public ProbeBackend
{
public:
    using Handler = std::function<core::errors::Result<ProbeBackendResponse,
                                                       ProbeFailure>(
        const ProbeBackendRequest &, const ProbeCancellationToken &)>;

    FakeProbeBackend() = default;

    explicit FakeProbeBackend(std::string payload) : payload_(std::move(payload))
    {
    }

    [[nodiscard]] std::string_view identifier() const noexcept override
    {
        return "fake";
    }

    [[nodiscard]] std::string version() override
    {
        return version_;
    }

    [[nodiscard]] core::errors::Result<ProbeBackendResponse, ProbeFailure>
    probe(const ProbeBackendRequest &request,
          const ProbeCancellationToken &cancellation) override
    {
        ++calls;

        if (handler)
        {
            return handler(request, cancellation);
        }

        ProbeBackendResponse response;
        response.payload = payload_;
        return core::errors::Result<ProbeBackendResponse,
                                    ProbeFailure>::success(std::move(response));
    }

    Handler handler;
    std::string payload_;
    std::string version_ = "fake-1";
    std::atomic<int> calls{0};
};

} // namespace keymist::media::probe::test_support
