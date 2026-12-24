#pragma once

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Version.h"
#include "keymist/application/ProjectSession.h"
#include "keymist/media/MediaSource.h"
#include "keymist/media/probe/ProbeBackend.h"
#include "keymist/media/probe/ProbeError.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/ProjectMetadata.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::application::test_support
{

inline project::WallClockTime wallClock(std::int64_t seconds,
                                        std::int64_t nanoseconds = 0)
{
    const auto elapsed = std::chrono::seconds(seconds) +
                         std::chrono::nanoseconds(nanoseconds);
    return project::WallClockTime(
        std::chrono::duration_cast<std::chrono::system_clock::duration>(
            elapsed));
}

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
      "field_order": "progressive",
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

// A valid probe payload whose stream omits enough fields to normalize as
// Partial metadata. It is a successful probe, not a failure.
inline constexpr std::string_view kPartialVideoJson = R"json(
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

inline constexpr std::string_view kMalformedJson = R"json({"streams":[)json";

inline constexpr std::string_view kMissingStreamsJson = R"json({"format":{}})json";

inline constexpr std::string_view kNoStreamsJson =
    R"json({"streams":[],"format":{"format_name":"mp4"}})json";

inline void writeFile(const std::filesystem::path &path,
                      std::string_view bytes = "sample-bytes")
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(stream.good()) << path.string();
    stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    stream.close();
    ASSERT_TRUE(stream.good()) << path.string();
}

class FakeProbeBackend final : public media::probe::ProbeBackend
{
public:
    using Handler = std::function<core::errors::Result<
        media::probe::ProbeBackendResponse, media::probe::ProbeFailure>(
        const media::probe::ProbeBackendRequest &,
        const media::probe::ProbeCancellationToken &)>;

    explicit FakeProbeBackend(std::string payload = std::string(kValidVideoJson))
        : payload_(std::move(payload))
    {
    }

    [[nodiscard]] std::string_view identifier() const noexcept override
    {
        return "fake";
    }

    [[nodiscard]] std::string version() override
    {
        return "fake-1";
    }

    [[nodiscard]] core::errors::Result<media::probe::ProbeBackendResponse,
                                       media::probe::ProbeFailure>
    probe(const media::probe::ProbeBackendRequest &request,
          const media::probe::ProbeCancellationToken &cancellation) override
    {
        ++calls;

        if (handler)
        {
            return handler(request, cancellation);
        }

        media::probe::ProbeBackendResponse response;
        response.payload = payload_;
        return core::errors::Result<media::probe::ProbeBackendResponse,
                                    media::probe::ProbeFailure>::success(
            std::move(response));
    }

    Handler handler;
    std::atomic<int> calls{0};

private:
    std::string payload_;
};

inline core::types::Version defaultVersion()
{
    return core::types::Version{0, 1, 0};
}

inline void expectNoProjectChange(const project::ProjectDocument &before,
                                  const ProjectSession &session)
{
    ASSERT_NE(session.project(), nullptr);
    EXPECT_EQ(*session.project(), before);
}

} // namespace keymist::application::test_support
