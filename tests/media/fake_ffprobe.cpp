// A deterministic stand-in for the external ffprobe executable.
//
// The real ffprobe is not installed in every build or CI environment, so the
// process-level tests run this small program instead. Its behaviour is selected
// by the first line of the file passed after "-i", which lets a test choose a
// valid, malformed, corrupt, timing-out, or crashing backend without any
// network, clock, or environment dependence.
//
// The program is intentionally not a media tool: it never reads media payloads
// and it emits only fixed JSON. It exists to exercise the argument vector, the
// UTF-8 path round-trip, output bounds, exit codes, and termination handling in
// keymist::media::probe::detail::runProcess and FfprobeBackend.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <csignal>
#endif

namespace
{

std::string escapeJson(std::string_view text)
{
    std::string result;
    result.reserve(text.size());

    for (const char value : text)
    {
        switch (value)
        {
        case '"':
            result.append("\\\"");
            break;
        case '\\':
            result.append("\\\\");
            break;
        case '\n':
            result.append("\\n");
            break;
        case '\r':
            result.append("\\r");
            break;
        case '\t':
            result.append("\\t");
            break;
        default:
            result.push_back(value);
            break;
        }
    }

    return result;
}

std::string readFirstLine(const std::filesystem::path &path)
{
    std::ifstream stream(path, std::ios::binary);

    if (!stream)
    {
        return {};
    }

    std::string line;
    std::getline(stream, line);

    while (!line.empty() &&
           (line.back() == '\r' || line.back() == '\n' || line.back() == ' '))
    {
        line.pop_back();
    }

    return line;
}

std::string videoJson(const std::string &filename)
{
    std::ostringstream out;
    out << R"json({
  "streams": [
    {
      "index": 0,
      "codec_name": "h264",
      "codec_long_name": "H.264 / AVC / MPEG-4 AVC / MPEG-4 part 10",
      "codec_type": "video",
      "width": 1920,
      "height": 1080,
      "pix_fmt": "yuv420p",
      "r_frame_rate": "30000/1001",
      "avg_frame_rate": "30000/1001",
      "time_base": "1/1000",
      "duration": "2.002000",
      "bit_rate": "4000000",
      "field_order": "progressive",
      "sample_aspect_ratio": "1:1",
      "nb_frames": "60",
      "tags": { "language": "eng" }
    }
  ],
  "format": {
    "filename": ")json"
        << escapeJson(filename) << R"json(",
    "format_name": "mov,mp4,m4a,3gp,3g2,mj2",
    "format_long_name": "QuickTime / MOV",
    "duration": "2.002000",
    "size": "54321",
    "bit_rate": "4000000"
  }
})json";

    return out.str();
}

std::string multiAudioJson(const std::string &filename)
{
    std::ostringstream out;
    out << R"json({
  "streams": [
    {
      "index": 0,
      "codec_name": "aac",
      "codec_type": "audio",
      "sample_rate": "48000",
      "channels": 2,
      "channel_layout": "stereo",
      "time_base": "1/48000",
      "duration": "1.000000",
      "tags": { "language": "eng" }
    },
    {
      "index": 1,
      "codec_name": "ac3",
      "codec_type": "audio",
      "sample_rate": "48000",
      "channels": 6,
      "channel_layout": "5.1",
      "time_base": "1/48000",
      "duration": "1.000000",
      "tags": { "language": "deu" }
    }
  ],
  "format": {
    "filename": ")json"
        << escapeJson(filename) << R"json(",
    "format_name": "matroska,webm",
    "format_long_name": "Matroska / WebM",
    "duration": "1.000000",
    "size": "1234"
  }
})json";

    return out.str();
}

void crash()
{
#ifdef _WIN32
    ::RaiseException(0xC0000005u, 0, 0, nullptr);
#else
    std::raise(SIGSEGV);
#endif
}

