#include "application/ApplicationPaths.h"

#include <QStandardPaths>
#include <QString>

namespace keymist
{

namespace
{

std::filesystem::path toPath(const QString &value)
{
#if defined(_WIN32)
    return std::filesystem::path(value.toStdWString());
#else
    return std::filesystem::path(value.toStdString());
#endif
}

} // namespace

ApplicationPaths resolveApplicationPaths()
{
    ApplicationPaths paths;

    paths.dataDirectory = toPath(
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    paths.configDirectory = toPath(
        QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation));
    paths.cacheDirectory = toPath(
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation));

    if (!paths.dataDirectory.empty())
    {
        paths.logsDirectory = paths.dataDirectory / "logs";
    }

    return paths;
}

} // namespace keymist
