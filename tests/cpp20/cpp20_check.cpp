// Keymist C++20 environment check.
//
// This program is built only against the C++ standard library. It verifies
// representative C++20 language and library features and reports which
// optional library features the selected standard library provides.
//
// Optional features are detected with feature-test macros, because a compiler
// can accept the C++20 language standard while shipping an incomplete C++20
// library. A missing optional feature is reported, not treated as a failure.

#include <algorithm>
#include <array>
#include <concepts>
#include <cstdio>
#include <filesystem>
#include <ranges>
#include <span>
#include <string>
#include <thread>
#include <vector>
#include <version>

#if defined(__has_include)
#    if __has_include(<format>)
#        include <format>
#    endif
#    if __has_include(<stop_token>)
#        include <stop_token>
#    endif
#endif

#define KEYMIST_STRINGIFY_IMPL(value) #value
#define KEYMIST_STRINGIFY(value) KEYMIST_STRINGIFY_IMPL(value)

// MSVC reports the real language version in _MSVC_LANG unless
// /Zc:__cplusplus is enabled. The project enables it, but accept either.
#if defined(_MSVC_LANG)
#    define KEYMIST_CPLUSPLUS _MSVC_LANG
#else
#    define KEYMIST_CPLUSPLUS __cplusplus
#endif

#if KEYMIST_CPLUSPLUS < 202002L
#    error "Keymist requires C++20; the compiler selected an older language standard."
#endif

#if defined(__cpp_lib_format) && __cpp_lib_format >= 201907L
#    define KEYMIST_HAS_STD_FORMAT 1
#else
#    define KEYMIST_HAS_STD_FORMAT 0
#endif

#if defined(__cpp_lib_jthread) && __cpp_lib_jthread >= 201911L
#    define KEYMIST_HAS_STD_JTHREAD 1
#else
#    define KEYMIST_HAS_STD_JTHREAD 0
#endif

namespace
{

template <typename T>
concept Numeric = std::integral<T> || std::floating_point<T>;

template <Numeric T> constexpr T twice(T value)
{
    return value + value;
}

static_assert(twice(21) == 42);
static_assert(twice(1.5) == 3.0);

constexpr bool spanIsUsable()
{
    constexpr std::array<int, 3> values{1, 2, 3};
    const std::span<const int> view{values};

    return view.size() == values.size() && view.front() == 1 && view.back() == 3;
}

static_assert(spanIsUsable());

bool filesystemIsUsable()
{
    const std::filesystem::path relative =
        std::filesystem::path("keymist") / "project" / "file.kmp";

    std::error_code error;
    const std::filesystem::path workingDirectory = std::filesystem::current_path(error);

    return !error && !workingDirectory.empty() &&
           relative.generic_string() == "keymist/project/file.kmp";
}

bool isEven(int value)
{
    return value % 2 == 0;
}

bool rangesAreUsable()
{
    std::vector<int> sorted{3, 1, 2};
    std::ranges::sort(sorted);

    if (!std::ranges::equal(sorted, std::array{1, 2, 3}))
    {
        return false;
    }

    const auto square = [](int value) { return value * value; };

    std::vector<int> squares;
    for (const int value :
         std::views::iota(1, 6) | std::views::filter(isEven) | std::views::transform(square))
    {
        squares.push_back(value);
    }

    return std::ranges::equal(squares, std::array{4, 16});
}

#if KEYMIST_HAS_STD_JTHREAD
bool jthreadIsUsable()
{
    bool ran = false;
    {
        // The stop_token parameter proves stop-token integration compiles. The
        // destructor requests a stop and joins, which makes the write visible.
        std::jthread worker([&ran](std::stop_token) { ran = true; });
    }

    return ran;
}
#endif

#if KEYMIST_HAS_STD_FORMAT
bool formatIsUsable()
{
    return std::format("{}-{}.{}", "Keymist", 0, 1) == "Keymist-0.1";
}
#endif

void printFeature(const char *name, bool available, const char *detail = "")
{
    if (detail[0] != '\0')
    {
        std::printf("  %-18s: %s (%s)\n", name, available ? "OK" : "unavailable", detail);
    }
    else
    {
        std::printf("  %-18s: %s\n", name, available ? "OK" : "unavailable");
    }
}

void printToolchain()
{
#if defined(_MSC_VER)
    std::printf("  compiler          : MSVC %s (build %s)\n", KEYMIST_STRINGIFY(_MSC_VER),
                KEYMIST_STRINGIFY(_MSC_FULL_VER));
#elif defined(__clang__)
    std::printf("  compiler          : Clang %s\n", __clang_version__);
#elif defined(__GNUC__)
    std::printf("  compiler          : GCC %s\n", __VERSION__);
#else
    std::printf("  compiler          : unknown\n");
#endif

#if defined(_LIBCPP_VERSION)
    std::printf("  standard library  : libc++\n");
#elif defined(__GLIBCXX__)
    std::printf("  standard library  : libstdc++ %s\n", KEYMIST_STRINGIFY(__GLIBCXX__));
#elif defined(_MSC_VER)
    std::printf("  standard library  : Microsoft STL\n");
#else
    std::printf("  standard library  : unknown\n");
#endif

    std::printf("  __cplusplus       : %ld\n", static_cast<long>(__cplusplus));
#if defined(_MSVC_LANG)
    std::printf("  _MSVC_LANG        : %ld\n", static_cast<long>(_MSVC_LANG));
#endif
}

} // namespace

int main()
{
    std::printf("Keymist C++20 environment check\n\n");
    printToolchain();
    std::printf("\n");

    // Concepts and std::span are verified by the static_asserts above; reaching
    // this point means both compiled successfully.
    printFeature("concepts", true);
    printFeature("std::span", true);

    const bool filesystemOk = filesystemIsUsable();
    printFeature("std::filesystem", filesystemOk);

    const bool rangesOk = rangesAreUsable();
    printFeature("std::ranges", rangesOk);

#if KEYMIST_HAS_STD_JTHREAD
    printFeature("std::jthread", jthreadIsUsable());
#else
    printFeature("std::jthread", false, "not provided by this standard library");
#endif

#if KEYMIST_HAS_STD_FORMAT
    printFeature("std::format", formatIsUsable());
#else
    printFeature("std::format", false, "not provided by this standard library");
#endif

    const bool requiredOk = filesystemOk && rangesOk;

    std::printf("\n");
    if (requiredOk)
    {
        std::printf("Required C++20 features verified.\n");
#if !KEYMIST_HAS_STD_FORMAT
        std::printf("Note: std::format is unavailable in this standard library. "
                    "This is a documented limitation, not a build failure.\n");
#endif
    }
    else
    {
        std::printf("FAILED: a required C++20 feature did not work at runtime.\n");
    }

    return requiredOk ? 0 : 1;
}
