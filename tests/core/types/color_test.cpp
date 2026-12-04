#include "keymist/core/types/Color.h"

#include <gtest/gtest.h>

namespace
{

using keymist::core::types::Color;

TEST(ColorTests, DefaultsToOpaqueBlack)
{
    const Color color;

    EXPECT_EQ(color.red(), 0);
    EXPECT_EQ(color.green(), 0);
    EXPECT_EQ(color.blue(), 0);
    EXPECT_EQ(color.alpha(), 255);
}

TEST(ColorTests, CreatesFromRgbaComponents)
{
    const Color color = Color::fromRgba(12, 34, 56, 78);

    EXPECT_EQ(color.red(), 12);
    EXPECT_EQ(color.green(), 34);
    EXPECT_EQ(color.blue(), 56);
    EXPECT_EQ(color.alpha(), 78);
}

TEST(ColorTests, DefaultsAlphaToOpaque)
{
    const Color color = Color::fromRgba(1, 2, 3);

    EXPECT_EQ(color.alpha(), 255);
}

TEST(ColorTests, ClampsEveryChannel)
{
    const Color low = Color::fromRgba(-1, -100, -256, -1);
    const Color high = Color::fromRgba(256, 1000, 999, 300);

    EXPECT_EQ(low.red(), 0);
    EXPECT_EQ(low.green(), 0);
    EXPECT_EQ(low.blue(), 0);
    EXPECT_EQ(low.alpha(), 0);

    EXPECT_EQ(high.red(), 255);
    EXPECT_EQ(high.green(), 255);
    EXPECT_EQ(high.blue(), 255);
    EXPECT_EQ(high.alpha(), 255);
}

TEST(ColorTests, PreservesBoundaryValues)
{
    const Color transparentBlack = Color::fromRgba(0, 0, 0, 0);
    const Color opaqueWhite = Color::fromRgba(255, 255, 255, 255);

    EXPECT_EQ(transparentBlack.alpha(), 0);
    EXPECT_EQ(opaqueWhite.red(), 255);
    EXPECT_EQ(opaqueWhite.green(), 255);
    EXPECT_EQ(opaqueWhite.blue(), 255);
    EXPECT_EQ(opaqueWhite.alpha(), 255);
}

TEST(ColorTests, ComparesAllComponents)
{
    const Color color = Color::fromRgba(10, 20, 30, 40);
    const Color same = Color::fromRgba(10, 20, 30, 40);
    const Color differentAlpha = Color::fromRgba(10, 20, 30, 41);

    EXPECT_EQ(color, same);
    EXPECT_NE(color, differentAlpha);
}

} // namespace
