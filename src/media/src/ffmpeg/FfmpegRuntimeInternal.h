#pragma once

// Internal per-thread capture of the first FFmpeg error log emitted during a
// probe. This is used only to enrich diagnostics and distinguish a truncated
// container from generic corrupt data; it is never exposed publicly.

#include <string>

namespace keymist::media::ffmpeg::detail
{

// Clears the calling thread's captured error log.
void resetLastErrorLog() noexcept;

// Returns the first error-level FFmpeg log captured on this thread, already
// sanitized, or an empty string when none was captured.
[[nodiscard]] std::string lastErrorLog();

} // namespace keymist::media::ffmpeg::detail
