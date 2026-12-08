#include "keymist/media/probe/ProbeError.h"

#include "keymist/core/errors/Error.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace keymist::media::probe
{
namespace
{

constexpr ProbeFailureKind kAllKinds[] = {
    ProbeFailureKind::InvalidRequest,
    ProbeFailureKind::FileNotFound,
    ProbeFailureKind::AccessDenied,
    ProbeFailureKind::FileReadFailed,
    ProbeFailureKind::UnsupportedFormat,
    ProbeFailureKind::CorruptMedia,
    ProbeFailureKind::TruncatedMedia,
    ProbeFailureKind::NoStreams,
    ProbeFailureKind::BackendUnavailable,
    ProbeFailureKind::BackendInitializationFailed,
    ProbeFailureKind::BackendFailure,
    ProbeFailureKind::BackendTimeout,
    ProbeFailureKind::Cancelled,
    ProbeFailureKind::InvalidOutput,
    ProbeFailureKind::MalformedJson,
    ProbeFailureKind::MissingMetadata,
    ProbeFailureKind::BackendCrashed,
    ProbeFailureKind::ResourceExhausted,
    ProbeFailureKind::InternalFailure,
};

TEST(ProbeError, EveryKindMapsToAKnownSharedErrorCode)
{
    for (const ProbeFailureKind kind : kAllKinds)
    {
        EXPECT_TRUE(isKnownProbeFailureKind(kind)) << toString(kind);
        EXPECT_NE(toString(kind), "UnknownProbeFailureKind") << toString(kind);
        EXPECT_TRUE(
            core::errors::isKnownErrorCode(errorCodeFor(kind)))
            << toString(kind);
    }
}

TEST(ProbeError, DistinguishesBackendFailures)
{
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::BackendUnavailable),
              core::errors::ErrorCode::MediaProbeBackendUnavailable);
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::BackendInitializationFailed),
              core::errors::ErrorCode::MediaProbeBackendFailure);
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::BackendFailure),
              core::errors::ErrorCode::MediaProbeBackendFailure);
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::BackendCrashed),
              core::errors::ErrorCode::MediaProbeBackendFailure);
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::BackendTimeout),
              core::errors::ErrorCode::MediaProbeTimeout);
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::MalformedJson),
              core::errors::ErrorCode::MediaProbeInvalidOutput);
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::MissingMetadata),
              core::errors::ErrorCode::MediaProbeMissingMetadata);
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::ResourceExhausted),
              core::errors::ErrorCode::MediaProbeResourceExhausted);
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::NoStreams),
              core::errors::ErrorCode::MediaProbeNoStreams);
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::CorruptMedia),
              core::errors::ErrorCode::MediaProbeCorruptMedia);
    EXPECT_EQ(errorCodeFor(ProbeFailureKind::Cancelled),
              core::errors::ErrorCode::OperationCancelled);
}

TEST(ProbeError, BuildsStructuredFailure)
{
    const ProbeFailure failure = makeProbeFailure(
        ProbeFailureKind::BackendTimeout, std::filesystem::path("C:/media/a.mp4"),
        "Probe timed out", "backend did not answer", 2u);

    EXPECT_TRUE(failure.isValid());
    EXPECT_EQ(failure.kind, ProbeFailureKind::BackendTimeout);
    EXPECT_EQ(failure.path, std::filesystem::path("C:/media/a.mp4"));
    ASSERT_TRUE(failure.streamIndex.has_value());
    EXPECT_EQ(*failure.streamIndex, 2u);

    ASSERT_TRUE(failure.error.has_value());
    EXPECT_EQ(failure.error->code(),
              core::errors::ErrorCode::MediaProbeTimeout);
    EXPECT_EQ(failure.error->category(), core::errors::ErrorCategory::Media);
    EXPECT_EQ(failure.error->module(), "media");
    EXPECT_EQ(failure.error->message(), "Probe timed out");
    EXPECT_EQ(failure.error->detail(), "backend did not answer");
}

TEST(ProbeError, OmitsEmptyDetail)
{
    const core::errors::Error error = makeProbeError(
        ProbeFailureKind::InvalidOutput, "Bad output");

    EXPECT_FALSE(error.hasDetail());
    EXPECT_TRUE(error.hasModule());
}

TEST(ProbeError, CancellationIsNotAMalfunction)
{
    const ProbeFailure failure = makeProbeFailure(
        ProbeFailureKind::Cancelled, {}, "Cancelled");

    ASSERT_TRUE(failure.error.has_value());
    EXPECT_TRUE(failure.error->isCancelled());
}

TEST(ProbeError, MapsAvailabilityOnlyWhenTheFailureEstablishesIt)
{
    EXPECT_EQ(mediaAvailabilityFor(ProbeFailureKind::FileNotFound),
              std::optional<MediaAvailability>(MediaAvailability::Missing));
    EXPECT_EQ(mediaAvailabilityFor(ProbeFailureKind::AccessDenied),
              std::optional<MediaAvailability>(MediaAvailability::Unreadable));
    EXPECT_EQ(mediaAvailabilityFor(ProbeFailureKind::CorruptMedia),
              std::optional<MediaAvailability>(MediaAvailability::Unreadable));
    EXPECT_EQ(mediaAvailabilityFor(ProbeFailureKind::UnsupportedFormat),
              std::optional<MediaAvailability>(MediaAvailability::Unsupported));

    EXPECT_FALSE(
        mediaAvailabilityFor(ProbeFailureKind::Cancelled).has_value());
    EXPECT_FALSE(
        mediaAvailabilityFor(ProbeFailureKind::BackendUnavailable).has_value());
    EXPECT_FALSE(mediaAvailabilityFor(ProbeFailureKind::NoStreams).has_value());
}

} // namespace
} // namespace keymist::media::probe
