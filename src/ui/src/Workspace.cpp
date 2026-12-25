#include "keymist/ui/Workspace.h"

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorCategory.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/errors/ErrorHandler.h"
#include "keymist/core/errors/Result.h"
#include "keymist/ui/Icons.h"

#include <QCoreApplication>
#include <QDockWidget>
#include <QIcon>
#include <QLabel>
#include <QList>
#include <QMainWindow>
#include <QSizePolicy>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <exception>
#include <string>
#include <utility>

namespace
{

namespace core = keymist::core;

using keymist::ui::IconName;
using keymist::ui::WorkspaceArea;
using keymist::ui::WorkspacePanelDescriptor;

QString translatePanel(const std::string &text)
{
    return QCoreApplication::translate("WorkspacePanels", text.c_str());
}

Qt::DockWidgetArea toDockArea(WorkspaceArea area) noexcept
{
    switch (area)
    {
    case WorkspaceArea::Left:
        return Qt::LeftDockWidgetArea;
    case WorkspaceArea::Right:
        return Qt::RightDockWidgetArea;
    case WorkspaceArea::Bottom:
        return Qt::BottomDockWidgetArea;
    case WorkspaceArea::Center:
        return Qt::NoDockWidgetArea;
    }

    return Qt::LeftDockWidgetArea;
}

core::errors::Result<void> workspaceError(std::string message,
                                          std::string detail = {})
{
    auto error = core::errors::makeError(
                     core::errors::ErrorCode::InvalidArgument,
                     core::errors::ErrorCategory::UI, std::move(message))
                     .withModule("ui");

    if (!detail.empty())
    {
        error = error.withDetail(std::move(detail));
    }

    return core::errors::Result<void>::failure(std::move(error));
}

// Lightweight default panel content. Real panels replace this widget through
// WorkspacePanelDescriptor::factory without changing docking or persistence.
class PlaceholderPanel final : public QWidget
{
public:
    PlaceholderPanel(const QIcon &panelIcon, const QString &title,
                     const QString &description, QWidget *parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("workspacePlaceholderPanel"));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 16, 16, 16);
        layout->setSpacing(8);
        layout->setAlignment(Qt::AlignCenter);

        auto *iconLabel = new QLabel(this);
        iconLabel->setObjectName(QStringLiteral("panelIcon"));
        iconLabel->setAlignment(Qt::AlignCenter);
        iconLabel->setPixmap(panelIcon.pixmap(QSize(32, 32)));
        iconLabel->setAccessibleName(QString());
        iconLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

        titleLabel_ = new QLabel(this);
        titleLabel_->setObjectName(QStringLiteral("panelTitle"));
        titleLabel_->setAlignment(Qt::AlignCenter);
        titleLabel_->setWordWrap(true);
        titleLabel_->setTextFormat(Qt::PlainText);

        descriptionLabel_ = new QLabel(this);
        descriptionLabel_->setObjectName(QStringLiteral("panelDescription"));
        descriptionLabel_->setAlignment(Qt::AlignCenter);
        descriptionLabel_->setWordWrap(true);
        descriptionLabel_->setTextFormat(Qt::PlainText);
        descriptionLabel_->setMaximumWidth(380);

        layout->addStretch(1);
        layout->addWidget(iconLabel, 0, Qt::AlignCenter);
        layout->addWidget(titleLabel_, 0, Qt::AlignCenter);
        layout->addWidget(descriptionLabel_, 0, Qt::AlignCenter);
        layout->addStretch(1);

        setContent(title, description);
    }

    void setContent(const QString &title, const QString &description)
    {
        titleLabel_->setText(title);
        descriptionLabel_->setText(description);
        setAccessibleName(title);
        setAccessibleDescription(description);
    }

private:
    QLabel *titleLabel_ = nullptr;
    QLabel *descriptionLabel_ = nullptr;
};

QIcon panelIconFor(const std::string &name)
{
    return keymist::ui::iconFromName(name);
}

WorkspacePanelDescriptor makePanel(std::string id, std::string title,
                                   std::string description, std::string icon,
                                   WorkspaceArea area, QSize initialSize,
                                   QSize minimumSize)
{
    WorkspacePanelDescriptor descriptor;
    descriptor.id = std::move(id);
    descriptor.title = std::move(title);
    descriptor.description = std::move(description);
    descriptor.icon = std::move(icon);
    descriptor.area = area;
    descriptor.initialSize = initialSize;
    descriptor.minimumSize = minimumSize;
    descriptor.visibleByDefault = true;
    return descriptor;
}

} // namespace

