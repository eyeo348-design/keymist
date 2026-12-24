#pragma once

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/project/ProjectValidation.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::application::detail
{

// Application-service errors use the shared error system and the module name
// "application". Root-cause codes from project, project_io, and media are
// preserved when those errors cross this boundary.
inline core::errors::Error applicationError(core::errors::ErrorCode code,
                                            std::string message,
                                            std::string detail = {})
{
    core::errors::Error error =
        core::errors::makeError(code, std::move(message));

    if (!detail.empty())
    {
        error = error.withDetail(std::move(detail));
    }

    return error.withModule("application");
}

inline std::string
validationFailureDetail(const project::ValidationReport &report)
{
    std::string detail;
    std::size_t total = 0;
    std::size_t included = 0;

    for (const project::ValidationIssue &issue : report.issues())
    {
        if (issue.severity == project::ValidationSeverity::Warning)
        {
            continue;
        }

        ++total;

        if (included == 3)
        {
            continue;
        }

        if (!detail.empty())
        {
            detail.append("; ");
        }

        detail.append(project::toString(issue.severity));
        detail.push_back(' ');
        detail.append(project::toString(issue.code));

        if (!issue.message.empty())
        {
            detail.append(": ");
            detail.append(issue.message);
        }

        if (!issue.objectId.empty())
        {
            detail.append(" [object ");
            detail.append(issue.objectId);
            detail.push_back(']');
        }

        if (!issue.context.empty())
        {
            detail.append(" (");
            detail.append(issue.context);
            detail.push_back(')');
        }

        ++included;
    }

    if (total > included)
    {
        detail.append("; and ");
        detail.append(std::to_string(total - included));
        detail.append(" more validation errors");
    }

    if (detail.empty())
    {
        detail = "project validation reported errors";
    }

    return detail;
}

inline core::errors::Error
validationError(const project::ValidationReport &report, std::string message)
{
    return applicationError(core::errors::ErrorCode::InvalidProject,
                            std::move(message),
                            validationFailureDetail(report));
}

} // namespace keymist::application::detail
