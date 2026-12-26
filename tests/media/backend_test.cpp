#include "keymist/core/errors/Result.h"
#include "keymist/media/backend/FfmpegMediaBackend.h"
#include "keymist/media/backend/FfprobeMediaBackend.h"
#include "keymist/media/backend/MediaBackend.h"
#include "keymist/media/backend/MediaBackendRegistry.h"
#include "keymist/media/probe/ProbeBackend.h"
#include "keymist/media/probe/ProbeCancellation.h"
#include "keymist/media/probe/ProbeError.h"
#include "keymist/media/probe/ProbeOptions.h"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace keymist::media::backend
{
namespace
{

using keymist::core::errors::Result;
using keymist::media::probe::ProbeBackend;
using keymist::media::probe::ProbeBackendRequest;
using keymist::media::probe::ProbeCancellationToken;
using keymist::media::probe::ProbeFailure;
using keymist::media::probe::ProbeFailureKind;

// A minimal test double so the registry can be exercised without depending on
// ffprobe being installed or FFmpeg being linked. It implements both
// MediaBackend and ProbeBackend since probeBackend() exposes a ProbeBackend.
class TestMediaBackend final : public MediaBackend, public ProbeBackend
{
public:
    explicit TestMediaBackend(std::string identifier,
                              std::string displayName = "Test Backend")
        : identifier_(std::move(identifier)),
          displayName_(std::move(displayName))
    {
    }

    [[nodiscard]] std::string_view identifier() const noexcept override
    {
        return identifier_;
    }

    [[nodiscard]] std::string_view displayName() const noexcept override
    {
        return displayName_;
    }

    [[nodiscard]] std::string version() override { return "test-1"; }

    [[nodiscard]] BackendAvailability availability() const noexcept override
    {
        return BackendAvailability::Available;
    }

    [[nodiscard]] MediaBackendCapabilities
    capabilities() const noexcept override
    {
        MediaBackendCapabilities caps;
        caps |= MediaBackendCapability::Probing;
        return caps;
    }

    [[nodiscard]] Result<ProbeBackendResponse, ProbeFailure> probe(
        const ProbeBackendRequest & /*request*/,
        const ProbeCancellationToken & /*cancellation*/) override
    {
        ProbeBackendResponse response;
        return Result<ProbeBackendResponse,
                      ProbeFailure>::success(std::move(response));
    }

    [[nodiscard]] ProbeBackend &probeBackend() noexcept override
    {
        return *this;
    }

private:
    std::string identifier_;
    std::string displayName_;
};

ProbeBackendRequest makeRequest(std::filesystem::path path)
{
    ProbeBackendRequest request;
    request.path = std::move(path);
    return request;
}

TEST(MediaBackendCapabilities, HasAndNone)
{
    MediaBackendCapabilities caps;
    EXPECT_TRUE(caps.none());
    EXPECT_FALSE(caps.has(MediaBackendCapability::Probing));

    caps |= MediaBackendCapability::Probing;
    caps |= MediaBackendCapability::AudioStreamInspection;
    EXPECT_FALSE(caps.none());
    EXPECT_TRUE(caps.has(MediaBackendCapability::Probing));
    EXPECT_TRUE(caps.has(MediaBackendCapability::AudioStreamInspection));
    EXPECT_FALSE(caps.has(MediaBackendCapability::VideoDecoding));
    EXPECT_FALSE(caps.has(MediaBackendCapability::HardwareDecoding));
}

TEST(MediaBackendCapabilities, FutureCapabilitiesAreUnset)
{
    MediaBackendCapabilities allKnown;
    allKnown |= MediaBackendCapability::Probing;
    allKnown |= MediaBackendCapability::ContainerInspection;
    allKnown |= MediaBackendCapability::VideoStreamInspection;
    allKnown |= MediaBackendCapability::AudioStreamInspection;
    allKnown |= MediaBackendCapability::SubtitleInspection;
    allKnown |= MediaBackendCapability::ImageInspection;

    // Future operations must not be advertised as implemented.
    EXPECT_FALSE(allKnown.has(MediaBackendCapability::VideoDecoding));
    EXPECT_FALSE(allKnown.has(MediaBackendCapability::AudioDecoding));
    EXPECT_FALSE(allKnown.has(MediaBackendCapability::ThumbnailExtraction));
    EXPECT_FALSE(allKnown.has(MediaBackendCapability::WaveformAnalysis));
    EXPECT_FALSE(allKnown.has(MediaBackendCapability::Filtering));
    EXPECT_FALSE(allKnown.has(MediaBackendCapability::Encoding));
    EXPECT_FALSE(allKnown.has(MediaBackendCapability::HardwareDecoding));
}

TEST(FfprobeMediaBackend, ReportsIdentityAndCapabilities)
{
    FfprobeMediaBackend backend;

    EXPECT_EQ(backend.identifier(), "ffprobe");
    EXPECT_EQ(backend.displayName(), "FFprobe");
    EXPECT_EQ(backend.availability(), BackendAvailability::Available);

    const auto caps = backend.capabilities();
    EXPECT_TRUE(caps.has(MediaBackendCapability::Probing));
    EXPECT_TRUE(caps.has(MediaBackendCapability::ContainerInspection));
    EXPECT_TRUE(caps.has(MediaBackendCapability::VideoStreamInspection));
    EXPECT_TRUE(caps.has(MediaBackendCapability::AudioStreamInspection));
    EXPECT_TRUE(caps.has(MediaBackendCapability::SubtitleInspection));
    EXPECT_TRUE(caps.has(MediaBackendCapability::ImageInspection));
    EXPECT_FALSE(caps.has(MediaBackendCapability::VideoDecoding));

    // The wrapped probe backend is exposed for ProbeService.
    EXPECT_NE(&backend.probeBackend(), nullptr);
}

TEST(FfmpegMediaBackend, ReportsIdentityVersionAndCapabilities)
{
    FfmpegMediaBackend backend;

    EXPECT_EQ(backend.identifier(), "ffmpeg");
    EXPECT_EQ(backend.displayName(), "FFmpeg");
    EXPECT_EQ(backend.availability(), BackendAvailability::Available);

    const std::string version = backend.version();
    EXPECT_FALSE(version.empty());

    const auto caps = backend.capabilities();
    EXPECT_TRUE(caps.has(MediaBackendCapability::Probing));
    EXPECT_TRUE(caps.has(MediaBackendCapability::VideoStreamInspection));
    EXPECT_TRUE(caps.has(MediaBackendCapability::AudioStreamInspection));
    EXPECT_FALSE(caps.has(MediaBackendCapability::VideoDecoding));

    EXPECT_NE(&backend.probeBackend(), nullptr);
}

#ifdef KEYMIST_HAS_FFMPEG
TEST(FfmpegMediaBackend, ProbeReportsFileNotFoundWithoutFFmpegDependency)
{
    FfmpegMediaBackend backend;
    ProbeCancellationToken token;

    const auto result =
        backend.probe(makeRequest("does-not-exist.mp4"), token);

    ASSERT_FALSE(result);
    // Path validation happens before FFmpeg is touched, so a missing file is
    // reported as FileNotFound even though no decoding occurs.
    EXPECT_EQ(result.error().kind, ProbeFailureKind::FileNotFound);
}
#else
TEST(FfmpegMediaBackend, ProbeFailsGracefullyWhenFFmpegDisabled)
{
    FfmpegMediaBackend backend;
    ProbeCancellationToken token;

    const auto result =
        backend.probe(makeRequest("does-not-exist.mp4"), token);

    // FFmpeg is disabled, so probing cannot succeed. The exact kind depends on
    // path validation, but the operation must fail cleanly.
    ASSERT_FALSE(result);
    EXPECT_TRUE(result.error().kind != ProbeFailureKind::None);
}
#endif

TEST(MediaBackendRegistry, RegistersAndDiscoversBackends)
{
    MediaBackendRegistry registry;

    EXPECT_FALSE(registry.hasBackend("ffprobe"));
    EXPECT_EQ(registry.backendIdentifiers().size(), 0u);
    EXPECT_EQ(registry.defaultBackend(), nullptr);

    auto first = registry.registerBackend(
        std::make_unique<TestMediaBackend>("ffprobe"));
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(*first, "ffprobe");

    auto second = registry.registerBackend(
        std::make_unique<TestMediaBackend>("ffmpeg"));
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(*second, "ffmpeg");

    const std::vector<std::string> identifiers =
        registry.backendIdentifiers();
    ASSERT_EQ(identifiers.size(), 2u);
    EXPECT_EQ(identifiers[0], "ffprobe");
    EXPECT_EQ(identifiers[1], "ffmpeg");

    EXPECT_TRUE(registry.hasBackend("ffprobe"));
    EXPECT_TRUE(registry.hasBackend("ffmpeg"));
    EXPECT_FALSE(registry.hasBackend("missing"));

    EXPECT_NE(registry.findBackend("ffprobe"), nullptr);
    EXPECT_EQ(registry.findBackend("ffprobe")->identifier(), "ffprobe");
    EXPECT_EQ(registry.findBackend("ffmpeg")->identifier(), "ffmpeg");
    EXPECT_EQ(registry.findBackend("missing"), nullptr);

    // The first registered backend becomes the default.
    EXPECT_NE(registry.defaultBackend(), nullptr);
    EXPECT_EQ(registry.defaultBackend()->identifier(), "ffprobe");
}

TEST(MediaBackendRegistry, DuplicateRegistrationIsRejected)
{
    MediaBackendRegistry registry;

    ASSERT_TRUE(
        registry.registerBackend(std::make_unique<TestMediaBackend>("a"))
            .has_value());
    EXPECT_FALSE(
        registry.registerBackend(std::make_unique<TestMediaBackend>("a"))
            .has_value());

    // The registry still contains only the first backend.
    ASSERT_EQ(registry.backendIdentifiers().size(), 1u);
    EXPECT_EQ(registry.backendIdentifiers()[0], "a");
}

TEST(MediaBackendRegistry, DefaultSelectionIsExplicit)
{
    MediaBackendRegistry registry;

    ASSERT_TRUE(
        registry.registerBackend(std::make_unique<TestMediaBackend>("a"))
            .has_value());
    ASSERT_TRUE(
        registry.registerBackend(std::make_unique<TestMediaBackend>("b"))
            .has_value());

    // First registered is the default.
    EXPECT_EQ(registry.defaultBackend()->identifier(), "a");

    // Selecting b makes b the default.
    EXPECT_TRUE(registry.setDefaultBackend("b"));
    EXPECT_EQ(registry.defaultBackend()->identifier(), "b");

    // Selecting an unknown identifier fails and leaves the default unchanged.
    EXPECT_FALSE(registry.setDefaultBackend("missing"));
    EXPECT_EQ(registry.defaultBackend()->identifier(), "b");

    // Clearing removes the default.
    registry.clearDefaultBackend();
    EXPECT_EQ(registry.defaultBackend(), nullptr);
}

TEST(MediaBackendRegistry, FindBackendReturnsNullWhenEmpty)
{
    MediaBackendRegistry registry;
    EXPECT_EQ(registry.findBackend("anything"), nullptr);
    EXPECT_EQ(registry.defaultBackend(), nullptr);
}

} // namespace
} // namespace keymist::media::backend
