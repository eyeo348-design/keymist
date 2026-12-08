#include "keymist/media/probe/ProbeJson.h"

#include <gtest/gtest.h>

#include <string>

namespace keymist::media::probe
{
namespace
{

TEST(ProbeJson, ParsesObjectsArraysAndScalars)
{
    const auto parsed = parseJson(
        R"({"name":"clip","count":3,"ratio":"30000/1001","ok":true,"nothing":null,"items":[1,"two"]})");

    ASSERT_TRUE(parsed);
    const JsonValue &root = parsed.value();
    ASSERT_TRUE(root.isObject());

    ASSERT_NE(root.find("name"), nullptr);
    EXPECT_TRUE(root.find("name")->isString());
    EXPECT_EQ(root.find("name")->text(), "clip");

    ASSERT_NE(root.find("count"), nullptr);
    EXPECT_TRUE(root.find("count")->isNumber());
    EXPECT_EQ(root.find("count")->text(), "3");

    // Numbers keep their lexical token so rational values are never lost.
    ASSERT_NE(root.find("ratio"), nullptr);
    EXPECT_EQ(root.find("ratio")->text(), "30000/1001");

    EXPECT_TRUE(root.find("ok")->boolValue());
    EXPECT_TRUE(root.find("nothing")->isNull());

    ASSERT_NE(root.find("items"), nullptr);
    ASSERT_TRUE(root.find("items")->isArray());
    ASSERT_EQ(root.find("items")->elements().size(), 2u);
    EXPECT_EQ(root.find("items")->elements()[0].text(), "1");
}

TEST(ProbeJson, PreservesNumberTokenText)
{
    const auto parsed = parseJson(R"([123.4500e2,-0.5,0])");
    ASSERT_TRUE(parsed);
    const auto &elements = parsed.value().elements();
    ASSERT_EQ(elements.size(), 3u);
    EXPECT_EQ(elements[0].text(), "123.4500e2");
    EXPECT_EQ(elements[1].text(), "-0.5");
    EXPECT_EQ(elements[2].text(), "0");
}

TEST(ProbeJson, DecodesEscapesAndSurrogatePairs)
{
    const auto parsed = parseJson(
        R"({"escaped":"a\"b\\c\/d\b\f\n\r\t","unicode":"\u00e9","emoji":"\ud83d\ude00"})");
    ASSERT_TRUE(parsed);

    EXPECT_EQ(parsed.value().find("escaped")->text(), "a\"b\\c/d\b\f\n\r\t");
    EXPECT_EQ(parsed.value().find("unicode")->text(), "\xc3\xa9");
    EXPECT_EQ(parsed.value().find("emoji")->text(), "\xf0\x9f\x98\x80");
}

TEST(ProbeJson, DuplicateKeysUseTheLastValue)
{
    const auto parsed = parseJson(R"({"key":"first","key":"second"})");
    ASSERT_TRUE(parsed);
    ASSERT_NE(parsed.value().find("key"), nullptr);
    EXPECT_EQ(parsed.value().find("key")->text(), "second");
}

TEST(ProbeJson, RejectsTrailingData)
{
    const auto parsed = parseJson("{} {}");
    ASSERT_FALSE(parsed);
    EXPECT_NE(parsed.error().message.find("trailing"), std::string::npos);
}

TEST(ProbeJson, RejectsMalformedInput)
{
    for (const std::string &text : {std::string("{"), std::string("[1,]"),
                                    std::string("{\"a\":}"),
                                    std::string("{\"a\" 1}"),
                                    std::string("tru"), std::string("01"),
                                    std::string("\"unterminated")})
    {
        EXPECT_FALSE(parseJson(text)) << "input: " << text;
    }
}

TEST(ProbeJson, RejectsInvalidEscapesAndControlCharacters)
{
    EXPECT_FALSE(parseJson(R"({"a":"\q"})"));
    EXPECT_FALSE(parseJson(std::string("{\"a\":\"") + '\x01' + "\"}"));
}

TEST(ProbeJson, RejectsInvalidUtf8)
{
    std::string text = "\"";
    text.push_back(static_cast<char>(0xff));
    text.push_back('"');

    EXPECT_FALSE(parseJson(text));
}

TEST(ProbeJson, EnforcesDepthLimit)
{
    std::string text;
    constexpr int kDepth = 40;

    for (int index = 0; index < kDepth; ++index)
    {
        text.push_back('[');
    }

    for (int index = 0; index < kDepth; ++index)
    {
        text.push_back(']');
    }

    JsonParseLimits limits;
    limits.maxDepth = 8;

    const auto parsed = parseJson(text, limits);
    ASSERT_FALSE(parsed);
    EXPECT_NE(parsed.error().message.find("nesting"), std::string::npos);
}

TEST(ProbeJson, EnforcesElementAndSizeLimits)
{
    JsonParseLimits elementLimits;
    elementLimits.maxContainerElements = 4;

    EXPECT_FALSE(parseJson("[1,2,3,4,5]", elementLimits));

    JsonParseLimits sizeLimits;
    sizeLimits.maxInputBytes = 4;

    const auto parsed = parseJson("[1,2,3]", sizeLimits);
    ASSERT_FALSE(parsed);
    EXPECT_NE(parsed.error().message.find("limit"), std::string::npos);
}

TEST(ProbeJson, ValidatesUtf8)
{
    EXPECT_TRUE(isValidUtf8("plain ascii"));
    EXPECT_TRUE(isValidUtf8("\xc3\xa9"));
    EXPECT_TRUE(isValidUtf8("\xf0\x9f\x98\x80"));

    EXPECT_FALSE(isValidUtf8(std::string("\xc0\xaf")));      // overlong
    EXPECT_FALSE(isValidUtf8(std::string("\xed\xa0\x80")));  // surrogate
    EXPECT_FALSE(isValidUtf8(std::string("\xf5\x80\x80\x80"))); // > U+10FFFF
    EXPECT_FALSE(isValidUtf8(std::string("\xc3")));          // truncated
}

} // namespace
} // namespace keymist::media::probe
