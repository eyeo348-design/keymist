#include "application/ApplicationMetadata.h"

namespace keymist
{

namespace
{

constexpr std::string_view kName = "Keymist";

// The project has no organization name yet. Qt then derives the per-user data
// directories from the application name alone.
constexpr std::string_view kOrganization = "";

#if defined(KEYMIST_VERSION)
constexpr std::string_view kVersion = KEYMIST_VERSION;
#else
constexpr std::string_view kVersion = "unknown";
#endif

#if defined(KEYMIST_BUILD_TYPE)
constexpr std::string_view kBuildType = KEYMIST_BUILD_TYPE;
#else
constexpr std::string_view kBuildType = "unknown";
#endif

#if defined(KEYMIST_GIT_COMMIT)
constexpr std::string_view kCommit = KEYMIST_GIT_COMMIT;
#else
constexpr std::string_view kCommit = {};
#endif

} // namespace

ApplicationMetadata applicationMetadata() noexcept
{
    return ApplicationMetadata{kName, kVersion, kOrganization, kBuildType,
                               kCommit};
}

} // namespace keymist
