#pragma once

namespace keymist::core::types
{

// A point in a two-dimensional coordinate space. Geometry uses double for
// sub-pixel transforms and layout math; comparisons are exact, so callers that
// need tolerance must apply it themselves.
struct Point2D
{
    double x = 0.0;
    double y = 0.0;

    constexpr Point2D() noexcept = default;

    constexpr Point2D(double xValue, double yValue) noexcept
        : x(xValue), y(yValue)
    {
    }

    friend constexpr bool operator==(const Point2D &lhs,
                                     const Point2D &rhs) noexcept = default;

    friend constexpr Point2D operator+(Point2D lhs, Point2D rhs) noexcept
    {
        return Point2D(lhs.x + rhs.x, lhs.y + rhs.y);
    }

    friend constexpr Point2D operator-(Point2D lhs, Point2D rhs) noexcept
    {
        return Point2D(lhs.x - rhs.x, lhs.y - rhs.y);
    }
};

// A width/height pair. Negative dimensions are representable but make the size
// empty; they are not silently clamped.
struct Size2D
{
    double width = 0.0;
    double height = 0.0;

    constexpr Size2D() noexcept = default;

    constexpr Size2D(double widthValue, double heightValue) noexcept
        : width(widthValue), height(heightValue)
    {
    }

    [[nodiscard]] constexpr bool isEmpty() const noexcept
    {
        return width <= 0.0 || height <= 0.0;
    }

    friend constexpr bool operator==(const Size2D &lhs,
                                     const Size2D &rhs) noexcept = default;
};

// An axis-aligned rectangle defined by its top-left corner and size. Edges are
// half-open: a point on the left or top edge is inside, while a point on the
// right or bottom edge is outside. An empty rectangle has a non-positive width
// or height and contains no points.
struct Rect2D
{
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;

    constexpr Rect2D() noexcept = default;

    constexpr Rect2D(double xValue, double yValue, double widthValue,
                     double heightValue) noexcept
        : x(xValue), y(yValue), width(widthValue), height(heightValue)
    {
    }

    [[nodiscard]] constexpr bool isEmpty() const noexcept
    {
        return width <= 0.0 || height <= 0.0;
    }

    [[nodiscard]] constexpr double left() const noexcept
    {
        return x;
    }

    [[nodiscard]] constexpr double top() const noexcept
    {
        return y;
    }

    // Only meaningful for a non-empty rectangle.
    [[nodiscard]] constexpr double right() const noexcept
    {
        return x + width;
    }

    // Only meaningful for a non-empty rectangle.
    [[nodiscard]] constexpr double bottom() const noexcept
    {
        return y + height;
    }

    [[nodiscard]] constexpr bool contains(Point2D point) const noexcept
    {
        return !isEmpty() && point.x >= x && point.x < right() &&
               point.y >= y && point.y < bottom();
    }

    // Set containment. A non-empty other rectangle must fit inside this
    // rectangle. An empty other rectangle is contained only when its top-left
    // corner is contained by this rectangle, so an empty rectangle on the right
    // or bottom edge is not contained.
    [[nodiscard]] constexpr bool contains(const Rect2D &other) const noexcept
    {
        if (other.isEmpty())
        {
            return contains(Point2D(other.x, other.y));
        }

        return other.x >= x && other.y >= y && other.right() <= right() &&
               other.bottom() <= bottom();
    }

    // Half-open overlap. Empty rectangles never intersect anything.
    [[nodiscard]] constexpr bool intersects(const Rect2D &other) const noexcept
    {
        return !isEmpty() && !other.isEmpty() && x < other.right() &&
               other.x < right() && y < other.bottom() &&
               other.y < bottom();
    }

    friend constexpr bool operator==(const Rect2D &lhs,
                                     const Rect2D &rhs) noexcept = default;
};

} // namespace keymist::core::types
