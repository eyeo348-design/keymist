#include "keymist/core/uuid/Uuid.h"

#include "keymist/core/errors/Error.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::core::uuid
{

namespace
{

core::errors::Result<Uuid> invalidUuid(std::string detail)
{
    return core::errors::Result<Uuid>::failure(
        core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                core::errors::ErrorCategory::Core,
                                "Invalid UUID string")
            .withModule("core.uuid")
            .withDetail(std::move(detail)));
}

int hexValue(char character) noexcept
{
    if (character >= '0' && character <= '9')
    {
        return character - '0';
    }

    if (character >= 'a' && character <= 'f')
    {
        return character - 'a' + 10;
    }

    if (character >= 'A' && character <= 'F')
    {
        return character - 'A' + 10;
    }

    return -1;
}

constexpr char kHexDigits[] = "0123456789abcdef";

} // namespace

core::errors::Result<Uuid> Uuid::parse(std::string_view text)
{
    if (text.size() != kStringLength)
    {
        return invalidUuid("expected 36 characters");
    }

    Uuid::Bytes bytes{};
    std::size_t byteIndex = 0;

    for (std::size_t index = 0; index < text.size();)
    {
        if (index == 8 || index == 13 || index == 18 || index == 23)
        {
            if (text[index] != '-')
            {
                return invalidUuid("expected a '-' separator");
            }

            ++index;
            continue;
        }

        const int high = hexValue(text[index]);
        const int low = hexValue(text[index + 1]);

        if (high < 0 || low < 0)
        {
            return invalidUuid("expected hexadecimal digits");
        }

        bytes[byteIndex++] =
            static_cast<std::uint8_t>((high << 4) | low);
        index += 2;
    }

    return core::errors::Result<Uuid>::success(Uuid(bytes));
}

std::string Uuid::toString() const
{
    std::string result;
    result.reserve(kStringLength);

    for (std::size_t index = 0; index < bytes_.size(); ++index)
    {
        if (index == 4 || index == 6 || index == 8 || index == 10)
        {
            result.push_back('-');
        }

        result.push_back(kHexDigits[bytes_[index] >> 4U]);
        result.push_back(kHexDigits[bytes_[index] & 0x0FU]);
    }

    return result;
}

} // namespace keymist::core::uuid
