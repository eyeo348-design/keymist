#include "keymist/core/uuid/Uuid.h"

#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_set>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::uuid::Uuid;

static_assert(Uuid::kByteCount == 16);
static_assert(sizeof(Uuid) == 16);
static_assert(std::is_trivially_copyable_v<Uuid>);

Uuid::Bytes makeSequentialBytes()
{
    Uuid::Bytes bytes{};

    for (std::size_t index = 0; index < bytes.size(); ++index)
    {
        bytes[index] = static_cast<std::uint8_t>(index);
    }

    return bytes;
}

TEST(UuidTests, DefaultsToNil)
{
    const Uuid uuid;

    EXPECT_TRUE(uuid.isNil());
    EXPECT_EQ(uuid.bytes(), Uuid::Bytes{});
    EXPECT_EQ(uuid, Uuid{});
    EXPECT_EQ(uuid.version(), 0U);
    EXPECT_FALSE(uuid.hasRfcVariant());
}

TEST(UuidTests, NonNilValuesAreRepresentationallyValid)
{
    const Uuid nil;
    const auto parsed = Uuid::parse("ffffffff-ffff-ffff-ffff-ffffffffffff");
    ASSERT_TRUE(parsed);

    EXPECT_FALSE(nil.isValid());
    EXPECT_TRUE(parsed.value().isValid());
}

TEST(UuidTests, NilTextRoundTrips)
{
    const Uuid nil;
    const std::string text = nil.toString();

    EXPECT_EQ(text, "00000000-0000-0000-0000-000000000000");

    const auto parsed = Uuid::parse(text);
    ASSERT_TRUE(parsed);
    EXPECT_TRUE(parsed.value().isNil());
    EXPECT_EQ(parsed.value(), nil);
}

TEST(UuidTests, FromBytesPreservesNetworkOrder)
{
    const Uuid::Bytes bytes = makeSequentialBytes();
    const Uuid uuid = Uuid::fromBytes(bytes);

    EXPECT_EQ(uuid.bytes(), bytes);
    EXPECT_EQ(uuid.toString(),
              "00010203-0405-0607-0809-0a0b0c0d0e0f");
}

TEST(UuidTests, ParsesCanonicalLowercase)
{
    const auto parsed = Uuid::parse("01890c2a-7b3c-7def-8abc-0123456789ab");

    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed.value().toString(),
              "01890c2a-7b3c-7def-8abc-0123456789ab");
    EXPECT_EQ(parsed.value().version(), 7U);
    EXPECT_TRUE(parsed.value().hasRfcVariant());
}

TEST(UuidTests, ParsesUppercaseAndMixedCase)
{
    const auto lowercase = Uuid::parse("01890c2a-7b3c-7def-8abc-0123456789ab");
    const auto uppercase = Uuid::parse("01890C2A-7B3C-7DEF-8ABC-0123456789AB");
    const auto mixed = Uuid::parse("01890c2A-7B3c-7deF-8aBc-0123456789Ab");

    ASSERT_TRUE(lowercase);
    ASSERT_TRUE(uppercase);
    ASSERT_TRUE(mixed);

    EXPECT_EQ(lowercase.value(), uppercase.value());
    EXPECT_EQ(lowercase.value(), mixed.value());
    EXPECT_EQ(uppercase.value().toString(),
              "01890c2a-7b3c-7def-8abc-0123456789ab");
}

TEST(UuidTests, ParsePreservesVersionAndVariantBits)
{
    const auto parsed = Uuid::parse("ffffffff-ffff-ffff-ffff-ffffffffffff");

    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed.value().bytes(), (Uuid::Bytes{0xFF, 0xFF, 0xFF, 0xFF,
                                                   0xFF, 0xFF, 0xFF, 0xFF,
                                                   0xFF, 0xFF, 0xFF, 0xFF,
                                                   0xFF, 0xFF, 0xFF, 0xFF}));
    EXPECT_EQ(parsed.value().version(), 15U);
    EXPECT_FALSE(parsed.value().hasRfcVariant());
}

