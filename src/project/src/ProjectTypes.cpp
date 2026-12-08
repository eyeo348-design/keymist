#include "keymist/project/ProjectTypes.h"

#include "keymist/core/errors/ErrorCode.h"

#include <string>

namespace keymist::project
{

bool isValidObjectName(std::string_view name) noexcept
{
    if (name.empty() || name.size() > kMaxObjectNameLength)
    {
        return false;
    }

    if (name.front() == ' ' || name.back() == ' ')
    {
        return false;
    }

    bool hasNonSpace = false;

    for (const char character : name)
    {
        const unsigned char value = static_cast<unsigned char>(character);

        if (value < 0x20U || value == 0x7FU)
        {
            return false;
        }

        if (character != ' ')
        {
            hasNonSpace = true;
        }
    }

    return hasNonSpace;
}

core::errors::Result<void>
validateObjectName(std::string_view name, std::string_view objectKind)
{
    if (name.empty())
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid " + std::string(objectKind) + " name")
                .withModule("project")
                .withDetail("name must not be empty"));
    }

    if (name.size() > kMaxObjectNameLength)
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid " + std::string(objectKind) + " name")
                .withModule("project")
                .withDetail("name exceeds the 200-byte limit"));
    }

    if (name.front() == ' ' || name.back() == ' ')
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid " + std::string(objectKind) + " name")
                .withModule("project")
                .withDetail("name must not begin or end with a space"));
    }

    for (const char character : name)
    {
        const unsigned char value = static_cast<unsigned char>(character);

        if (value < 0x20U || value == 0x7FU)
        {
            return core::errors::Result<void>::failure(
                core::errors::makeError(
                    core::errors::ErrorCode::InvalidArgument,
                    "Invalid " + std::string(objectKind) + " name")
                    .withModule("project")
                    .withDetail("name must not contain control characters"));
        }
    }

    if (!isValidObjectName(name))
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid " + std::string(objectKind) + " name")
                .withModule("project")
                .withDetail("name must contain a non-space character"));
    }

    return core::errors::Result<void>::success();
}

} // namespace keymist::project
