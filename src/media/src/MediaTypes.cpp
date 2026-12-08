#include "keymist/media/MediaTypes.h"

#include <string_view>

namespace keymist::media
{

bool isValidMetadataText(std::string_view text) noexcept
{
    if (text.empty() || text.size() > kMaxMetadataTextLength)
    {
        return false;
    }

    for (const char character : text)
    {
        const unsigned char value = static_cast<unsigned char>(character);

        if (value < 0x20U || value == 0x7FU)
        {
            return false;
        }
    }

    return true;
}

} // namespace keymist::media