namespace keymist::ui
{

Workspace::Workspace(QMainWindow &window, QObject *parent)
    : QObject(parent), window_(&window)
{
}

Workspace::~Workspace() = default;

Workspace::PanelRecord *
Workspace::findRecord(const std::string &id) noexcept
{
    const auto match = std::find_if(
        panels_.begin(), panels_.end(), [&id](const PanelRecord &record) {
            return record.descriptor.id == id;
        });
    return match == panels_.end() ? nullptr : &*match;
}

const Workspace::PanelRecord *
Workspace::findRecord(const std::string &id) const noexcept
{
    const auto match = std::find_if(
        panels_.begin(), panels_.end(), [&id](const PanelRecord &record) {
            return record.descriptor.id == id;
        });
    return match == panels_.end() ? nullptr : &*match;
}

QWidget *Workspace::createPanelContent(const WorkspacePanelDescriptor &descriptor,
                                       const QString &title,
                                       const QString &description,
                                       QWidget *parent) const
{
    if (descriptor.factory)
    {
        return descriptor.factory(parent);
    }

    return new PlaceholderPanel(panelIconFor(descriptor.icon), title, description,
                                parent);
}

core::errors::Result<void>
Workspace::registerPanel(WorkspacePanelDescriptor descriptor,
                         bool replaceExisting)
{
    if (descriptor.id.empty())
    {
        return workspaceError("A workspace panel must have an identifier");
    }

    if (descriptor.title.empty())
    {
        return workspaceError("A workspace panel must have a title",
                              descriptor.id);
    }

    PanelRecord *existing = findRecord(descriptor.id);

    if (existing != nullptr && !replaceExisting)
    {
        return workspaceError("A workspace panel with this identifier is "
                              "already registered",
                              descriptor.id);
    }

    if (descriptor.area == WorkspaceArea::Center)
    {
        const bool otherCenterExists = std::any_of(
            panels_.begin(), panels_.end(), [&descriptor](const PanelRecord &record) {
                return record.descriptor.id != descriptor.id &&
                       record.descriptor.area == WorkspaceArea::Center;
            });

        if (otherCenterExists)
        {
            return workspaceError(
                "The workspace already has a central panel",
                descriptor.id);
        }
    }

    const QString title = translatePanel(descriptor.title);
    const QString description = translatePanel(descriptor.description);
    QDockWidget *newDock = nullptr;
    QWidget *newWidget = nullptr;

    try
    {
        if (descriptor.area == WorkspaceArea::Center)
        {
            newWidget = createPanelContent(descriptor, title, description,
                                           window_);
            if (newWidget == nullptr)
            {
                return workspaceError(
                    "The workspace panel factory returned no widget",
                    descriptor.id);
            }

            if (descriptor.minimumSize.isValid())
            {
                newWidget->setMinimumSize(descriptor.minimumSize);
            }
        }
        else
        {
            newDock = new QDockWidget(title, window_);
            newDock->setObjectName(
                QStringLiteral("dock_%1").arg(QString::fromStdString(descriptor.id)));
            newDock->setAccessibleName(title);
            newDock->setWindowIcon(panelIconFor(descriptor.icon));
            newDock->setFeatures(QDockWidget::DockWidgetClosable |
                                 QDockWidget::DockWidgetMovable |
                                 QDockWidget::DockWidgetFloatable);
            newDock->setAllowedAreas(Qt::AllDockWidgetAreas);

            const QString panelId = QString::fromStdString(descriptor.id);
            connect(newDock, &QDockWidget::visibilityChanged, this,
                    [this, panelId](bool visible) {
                        emit panelVisibilityChanged(panelId, visible);
                    });

            if (descriptor.minimumSize.isValid())
            {
                newDock->setMinimumSize(descriptor.minimumSize);
            }

            newWidget = createPanelContent(descriptor, title, description,
                                           newDock);
            if (newWidget == nullptr)
            {
                delete newDock;
                return workspaceError(
                    "The workspace panel factory returned no widget",
                    descriptor.id);
            }

            newDock->setWidget(newWidget);
        }
    }
    catch (...)
    {
        delete newWidget;
        delete newDock;
        return core::errors::Result<void>::failure(
            core::errors::fromException(std::current_exception()).withModule("ui"));
    }

    // Commit point: once the new widget exists, replace or append the record.
    PanelRecord record;
    record.descriptor = std::move(descriptor);
    record.dock = newDock;
    record.widget = newWidget;

    if (existing != nullptr)
    {
        if (existing->dock != nullptr)
        {
            window_->removeDockWidget(existing->dock);
            delete existing->dock;
        }
        else if (window_->centralWidget() == existing->widget)
        {
            delete window_->takeCentralWidget();
        }

        *existing = std::move(record);
    }
    else
    {
        panels_.push_back(std::move(record));
    }

    PanelRecord &stored =
        existing != nullptr ? *existing : panels_.back();

    if (stored.dock != nullptr)
    {
        window_->addDockWidget(toDockArea(stored.descriptor.area), stored.dock);
        stored.dock->setVisible(stored.descriptor.visibleByDefault);
    }
    else
    {
        window_->setCentralWidget(stored.widget);
        window_->centralWidget()->show();
    }

    applyDefaultSizes();
    return core::errors::Result<void>::success();
}

core::errors::Result<void> Workspace::registerDefaultPanels()
{
    const std::vector<WorkspacePanelDescriptor> defaults = {
        makePanel(
            "media_library",
            QT_TRANSLATE_NOOP("WorkspacePanels", "Media Library"),
            QT_TRANSLATE_NOOP(
                "WorkspacePanels",
                "Import and organize video, audio, and image assets. Media "
                "bins and clip metadata will appear here."),
            "media-library", WorkspaceArea::Left, QSize(280, 220),
            QSize(180, 120)),
        makePanel(
            "preview_monitor",
            QT_TRANSLATE_NOOP("WorkspacePanels", "Preview Monitor"),
            QT_TRANSLATE_NOOP(
                "WorkspacePanels",
                "Preview the current sequence and monitor playback output."),
            "preview-monitor", WorkspaceArea::Center, QSize(640, 360),
            QSize(320, 200)),
        makePanel(
            "properties",
            QT_TRANSLATE_NOOP("WorkspacePanels", "Properties"),
            QT_TRANSLATE_NOOP(
                "WorkspacePanels",
                "Inspect and edit the selected clip, track, or sequence."),
            "properties", WorkspaceArea::Right, QSize(300, 220),
            QSize(180, 120)),
        makePanel(
            "timeline",
            QT_TRANSLATE_NOOP("WorkspacePanels", "Timeline"),
            QT_TRANSLATE_NOOP(
                "WorkspacePanels",
                "Arrange clips across tracks. Editing tools and the timeline "
                "ruler will appear here."),
            "timeline", WorkspaceArea::Bottom, QSize(640, 260),
            QSize(260, 160)),
    };

    for (WorkspacePanelDescriptor descriptor : defaults)
    {
        if (containsPanel(descriptor.id))
        {
            continue;
        }

        const auto registered = registerPanel(std::move(descriptor));
        if (!registered)
        {
            return registered;
        }
    }

    return core::errors::Result<void>::success();
}

bool Workspace::containsPanel(const std::string &id) const noexcept
{
    return findRecord(id) != nullptr;
}

QDockWidget *Workspace::dockWidget(const std::string &id) const noexcept
{
    const PanelRecord *record = findRecord(id);
    return record == nullptr ? nullptr : record->dock;
}

QWidget *Workspace::panelWidget(const std::string &id) const noexcept
{
    const PanelRecord *record = findRecord(id);
    return record == nullptr ? nullptr : record->widget;
}

QWidget *Workspace::centralWidget() const noexcept
{
    return window_ == nullptr ? nullptr : window_->centralWidget();
}

std::vector<std::string> Workspace::panelIds() const
{
    std::vector<std::string> ids;
    ids.reserve(panels_.size());

    for (const PanelRecord &record : panels_)
    {
        ids.push_back(record.descriptor.id);
    }

    return ids;
}

std::optional<WorkspacePanelDescriptor>
Workspace::panelDescriptor(const std::string &id) const
{
    const PanelRecord *record = findRecord(id);

    if (record == nullptr)
    {
        return std::nullopt;
    }

    return record->descriptor;
}

QString Workspace::panelTitle(const std::string &id) const
{
    const PanelRecord *record = findRecord(id);
    return record == nullptr ? QString() : translatePanel(record->descriptor.title);
}

bool Workspace::isCentralPanel(const std::string &id) const noexcept
{
    const PanelRecord *record = findRecord(id);
    return record != nullptr && record->dock == nullptr;
}

bool Workspace::setPanelVisible(const std::string &id, bool visible)
{
    PanelRecord *record = findRecord(id);

    if (record == nullptr)
    {
        return false;
    }

    if (record->dock == nullptr)
    {
        if (record->widget != nullptr)
        {
            record->widget->show();
        }

        return visible;
    }

    record->dock->setVisible(visible);

    if (visible)
    {
        record->dock->raise();
    }

    return true;
}

bool Workspace::isPanelVisible(const std::string &id) const noexcept
{
    const PanelRecord *record = findRecord(id);

    if (record == nullptr)
    {
        return false;
    }

    if (record->dock != nullptr)
    {
        return !record->dock->isHidden();
    }

    return record->widget != nullptr && !record->widget->isHidden();
}

void Workspace::applyDefaultSizes()
{
    if (window_ == nullptr)
    {
        return;
    }

    QList<QDockWidget *> horizontalDocks;
    QList<int> horizontalSizes;
    QList<QDockWidget *> verticalDocks;
    QList<int> verticalSizes;

    for (const PanelRecord &record : panels_)
    {
        if (record.dock == nullptr || !record.descriptor.visibleByDefault ||
            record.dock->isHidden())
        {
            continue;
        }

        switch (record.descriptor.area)
        {
        case WorkspaceArea::Left:
        case WorkspaceArea::Right:
            horizontalDocks.append(record.dock);
            horizontalSizes.append(record.descriptor.initialSize.width());
            break;
        case WorkspaceArea::Bottom:
            verticalDocks.append(record.dock);
            verticalSizes.append(record.descriptor.initialSize.height());
            break;
        case WorkspaceArea::Center:
            break;
        }
    }

    if (!horizontalDocks.isEmpty())
    {
        window_->resizeDocks(horizontalDocks, horizontalSizes, Qt::Horizontal);
    }

    if (!verticalDocks.isEmpty())
    {
        window_->resizeDocks(verticalDocks, verticalSizes, Qt::Vertical);
    }
}

void Workspace::resetLayout()
{
    if (window_ == nullptr)
    {
        return;
    }

    for (PanelRecord &record : panels_)
    {
        if (record.dock == nullptr)
        {
            if (record.widget != nullptr &&
                window_->centralWidget() != record.widget)
            {
                window_->setCentralWidget(record.widget);
            }
            if (record.widget != nullptr)
            {
                record.widget->show();
            }
            continue;
        }

        record.dock->setFloating(false);
        window_->removeDockWidget(record.dock);
        window_->addDockWidget(toDockArea(record.descriptor.area), record.dock);
        record.dock->setMinimumSize(record.descriptor.minimumSize);
        record.dock->show();
        record.dock->raise();
    }

    applyDefaultSizes();
}

bool Workspace::restoreLayout(const QByteArray &state)
{
    if (window_ == nullptr || state.isEmpty())
    {
        resetLayout();
        return false;
    }

    const bool restored = window_->restoreState(state, kLayoutVersion);

    if (!restored)
    {
        resetLayout();
        return false;
    }

    for (const PanelRecord &record : panels_)
    {
        if (record.dock != nullptr)
        {
            record.dock->setMinimumSize(record.descriptor.minimumSize);
        }
    }

    return true;
}

QByteArray Workspace::saveLayout() const
{
    return window_ == nullptr ? QByteArray()
                              : window_->saveState(kLayoutVersion);
}

void Workspace::retranslateUi()
{
    for (PanelRecord &record : panels_)
    {
        const QString title = translatePanel(record.descriptor.title);
        const QString description = translatePanel(record.descriptor.description);

        if (record.dock != nullptr)
        {
            record.dock->setWindowTitle(title);
            record.dock->setAccessibleName(title);
        }

        if (record.widget != nullptr)
        {
            if (auto *placeholder = dynamic_cast<PlaceholderPanel *>(record.widget))
            {
                placeholder->setContent(title, description);
            }
            else if (record.dock == nullptr)
            {
                record.widget->setAccessibleName(title);
                record.widget->setAccessibleDescription(description);
            }
        }
    }
}

} // namespace keymist::ui
