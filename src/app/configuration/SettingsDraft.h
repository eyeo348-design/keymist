#pragma once

// Compatibility include for callers that still use the original
// "configuration/SettingsDraft.h" path. The editable settings model itself is
// Qt-free and lives in keymist_application so it can be shared by non-Qt
// workflows and tested without a storage backend.

#include "keymist/application/SettingsDraft.h"

namespace keymist::configuration
{

using application::SettingsDraft;

} // namespace keymist::configuration
