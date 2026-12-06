#include "keymist/core/video/VideoResolution.h"

#include "VideoError.h"

#include <limits>

namespace keymist::core::video
{

core::errors::Result<VideoResolution>
VideoResolution::fromDimensions(std::int64_t width, std::int64_t height)
{
    if (width <= 0 || height <= 0)
    {
        return core::errors::Result<VideoResolution>::failure(
            detail::videoError("Invalid video resolution",
                               "width and height must be positive"));
    }

    constexpr std::int64_t kMaxDimension =
        std::numeric_limits<std::int32_t>::max();

    if (width > kMaxDimension || height > kMaxDimension)
    {
        return core::errors::Result<VideoResolution>::failure(
            detail::videoError("Invalid video resolution",
                               "width and height must fit in 32 bits"));
    }

    if (width > std::numeric_limits<std::int64_t>::max() / height)
    {
        return core::errors::Result<VideoResolution>::failure(
            detail::videoError("Invalid video resolution",
                               "pixel count overflows a 64-bit value"));
    }

    return core::errors::Result<VideoResolution>::success(
        VideoResolution(static_cast<std::int32_t>(width),
                        static_cast<std::int32_t>(height)));
}

VideoResolution VideoResolution::sd640x360()
{
    return VideoResolution(640, 360);
}

VideoResolution VideoResolution::hd720p()
{
    return VideoResolution(1280, 720);
}

VideoResolution VideoResolution::fhd1080p()
{
    return VideoResolution(1920, 1080);
}

VideoResolution VideoResolution::qhd1440p()
{
    return VideoResolution(2560, 1440);
}

VideoResolution VideoResolution::uhd2160p()
{
    return VideoResolution(3840, 2160);
}

VideoResolution VideoResolution::dci2k()
{
    return VideoResolution(2048, 1080);
}

VideoResolution VideoResolution::portrait360x640()
{
    return VideoResolution(360, 640);
}

VideoResolution VideoResolution::portrait720x1280()
{
    return VideoResolution(720, 1280);
}

VideoResolution VideoResolution::portrait1080x1920()
{
    return VideoResolution(1080, 1920);
}

VideoResolution VideoResolution::square720()
{
    return VideoResolution(720, 720);
}

VideoResolution VideoResolution::square1080()
{
    return VideoResolution(1080, 1080);
}

VideoResolution VideoResolution::square1440()
{
    return VideoResolution(1440, 1440);
}

} // namespace keymist::core::video
