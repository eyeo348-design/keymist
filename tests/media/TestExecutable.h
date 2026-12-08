#pragma once

#include <filesystem>

namespace keymist::media::tests
{

// Absolute path of the running test executable. Fixtures such as the fake
// ffprobe program are built into the same runtime directory, so tests locate
// them relative to this path instead of relying on the working directory.
[[nodiscard]] const std::filesystem::path &testExecutablePath();

} // namespace keymist::media::tests
