#pragma once

#include "keymist/core/logging/LogRecord.h"

#include <string>

namespace keymist::core::logging::detail
{

// Console output is intentionally shorter: it keeps the source file and line
// but omits the function name and thread id.
void formatConsole(const LogRecord &record, bool colors, std::string &out);

// File output includes the thread id and function name for later diagnosis.
void formatFile(const LogRecord &record, std::string &out);

} // namespace keymist::core::logging::detail
