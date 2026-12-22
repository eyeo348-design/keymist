#include "keymist/core/errors/Error.h"

#include <string>
#include <utility>

namespace keymist::core::errors
{

Error::Error(ErrorCode code, ErrorCategory category, ErrorSeverity severity,
             std::string message, std::source_location location)
    : code_(code), category_(category), severity_(severity),
      message_(std::move(message)), location_(location)
{
}

Error Error::withDetail(std::string detail) const
{
    if (detail.empty())
    {
        return *this;
    }

    Error copy = *this;
    copy.detail_ = std::move(detail);
    return copy;
}

Error Error::withModule(std::string_view module) const
{
    // The first producer knows where the root cause lives, so never overwrite
    // a module that is already set.
    if (module.empty() || !module_.empty())
    {
        return *this;
    }

    Error copy = *this;
    copy.module_.assign(module);
    return copy;
}

Error Error::withContext(std::string_view context) const
{
    if (context.empty())
    {
        return *this;
    }

    Error copy = *this;

    if (!copy.context_.empty())
    {
        copy.context_.append("; ");
    }

    copy.context_.append(context);
    return copy;
}

std::string Error::format() const
{
    std::string result;
    result.reserve(128 + message_.size() + detail_.size() + module_.size() +
                   context_.size());

    result.push_back('[');
    result.append(toString(category_));
    result.push_back('/');
    result.append(toString(code_));
    result.append("] severity=");
    result.append(toString(severity_));
    result.push_back(' ');
    result.append(message_.empty() ? std::string_view("(no message)")
                                   : std::string_view(message_));

    if (!detail_.empty())
    {
        result.append(" | detail: ");
        result.append(detail_);
    }

    if (!module_.empty())
    {
        result.append(" | module: ");
        result.append(module_);
    }

    if (!context_.empty())
    {
        result.append(" | context: ");
        result.append(context_);
    }

    const std::string_view file = location_.file_name();

    if (!file.empty() && location_.line() != 0)
    {
        result.append(" | at ");
        result.append(file);
        result.push_back(':');
        result.append(std::to_string(location_.line()));

        const std::string_view function = location_.function_name();

        if (!function.empty())
        {
            result.append(" in ");
            result.append(function);
        }
    }

    return result;
}

Error makeError(ErrorCode code, std::string message,
                std::source_location location)
{
    return Error(code, defaultCategoryFor(code), defaultSeverityFor(code),
                 std::move(message), location);
}

Error makeError(ErrorCode code, ErrorCategory category, std::string message,
                std::source_location location)
{
    return Error(code, category, defaultSeverityFor(code), std::move(message),
                 location);
}

Error makeError(ErrorCode code, ErrorCategory category, ErrorSeverity severity,
                std::string message, std::source_location location)
{
    return Error(code, category, severity, std::move(message), location);
}

ErrorCategory defaultCategoryFor(ErrorCode code) noexcept
{
    switch (code)
    {
    case ErrorCode::FileNotFound:
    case ErrorCode::FileAccessDenied:
    case ErrorCode::FileReadFailed:
    case ErrorCode::FileWriteFailed:
        return ErrorCategory::FileSystem;
    case ErrorCode::InvalidProject:
    case ErrorCode::ProjectFileInvalid:
    case ErrorCode::ProjectFileUnsupportedVersion:
    case ErrorCode::ProjectFileTooLarge:
    case ErrorCode::ProjectFileResourceLimit:
        return ErrorCategory::Project;
    case ErrorCode::UnsupportedMediaFormat:
    case ErrorCode::MediaProbeBackendUnavailable:
    case ErrorCode::MediaProbeBackendFailure:
    case ErrorCode::MediaProbeTimeout:
    case ErrorCode::MediaProbeInvalidOutput:
    case ErrorCode::MediaProbeMissingMetadata:
    case ErrorCode::MediaProbeResourceExhausted:
    case ErrorCode::MediaProbeCorruptMedia:
    case ErrorCode::MediaProbeNoStreams:
        return ErrorCategory::Media;
    case ErrorCode::CommandNotFound:
    case ErrorCode::CommandAlreadyRegistered:
    case ErrorCode::CommandInvalidContext:
    case ErrorCode::CommandUnavailable:
    case ErrorCode::CommandShortcutConflict:
    case ErrorCode::CommandRegistryClosed:
        return ErrorCategory::Command;
    case ErrorCode::InternalFailure:
        return ErrorCategory::Internal;
    case ErrorCode::GeneralUnknown:
    case ErrorCode::InvalidArgument:
    case ErrorCode::OperationCancelled:
    case ErrorCode::ResourceUnavailable:
        return ErrorCategory::General;
    }

    return ErrorCategory::General;
}

ErrorSeverity defaultSeverityFor(ErrorCode code) noexcept
{
    switch (code)
    {
    case ErrorCode::OperationCancelled:
        return ErrorSeverity::Cancelled;
    case ErrorCode::InternalFailure:
        return ErrorSeverity::Internal;
    case ErrorCode::GeneralUnknown:
        // An unidentified failure is treated conservatively: the caller should
        // not assume the operation can continue safely.
        return ErrorSeverity::Unrecoverable;
    case ErrorCode::InvalidArgument:
    case ErrorCode::ResourceUnavailable:
    case ErrorCode::FileNotFound:
    case ErrorCode::FileAccessDenied:
    case ErrorCode::FileReadFailed:
    case ErrorCode::FileWriteFailed:
    case ErrorCode::InvalidProject:
    case ErrorCode::ProjectFileInvalid:
    case ErrorCode::ProjectFileUnsupportedVersion:
    case ErrorCode::ProjectFileTooLarge:
    case ErrorCode::ProjectFileResourceLimit:
    case ErrorCode::UnsupportedMediaFormat:
    case ErrorCode::MediaProbeBackendUnavailable:
    case ErrorCode::MediaProbeBackendFailure:
    case ErrorCode::MediaProbeTimeout:
    case ErrorCode::MediaProbeInvalidOutput:
    case ErrorCode::MediaProbeMissingMetadata:
    case ErrorCode::MediaProbeResourceExhausted:
    case ErrorCode::MediaProbeCorruptMedia:
    case ErrorCode::MediaProbeNoStreams:
    case ErrorCode::CommandNotFound:
    case ErrorCode::CommandAlreadyRegistered:
    case ErrorCode::CommandInvalidContext:
    case ErrorCode::CommandUnavailable:
    case ErrorCode::CommandShortcutConflict:
    case ErrorCode::CommandRegistryClosed:
        return ErrorSeverity::Recoverable;
    }

    return ErrorSeverity::Recoverable;
}

} // namespace keymist::core::errors
