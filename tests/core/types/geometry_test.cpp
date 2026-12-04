#include "keymist/core/types/Geometry.h"

#include <gtest/gtest.h>

namespace
{

using keymist::core::types::Point2D;
using keymist::core::types::Rect2D;
using keymist::core::types::Size2D;

TEST(GeometryTests, PointDefaultsToOrigin)
{
    const Point2D point;

    EXPECT_DOUBLE_EQ(point.x, 0.0);
    EXPECT_DOUBLE_EQ(point.y, 0.0);
}

TEST(GeometryTests, PointStoresAndComparesCoordinates)
{
    const Point2D point(1.5, -2.25);
    const Point2D same(1.5, -2.25);
    const Point2D different(1.5, -2.0);

    EXPECT_DOUBLE_EQ(point.x, 1.5);
    EXPECT_DOUBLE_EQ(point.y, -2.25);
    EXPECT_EQ(point, same);
    EXPECT_NE(point, different);
}

TEST(GeometryTests, PointAddsAndSubtracts)
{
    const Point2D first(1.0, 2.0);
    const Point2D second(3.0, 5.0);

    const Point2D sum = first + second;
    const Point2D difference = second - first;

    EXPECT_DOUBLE_EQ(sum.x, 4.0);
    EXPECT_DOUBLE_EQ(sum.y, 7.0);
    EXPECT_DOUBLE_EQ(difference.x, 2.0);
    EXPECT_DOUBLE_EQ(difference.y, 3.0);
}

TEST(GeometryTests, SizeDefaultsToEmpty)
{
    const Size2D size;

    EXPECT_DOUBLE_EQ(size.width, 0.0);
    EXPECT_DOUBLE_EQ(size.height, 0.0);
    EXPECT_TRUE(size.isEmpty());
}

TEST(GeometryTests, SizeIsEmptyForNonPositiveDimensions)
{
    EXPECT_TRUE(Size2D(0.0, 10.0).isEmpty());
    EXPECT_TRUE(Size2D(10.0, 0.0).isEmpty());
    EXPECT_TRUE(Size2D(-1.0, 10.0).isEmpty());
    EXPECT_TRUE(Size2D(10.0, -1.0).isEmpty());
    EXPECT_FALSE(Size2D(0.5, 0.5).isEmpty());
}

TEST(GeometryTests, RectDefaultsToEmptyAtOrigin)
{
    const Rect2D rectangle;

    EXPECT_DOUBLE_EQ(rectangle.x, 0.0);
    EXPECT_DOUBLE_EQ(rectangle.y, 0.0);
    EXPECT_DOUBLE_EQ(rectangle.width, 0.0);
    EXPECT_DOUBLE_EQ(rectangle.height, 0.0);
    EXPECT_TRUE(rectangle.isEmpty());
}

TEST(GeometryTests, RectExposesHalfOpenEdges)
{
    const Rect2D rectangle(1.0, 2.0, 10.0, 20.0);

    EXPECT_DOUBLE_EQ(rectangle.left(), 1.0);
    EXPECT_DOUBLE_EQ(rectangle.top(), 2.0);
    EXPECT_DOUBLE_EQ(rectangle.right(), 11.0);
    EXPECT_DOUBLE_EQ(rectangle.bottom(), 22.0);
}

TEST(GeometryTests, RectContainsPointWithHalfOpenEdges)
{
    const Rect2D rectangle(10.0, 20.0, 30.0, 40.0);

    EXPECT_TRUE(rectangle.contains(Point2D(10.0, 20.0)));
    EXPECT_TRUE(rectangle.contains(Point2D(39.5, 59.5)));
    EXPECT_FALSE(rectangle.contains(Point2D(40.0, 30.0)));
    EXPECT_FALSE(rectangle.contains(Point2D(20.0, 60.0)));
    EXPECT_FALSE(rectangle.contains(Point2D(9.5, 30.0)));
    EXPECT_FALSE(rectangle.contains(Point2D(20.0, 19.5)));
}

TEST(GeometryTests, EmptyRectContainsNoPoints)
{
    const Rect2D zeroSize(10.0, 20.0, 0.0, 10.0);
    const Rect2D negativeSize(10.0, 20.0, -1.0, 10.0);

    EXPECT_TRUE(zeroSize.isEmpty());
    EXPECT_TRUE(negativeSize.isEmpty());
    EXPECT_FALSE(zeroSize.contains(Point2D(10.0, 20.0)));
    EXPECT_FALSE(negativeSize.contains(Point2D(10.0, 20.0)));
}

TEST(GeometryTests, RectContainsInnerRect)
{
    const Rect2D outer(0.0, 0.0, 100.0, 50.0);
    const Rect2D inner(10.0, 10.0, 20.0, 20.0);
    const Rect2D same(0.0, 0.0, 100.0, 50.0);
    const Rect2D crossing(50.0, 40.0, 60.0, 20.0);
    const Rect2D emptyInside(50.0, 25.0, 0.0, 0.0);
    const Rect2D emptyOutside(200.0, 200.0, 0.0, 0.0);
    const Rect2D emptyAtOrigin(0.0, 0.0, 0.0, 0.0);
    const Rect2D emptyAtRightEdge(100.0, 0.0, 0.0, 0.0);
    const Rect2D emptyAtBottomEdge(0.0, 50.0, 0.0, 0.0);

    EXPECT_TRUE(outer.contains(inner));
    EXPECT_TRUE(outer.contains(same));
    EXPECT_FALSE(outer.contains(crossing));
    EXPECT_TRUE(outer.contains(emptyInside));
    EXPECT_FALSE(outer.contains(emptyOutside));
    EXPECT_TRUE(outer.contains(emptyAtOrigin));
    EXPECT_FALSE(outer.contains(emptyAtRightEdge));
    EXPECT_FALSE(outer.contains(emptyAtBottomEdge));
}

TEST(GeometryTests, EmptyRectDoesNotContainNonEmptyRect)
{
    const Rect2D empty(0.0, 0.0, 0.0, 0.0);
    const Rect2D emptyAtSamePosition(0.0, 0.0, 0.0, 0.0);
    const Rect2D nonEmpty(0.0, 0.0, 1.0, 1.0);

    EXPECT_FALSE(empty.contains(nonEmpty));
    EXPECT_FALSE(empty.contains(emptyAtSamePosition));
}

TEST(GeometryTests, RectIntersectsWithHalfOpenEdges)
{
    const Rect2D first(0.0, 0.0, 10.0, 10.0);
    const Rect2D adjacentRight(10.0, 0.0, 10.0, 10.0);
    const Rect2D adjacentBelow(0.0, 10.0, 10.0, 10.0);
    const Rect2D overlapping(5.0, 5.0, 10.0, 10.0);
    const Rect2D cornerTouch(10.0, 10.0, 5.0, 5.0);
    const Rect2D empty(5.0, 5.0, 0.0, 0.0);

    EXPECT_FALSE(first.intersects(adjacentRight));
    EXPECT_FALSE(first.intersects(adjacentBelow));
    EXPECT_TRUE(first.intersects(overlapping));
    EXPECT_FALSE(first.intersects(cornerTouch));
    EXPECT_FALSE(first.intersects(empty));
    EXPECT_FALSE(empty.intersects(first));
}

TEST(GeometryTests, RectComparesByAllFields)
{
    const Rect2D rectangle(1.0, 2.0, 3.0, 4.0);
    const Rect2D same(1.0, 2.0, 3.0, 4.0);
    const Rect2D different(1.0, 2.0, 3.0, 5.0);

    EXPECT_EQ(rectangle, same);
    EXPECT_NE(rectangle, different);
}

} // namespace
