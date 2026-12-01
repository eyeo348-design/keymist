#pragma once

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace keymist::test
{

// Reads a whole file as text. Returns an empty string when the file cannot be
// opened, which keeps assertions readable in tests that expect a missing file.
inline std::string readFile(const std::filesystem::path &path)
{
    std::ifstream stream(path, std::ios::in | std::ios::binary);

    if (!stream)
    {
        return {};
    }

    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

inline bool contains(std::string_view text, std::string_view needle)
{
    return text.find(needle) != std::string_view::npos;
}

inline std::size_t countOccurrences(std::string_view text,
                                    std::string_view needle)
{
    std::size_t count = 0;
    std::size_t position = 0;

    while ((position = text.find(needle, position)) != std::string_view::npos)
    {
        ++count;
        position += needle.size();
    }

    return count;
}

inline std::size_t lineCount(std::string_view text)
{
    return countOccurrences(text, "\n");
}

} // namespace keymist::test
