#include "ProbeTestSupport.h"

#include "TemporaryDirectory.h"

#include "keymist/media/probe/FfprobeBackend.h"
#include "keymist/media/probe/ProbeService.h"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <string>
#include <string_view>

namespace keymist::media::probe
{
namespace
{

using keymist::test::TemporaryDirectory;

std::string utf8Path(const std::filesystem::path &path)
{
    const std::u8string value = path.u8string();
    return std::string(reinterpret_cast<const char *>(value.data()),
                       value.size());
}

// The fake backend embeds the path it received in JSON, so the payload contains
// the JSON-escaped form (notably doubled backslashes on Windows).
std::string jsonEscaped(const std::string &text)
{
    std::string result;
    result.reserve(text.size());

    for (const char value : text)
    {
        if (value == '\\' || value == '"')
        {
            result.push_back('\\');
        }

        result.push_back(value);
    }

    return result;
}

std::filesystem::path writeSample(const TemporaryDirectory &directory,
                                  std::string_view name,
                                  std::string_view behaviour)
{
    const std::filesystem::path path =
        directory.path() / std::filesystem::path(std::string(name));
    test_support::writeFile(path, behaviour);
    return path;
}

FfprobeBackendConfig fakeConfig()
{
    FfprobeBackendConfig config;
    config.executable = test_support::fakeProbePath();
    return config;
}

bool fixtureAvailable()
{
    return std::filesystem::is_regular_file(test_support::fakeProbePath());
}

TEST(ProbeProcess, ReportsFakeBackendVersion)
{
    if (!fixtureAvailable())
    {
        GTEST_SKIP() << "fake ffprobe fixture is not available";
    }

    FfprobeBackend backend(fakeConfig());
    EXPECT_NE(backend.version().find("6.0-fake"), std::string::npos);
}

TEST(ProbeProcess, ProbesAValidFileAndPassesThePathAsOneArgument)
{
    if (!fixtureAvailable())
    {
        GTEST_SKIP() << "fake ffprobe fixture is not available";
    }

    TemporaryDirectory directory;
    const std::filesystem::path path =
        writeSample(directory, "clip.mp4", "FAKE:valid");

    FfprobeBackend backend(fakeConfig());

    ProbeBackendRequest request;
    request.path = path;
    request.timeout = std::chrono::seconds(10);
    request.maxOutputBytes = 1u * 1024u * 1024u;

    const auto response = backend.probe(request, ProbeCancellationToken{});

    ASSERT_TRUE(response);
    EXPECT_NE(response.value().payload.find(jsonEscaped(utf8Path(path))),
              std::string::npos);
    EXPECT_NE(response.value().payload.find("\"h264\""), std::string::npos);
}

TEST(ProbeProcess, ProbesThroughTheServiceAndNormalizesOutput)
{
    if (!fixtureAvailable())
    {
        GTEST_SKIP() << "fake ffprobe fixture is not available";
    }

    TemporaryDirectory directory;
    const std::filesystem::path path =
        writeSample(directory, "clip.mp4", "FAKE:valid");

    ProbeService service(std::make_unique<FfprobeBackend>(fakeConfig()));

    const ProbeResult result = service.probeOne(path);

    ASSERT_TRUE(result.succeeded()) << "real adapter probe failed";
    ASSERT_TRUE(result.media.has_value());
    EXPECT_EQ(result.media->category, MediaCategory::Video);
    ASSERT_EQ(result.media->streams.size(), 1u);
    EXPECT_EQ(result.media->provenance.backendIdentifier, "ffprobe");
}

TEST(ProbeProcess, HandlesUnicodePathsThroughTheProcessBoundary)
{
    if (!fixtureAvailable())
    {
        GTEST_SKIP() << "fake ffprobe fixture is not available";
    }

    TemporaryDirectory directory;
    const std::filesystem::path path =
        directory.path() /
        std::filesystem::path(u8"\u00e9l\u00e9ment \u65e5\u672c.mp4");
    test_support::writeFile(path, "FAKE:valid");

    FfprobeBackend backend(fakeConfig());

    ProbeBackendRequest request;
    request.path = path;
    request.timeout = std::chrono::seconds(10);

    const auto response = backend.probe(request, ProbeCancellationToken{});

    ASSERT_TRUE(response);
    EXPECT_NE(response.value().payload.find(jsonEscaped(utf8Path(path))),
              std::string::npos);
}

TEST(ProbeProcess, ReportsMissingExecutable)
{
    TemporaryDirectory directory;

    FfprobeBackendConfig config;
    config.executable = directory.path() / "missing-ffprobe.exe";

    FfprobeBackend backend(config);

    ProbeBackendRequest request;
    request.path = writeSample(directory, "clip.mp4", "FAKE:valid");
    request.timeout = std::chrono::seconds(5);

    const auto response = backend.probe(request, ProbeCancellationToken{});

    ASSERT_FALSE(response);
    EXPECT_TRUE(response.error().kind == ProbeFailureKind::BackendUnavailable ||
                response.error().kind ==
                    ProbeFailureKind::BackendInitializationFailed);
}

TEST(ProbeProcess, TerminatesTimedOutBackend)
{
    if (!fixtureAvailable())
    {
        GTEST_SKIP() << "fake ffprobe fixture is not available";
    }

    TemporaryDirectory directory;
    const std::filesystem::path path =
        writeSample(directory, "slow.mp4", "FAKE:timeout");

    ProbeService service(std::make_unique<FfprobeBackend>(fakeConfig()));

    ProbeOptions options;
    options.timeout = std::chrono::milliseconds(300);

    const ProbeResult result = service.probeOne(path, options);

    ASSERT_TRUE(result.failure.has_value());
    EXPECT_EQ(result.failure->kind, ProbeFailureKind::BackendTimeout);
}

TEST(ProbeProcess, ClassifiesCorruptAndGenericExitCodes)
{
    if (!fixtureAvailable())
    {
        GTEST_SKIP() << "fake ffprobe fixture is not available";
    }

    TemporaryDirectory directory;

    ProbeService service(std::make_unique<FfprobeBackend>(fakeConfig()));

    const ProbeResult corrupt =
        service.probeOne(writeSample(directory, "bad.mp4", "FAKE:corrupt"));
    ASSERT_TRUE(corrupt.failure.has_value());
    EXPECT_EQ(corrupt.failure->kind, ProbeFailureKind::CorruptMedia);

    const ProbeResult generic =
        service.probeOne(writeSample(directory, "generic.mp4", "FAKE:generic"));
    ASSERT_TRUE(generic.failure.has_value());
    EXPECT_EQ(generic.failure->kind, ProbeFailureKind::BackendFailure);

    const ProbeResult permission = service.probeOne(
        writeSample(directory, "permission.mp4", "FAKE:permission"));
    ASSERT_TRUE(permission.failure.has_value());
    EXPECT_EQ(permission.failure->kind, ProbeFailureKind::AccessDenied);

    const ProbeResult truncated = service.probeOne(
        writeSample(directory, "truncated.mp4", "FAKE:truncated"));
    ASSERT_TRUE(truncated.failure.has_value());
    EXPECT_EQ(truncated.failure->kind, ProbeFailureKind::TruncatedMedia);

    const ProbeResult unsupported = service.probeOne(
        writeSample(directory, "unsupported.mp4", "FAKE:unsupported"));
    ASSERT_TRUE(unsupported.failure.has_value());
    EXPECT_EQ(unsupported.failure->kind, ProbeFailureKind::UnsupportedFormat);
}

TEST(ProbeProcess, DetectsAbnormalTermination)
{
    if (!fixtureAvailable())
    {
        GTEST_SKIP() << "fake ffprobe fixture is not available";
    }

    TemporaryDirectory directory;
    const std::filesystem::path path =
        writeSample(directory, "crash.mp4", "FAKE:crash");

    ProbeService service(std::make_unique<FfprobeBackend>(fakeConfig()));

    const ProbeResult result = service.probeOne(path);

    ASSERT_TRUE(result.failure.has_value());
    EXPECT_EQ(result.failure->kind, ProbeFailureKind::BackendCrashed);
}

TEST(ProbeProcess, RejectsEmptyMalformedAndStreamlessOutput)
{
    if (!fixtureAvailable())
    {
        GTEST_SKIP() << "fake ffprobe fixture is not available";
    }

    TemporaryDirectory directory;
    ProbeService service(std::make_unique<FfprobeBackend>(fakeConfig()));

    const ProbeResult empty =
        service.probeOne(writeSample(directory, "empty.mp4", "FAKE:empty"));
    ASSERT_TRUE(empty.failure.has_value());
    EXPECT_EQ(empty.failure->kind, ProbeFailureKind::InvalidOutput);

    const ProbeResult malformed = service.probeOne(
        writeSample(directory, "malformed.mp4", "FAKE:malformed"));
    ASSERT_TRUE(malformed.failure.has_value());
    EXPECT_EQ(malformed.failure->kind, ProbeFailureKind::MalformedJson);

    const ProbeResult noStreams = service.probeOne(
        writeSample(directory, "nostreams.mp4", "FAKE:nostreams"));
    ASSERT_TRUE(noStreams.failure.has_value());
    EXPECT_EQ(noStreams.failure->kind, ProbeFailureKind::NoStreams);
}

TEST(ProbeProcess, CancelsATimedOutProcess)
{
    if (!fixtureAvailable())
    {
        GTEST_SKIP() << "fake ffprobe fixture is not available";
    }

    TemporaryDirectory directory;
    const std::filesystem::path path =
        writeSample(directory, "cancel.mp4", "FAKE:timeout");

    ProbeService service(std::make_unique<FfprobeBackend>(fakeConfig()));

    ProbeOptions options;
    options.timeout = std::chrono::seconds(30);

    const auto task = service.probeAsync({path}, options);
    ASSERT_TRUE(task);
    task.value()->cancel();

    const ProbeBatchResult result = task.value()->wait();

    if (result.cancelled)
    {
        EXPECT_TRUE(result.results.empty());
    }
    else
    {
        ASSERT_EQ(result.results.size(), 1u);
        ASSERT_TRUE(result.results.front().failure.has_value());
        EXPECT_EQ(result.results.front().failure->kind,
                  ProbeFailureKind::Cancelled);
    }
}

} // namespace
} // namespace keymist::media::probe
