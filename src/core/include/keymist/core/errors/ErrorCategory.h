#pragma once

#include <string_view>

namespace keymist::core::errors
{

// Broad classification of where an error originated. Categories are for
// grouping, routing, and presentation; they are not separate error-handling
// implementations. The set is intentionally small and can grow when a module
// starts producing errors of its own.
enum class ErrorCategory : int
{
    // Uncategorized or shared failure that does not belong to a specific
    // module.
    General = 0,

    // Foundations shared by all modules: invalid arguments, cancellation,
    // unavailable resources, and other core utilities.
    Core = 1,

    // Files, directories, streams, permissions, and other file-system work.
    FileSystem = 2,

    // Project model, loading, saving, and project-file validation.
    Project = 3,

    // Media probing, decoding, encoding, and format support.
    Media = 4,

    // Audio decoding, mixing, routing, and playback.
    Audio = 5,

    // Timeline model and editing operations.
    Timeline = 6,

    // Effect definitions and processing.
    Effects = 7,

    // User-interface layer and presentation-specific failures.
    UI = 8,

    // Application settings and configuration loading.
    Configuration = 9,

    // Command registration, lookup, validation, and execution.
    Command = 11,

    // Broken invariants and unexpected internal failures.
    Internal = 10,
};

// Stable, human-readable name used in logs and diagnostics. It is not a
// user-facing, localized string.
constexpr std::string_view toString(ErrorCategory category) noexcept
{
    switch (category)
    {
    case ErrorCategory::General:
        return "General";
    case ErrorCategory::Core:
        return "Core";
    case ErrorCategory::FileSystem:
        return "FileSystem";
    case ErrorCategory::Project:
        return "Project";
    case ErrorCategory::Media:
        return "Media";
    case ErrorCategory::Audio:
        return "Audio";
    case ErrorCategory::Timeline:
        return "Timeline";
    case ErrorCategory::Effects:
        return "Effects";
    case ErrorCategory::UI:
        return "UI";
    case ErrorCategory::Configuration:
        return "Configuration";
    case ErrorCategory::Command:
        return "Command";
    case ErrorCategory::Internal:
        return "Internal";
    }

    return "UnknownErrorCategory";
}

constexpr bool isKnownErrorCategory(ErrorCategory category) noexcept
{
    switch (category)
    {
    case ErrorCategory::General:
    case ErrorCategory::Core:
    case ErrorCategory::FileSystem:
    case ErrorCategory::Project:
    case ErrorCategory::Media:
    case ErrorCategory::Audio:
    case ErrorCategory::Timeline:
    case ErrorCategory::Effects:
    case ErrorCategory::UI:
    case ErrorCategory::Configuration:
    case ErrorCategory::Command:
    case ErrorCategory::Internal:
        return true;
    }

    return false;
}

} // namespace keymist::core::errors
