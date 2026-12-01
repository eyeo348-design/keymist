#pragma once

#include <string_view>

namespace keymist
{

// Application identity in one place. The executable sets Qt's application
// metadata from these values and logs them during startup. Build-specific
// values come from CMake compile definitions; nothing is hardcoded in more than
// one place.
struct ApplicationMetadata
{
    // Product name, "Keymist".
    std::string_view name;

    // Project version from CMake (for example "0.1.0").
    std::string_view version;

    // Organization name, empty until one is defined for the project.
    std::string_view organization;

    // Build configuration such as "Debug" or "Release".
    std::string_view buildType;

    // Short Git commit recorded at configure time, empty when unavailable.
    std::string_view commit;
};

// Returns the metadata compiled into the application. Values that CMake did not
// provide fall back to "unknown" (or empty for the optional commit) rather than
// inventing a release identifier.
[[nodiscard]] ApplicationMetadata applicationMetadata() noexcept;

} // namespace keymist