TEST(UuidTests, RejectsMalformedStrings)
{
    const std::string_view invalid[] = {
        "",
        "01890c2a-7b3c-7def-8abc-0123456789a",
        "01890c2a-7b3c-7def-8abc-0123456789abc",
        "01890c2a7b3c7def8abc0123456789ab",
        "01890c2a-7b3c-7def-8abc0123456789ab",
        "01890c2a_7b3c-7def-8abc-0123456789ab",
        "01890c2a-7b3c-7def-8abc-0123456789aG",
        "01890c2a-7b3c-7def-8abc-0123456789ag",
        "01890c2a-7b3c-7def-8abc-0123456789a ",
        " 1890c2a-7b3c-7def-8abc-0123456789ab",
        "{01890c2a-7b3c-7def-8abc-0123456789ab}",
        "urn:uuid:01890c2a-7b3c-7def-8abc-0123456789ab",
        "01890c2a-7b3c-7def-8abc-0123456789ab\n",
    };

    for (const std::string_view text : invalid)
    {
        const auto parsed = Uuid::parse(text);
        ASSERT_FALSE(parsed) << "accepted: '" << text << "'";
        EXPECT_EQ(parsed.error().code(), ErrorCode::InvalidArgument);
    }
}

TEST(UuidTests, ComparesLexicographicallyByBytes)
{
    const auto low = Uuid::parse("00000000-0000-4000-8000-000000000000");
    const auto middle = Uuid::parse("00000000-0000-4000-8000-000000000001");
    const auto high = Uuid::parse("00000001-0000-4000-8000-000000000000");

    ASSERT_TRUE(low);
    ASSERT_TRUE(middle);
    ASSERT_TRUE(high);

    EXPECT_LT(low.value(), middle.value());
    EXPECT_LT(middle.value(), high.value());
    EXPECT_EQ(low.value(), Uuid::parse(low.value().toString()).value());
}

TEST(UuidTests, DetectsVersionAndVariant)
{
    const auto version4 = Uuid::parse("00000000-0000-4000-8000-000000000000");
    const auto version7 = Uuid::parse("00000000-0000-7000-9000-000000000000");
    const auto nonRfcVariant = Uuid::parse("00000000-0000-7000-0000-000000000000");
    const auto variant10 = Uuid::parse("00000000-0000-7000-8000-000000000000");
    const auto variant11 = Uuid::parse("00000000-0000-7000-c000-000000000000");

    ASSERT_TRUE(version4);
    ASSERT_TRUE(version7);
    ASSERT_TRUE(nonRfcVariant);
    ASSERT_TRUE(variant10);
    ASSERT_TRUE(variant11);

    EXPECT_EQ(version4.value().version(), 4U);
    EXPECT_TRUE(version4.value().hasRfcVariant());
    EXPECT_EQ(version7.value().version(), 7U);
    EXPECT_TRUE(version7.value().hasRfcVariant());
    EXPECT_FALSE(nonRfcVariant.value().hasRfcVariant());
    EXPECT_TRUE(variant10.value().hasRfcVariant());
    EXPECT_FALSE(variant11.value().hasRfcVariant());
}

TEST(UuidTests, ExtractsUuidV7Timestamp)
{
    const auto parsed = Uuid::parse("01890c2a-7b3c-7def-8abc-0123456789ab");

    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed.value().timestampMilliseconds(), 0x01890C2A7B3CULL);
}

TEST(UuidTests, HashesEqualValuesEqually)
{
    const auto first = Uuid::parse("01890c2a-7b3c-7def-8abc-0123456789ab");
    const auto second = Uuid::parse("01890C2A-7B3C-7DEF-8ABC-0123456789AB");
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    const std::hash<Uuid> hasher;
    EXPECT_EQ(hasher(first.value()), hasher(second.value()));
}

TEST(UuidTests, WorksInUnorderedContainers)
{
    const auto first = Uuid::parse("01890c2a-7b3c-7def-8abc-0123456789ab");
    const auto second = Uuid::parse("01890c2a-7b3c-7def-8abc-0123456789ac");
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    std::unordered_set<Uuid> values;
    EXPECT_TRUE(values.insert(first.value()).second);
    EXPECT_FALSE(values.insert(first.value()).second);
    EXPECT_TRUE(values.insert(second.value()).second);
    EXPECT_EQ(values.size(), 2U);
}

} // namespace