int run(const std::vector<std::string> &arguments,
        const std::filesystem::path &sourcePath)
{
    for (const std::string &argument : arguments)
    {
        if (argument == "-version")
        {
            std::cout << "ffprobe version 6.0-fake Copyright (c) test fixture\n";
            return 0;
        }
    }

    std::string pathArgument;

    for (std::size_t index = 0; index + 1 < arguments.size(); ++index)
    {
        if (arguments[index] == "-i")
        {
            pathArgument = arguments[index + 1];
            break;
        }
    }

    const std::string behaviour = readFirstLine(sourcePath);

    if (behaviour == "FAKE:timeout")
    {
        // The service is expected to terminate the child long before this
        // finishes. The sleep also gives cancellation a stable target.
        std::this_thread::sleep_for(std::chrono::seconds(30));
        std::cout << videoJson(pathArgument);
        return 0;
    }

    if (behaviour == "FAKE:crash")
    {
        crash();
        return 9;
    }

    if (behaviour == "FAKE:corrupt")
    {
        std::cerr << pathArgument
                  << ": Invalid data found when processing input\n";
        return 1;
    }

    if (behaviour == "FAKE:permission")
    {
        std::cerr << pathArgument << ": Permission denied\n";
        return 1;
    }

    if (behaviour == "FAKE:truncated")
    {
        std::cerr << pathArgument << ": partial file\n";
        return 1;
    }

    if (behaviour == "FAKE:unsupported")
    {
        std::cerr << "Unsupported format\n";
        return 1;
    }

    if (behaviour == "FAKE:generic")
    {
        std::cerr << "Unknown error occurred\n";
        return 2;
    }

    if (behaviour == "FAKE:empty")
    {
        return 0;
    }

    if (behaviour == "FAKE:malformed")
    {
        std::cout << "{\"streams\": [}";
        return 0;
    }

    if (behaviour == "FAKE:nostreams")
    {
        std::cout << "{\"streams\": [], \"format\": {\"format_name\": \"mp4\", "
                     "\"format_long_name\": \"MP4\"}}";
        return 0;
    }

    if (behaviour == "FAKE:image")
    {
        std::cout << R"json({"streams":[{"index":0,"codec_name":"png","codec_type":"video","width":64,"height":48,"pix_fmt":"rgba","r_frame_rate":"25/1","avg_frame_rate":"25/1","time_base":"1/25","nb_frames":"1"}],"format":{"format_name":"png_pipe","format_long_name":"Piped PNG","size":"100"}})json";
        return 0;
    }

    if (behaviour == "FAKE:multiaudio")
    {
        std::cout << multiAudioJson(pathArgument);
        return 0;
    }

    std::cout << videoJson(pathArgument);
    return 0;
}

} // namespace

#ifdef _WIN32

int wmain(int argc, wchar_t **argv)
{
    std::vector<std::string> arguments;
    std::vector<std::wstring> wideArguments;

    for (int index = 1; index < argc; ++index)
    {
        const int length = ::WideCharToMultiByte(CP_UTF8, 0, argv[index], -1,
                                                 nullptr, 0, nullptr, nullptr);

        if (length <= 0)
        {
            return 1;
        }

        std::string value(static_cast<std::size_t>(length - 1), '\0');
        ::WideCharToMultiByte(CP_UTF8, 0, argv[index], -1, value.data(), length,
                              nullptr, nullptr);
        arguments.push_back(std::move(value));
        wideArguments.emplace_back(argv[index]);
    }

    std::filesystem::path sourcePath;

    for (std::size_t index = 0; index + 1 < wideArguments.size(); ++index)
    {
        if (wideArguments[index] == L"-i")
        {
            sourcePath = std::filesystem::path(wideArguments[index + 1]);
            break;
        }
    }

    return run(arguments, sourcePath);
}

#else

int main(int argc, char **argv)
{
    std::vector<std::string> arguments;

    for (int index = 1; index < argc; ++index)
    {
        arguments.emplace_back(argv[index]);
    }

    std::filesystem::path sourcePath;

    for (std::size_t index = 0; index + 1 < arguments.size(); ++index)
    {
        if (arguments[index] == "-i")
        {
            sourcePath = arguments[index + 1];
            break;
        }
    }

    return run(arguments, sourcePath);
}

#endif
