#pragma once

namespace keymist::app::logging
{

// Routes Qt messages through the central Keymist logger. Installing the handler
// replaces Qt's default message output; the previous handler is restored by
// uninstallQtMessageHandler().
void installQtMessageHandler() noexcept;
void uninstallQtMessageHandler() noexcept;

} // namespace keymist::app::logging
