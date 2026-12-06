#include "keymist/core/video/VideoStandards.h"

#include <string>

namespace keymist::core::video
{

namespace
{

VideoFormat makeFormat(VideoResolution resolution, time::FrameRate rate,
                       Colorimetry colorimetry)
{
    // Every built-in profile uses the validated progressive, square-pixel
    // path. A failure here is a catalog programming error and is covered by
    // the built-in catalog tests.
    return VideoFormat::create(resolution, rate, VideoScan::progressive(),
                               PixelAspectRatio::squarePixels(), colorimetry)
        .value();
}

} // namespace

std::span<const FrameRatePreset> frameRatePresets() noexcept
{
    static const FrameRatePreset kPresets[] = {
        {"film_23_976", "23.976 fps", time::FrameRate::film23_976(),
         FrameRateCategory::Cinema},
        {"film_24", "24 fps", time::FrameRate::film24(),
         FrameRateCategory::Cinema},
        {"pal_25", "25 fps", time::FrameRate::pal25(),
         FrameRateCategory::Cinema | FrameRateCategory::StandardVideo},
        {"film_48", "48 fps", time::FrameRate::rate48(),
         FrameRateCategory::Cinema},
        {"ntsc_29_97", "29.97 fps", time::FrameRate::ntsc29_97(),
         FrameRateCategory::StandardVideo},
        {"video_30", "30 fps", time::FrameRate::rate30(),
         FrameRateCategory::StandardVideo},
        {"pal_50", "50 fps", time::FrameRate::pal50(),
         FrameRateCategory::StandardVideo},
        {"ntsc_59_94", "59.94 fps", time::FrameRate::ntsc59_94(),
         FrameRateCategory::StandardVideo},
        {"video_60", "60 fps", time::FrameRate::rate60(),
         FrameRateCategory::StandardVideo},
        {"hfr_100", "100 fps", time::FrameRate::rate100(),
         FrameRateCategory::HighFrameRate},
        {"ntsc_119_88", "119.88 fps", time::FrameRate::ntsc119_88(),
         FrameRateCategory::HighFrameRate},
        {"hfr_120", "120 fps", time::FrameRate::rate120(),
         FrameRateCategory::HighFrameRate},
    };

    return std::span<const FrameRatePreset>(kPresets);
}

const FrameRatePreset *findFrameRatePreset(std::string_view id) noexcept
{
    for (const FrameRatePreset &preset : frameRatePresets())
    {
        if (preset.id == id)
        {
            return &preset;
        }
    }

    return nullptr;
}

const FrameRatePreset *
findFrameRatePreset(const time::FrameRate &rate) noexcept
{
    for (const FrameRatePreset &preset : frameRatePresets())
    {
        if (preset.rate == rate)
        {
            return &preset;
        }
    }

    return nullptr;
}

std::string exactFrameRateLabel(const time::FrameRate &rate)
{
    if (!rate.isValid())
    {
        return "invalid fps";
    }

    const types::Rational &value = rate.framesPerSecond();

    if (value.denominator() == 1)
    {
        return std::to_string(value.numerator()) + " fps";
    }

    return std::to_string(value.numerator()) + "/" +
           std::to_string(value.denominator()) + " fps";
}

std::string frameRateDisplayLabel(const time::FrameRate &rate)
{
    const FrameRatePreset *preset = findFrameRatePreset(rate);

    if (preset != nullptr)
    {
        return std::string(preset->displayName);
    }

    return exactFrameRateLabel(rate);
}

std::span<const ResolutionPreset> resolutionPresets() noexcept
{
    static const ResolutionPreset kPresets[] = {
        {"landscape_640x360", "640 x 360", VideoResolution::sd640x360(),
         ResolutionOrientation::Landscape},
        {"landscape_1280x720", "1280 x 720", VideoResolution::hd720p(),
         ResolutionOrientation::Landscape},
        {"landscape_1920x1080", "1920 x 1080", VideoResolution::fhd1080p(),
         ResolutionOrientation::Landscape},
        {"landscape_2560x1440", "2560 x 1440", VideoResolution::qhd1440p(),
         ResolutionOrientation::Landscape},
        {"landscape_3840x2160", "3840 x 2160", VideoResolution::uhd2160p(),
         ResolutionOrientation::Landscape},
        {"portrait_360x640", "360 x 640",
         VideoResolution::portrait360x640(),
         ResolutionOrientation::Portrait},
        {"portrait_720x1280", "720 x 1280",
         VideoResolution::portrait720x1280(),
         ResolutionOrientation::Portrait},
        {"portrait_1080x1920", "1080 x 1920",
         VideoResolution::portrait1080x1920(),
         ResolutionOrientation::Portrait},
        {"square_720x720", "720 x 720", VideoResolution::square720(),
         ResolutionOrientation::Square},
        {"square_1080x1080", "1080 x 1080", VideoResolution::square1080(),
         ResolutionOrientation::Square},
        {"square_1440x1440", "1440 x 1440", VideoResolution::square1440(),
         ResolutionOrientation::Square},
    };

    return std::span<const ResolutionPreset>(kPresets);
}

const ResolutionPreset *findResolutionPreset(std::string_view id) noexcept
{
    for (const ResolutionPreset &preset : resolutionPresets())
    {
        if (preset.id == id)
        {
            return &preset;
        }
    }

    return nullptr;
}

std::span<const VideoProfile> videoProfiles() noexcept
{
    static const VideoProfile kProfiles[] = {
        {"hd_1080p_30_bt709", "Full HD 1080p30 (BT.709)",
         makeFormat(VideoResolution::fhd1080p(), time::FrameRate::rate30(),
                    Colorimetry::Bt709),
         ProfileUsage::General},
        {"hd_1080p_25_bt709", "Full HD 1080p25 (BT.709)",
         makeFormat(VideoResolution::fhd1080p(), time::FrameRate::pal25(),
                    Colorimetry::Bt709),
         ProfileUsage::Broadcast},
        {"hd_1080p_24_bt709", "Full HD 1080p24 (BT.709)",
         makeFormat(VideoResolution::fhd1080p(), time::FrameRate::film24(),
                    Colorimetry::Bt709),
         ProfileUsage::Cinema},
        {"hd_1080p_23_976_bt709", "Full HD 1080p23.976 (BT.709)",
         makeFormat(VideoResolution::fhd1080p(),
                    time::FrameRate::film23_976(), Colorimetry::Bt709),
         ProfileUsage::Cinema},
        {"hd_720p_60_bt709", "HD 720p60 (BT.709)",
         makeFormat(VideoResolution::hd720p(), time::FrameRate::rate60(),
                    Colorimetry::Bt709),
         ProfileUsage::General},
        {"uhd_2160p_60_bt2020", "UHD 2160p60 (BT.2020)",
         makeFormat(VideoResolution::uhd2160p(), time::FrameRate::rate60(),
                    Colorimetry::Bt2020),
         ProfileUsage::Uhd},
        {"uhd_2160p_60_bt2100_pq", "UHD 2160p60 (BT.2100 PQ)",
         makeFormat(VideoResolution::uhd2160p(), time::FrameRate::rate60(),
                    Colorimetry::Bt2100Pq),
         ProfileUsage::Uhd},
        {"dci_2k_24_bt709", "DCI 2K 24 (BT.709)",
         makeFormat(VideoResolution::dci2k(), time::FrameRate::film24(),
                    Colorimetry::Bt709),
         ProfileUsage::Cinema},
        {"vertical_1080x1920_60", "Vertical 1080 x 1920 60",
         makeFormat(VideoResolution::portrait1080x1920(),
                    time::FrameRate::rate60(), Colorimetry::Unspecified),
         ProfileUsage::Vertical},
        {"square_1080x1080_30", "Square 1080 x 1080 30",
         makeFormat(VideoResolution::square1080(),
                    time::FrameRate::rate30(), Colorimetry::Unspecified),
         ProfileUsage::Square},
    };

    return std::span<const VideoProfile>(kProfiles);
}

const VideoProfile *findVideoProfile(std::string_view id) noexcept
{
    for (const VideoProfile &profile : videoProfiles())
    {
        if (profile.id == id)
        {
            return &profile;
        }
    }

    return nullptr;
}

} // namespace keymist::core::video
