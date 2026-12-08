#pragma once

#include <chrono>
#include <cstddef>
#include <string_view>

namespace keymist::media::probe
{

// Basic probing inspects container and stream headers only. Extended probing
// asks for additional container-level information (chapters, programs) but
// still never decodes frames or samples.
enum class ProbeDepth : int
{
    Basic = 0,
    Extended = 1,
};

constexpr bool isKnownProbeDepth(ProbeDepth depth) noexcept
{
    return depth == ProbeDepth::Basic || depth == ProbeDepth::Extended;
}

constexpr std::string_view toString(ProbeDepth depth) noexcept
{
    switch (depth)
    {
    case ProbeDepth::Basic:
        return "Basic";
    case ProbeDepth::Extended:
        return "Extended";
    }

    return "UnknownProbeDepth";
}

// Per-file probe limits. Defaults are intentionally modest so a malformed file
// or a misbehaving backend cannot consume unbounded time or memory.
struct ProbeOptions
{
    ProbeDepth depth = ProbeDepth::Basic;

    // Per-file wall-clock timeout. The external backend terminates the child
    // process when it expires. A custom in-process backend must honour the
    // timeout itself; the service cannot forcibly stop arbitrary C++ code.
    std::chrono::milliseconds timeout{5000};

    // Maximum accepted standard-output payload. Larger output is treated as a
    // bounded-output failure rather than being retained.
    std::size_t maxOutputBytes = 8u * 1024u * 1024u;

    // Maximum number of streams normalized from one source.
    std::size_t maxStreams = 256;

    // Maximum JSON nesting accepted from the backend.
    std::size_t maxJsonDepth = 32;

    // Set to false to bypass the service cache for this request.
    bool useCache = true;
};

[[nodiscard]] constexpr bool isValidProbeOptions(
    const ProbeOptions &options) noexcept
{
    return isKnownProbeDepth(options.depth) && options.timeout.count() > 0 &&
           options.maxOutputBytes >= 1024u && options.maxOutputBytes <=
               (256u * 1024u * 1024u) &&
           options.maxStreams > 0 && options.maxStreams <= 4096u &&
           options.maxJsonDepth >= 4 && options.maxJsonDepth <= 64;
}

} // namespace keymist::media::probe
