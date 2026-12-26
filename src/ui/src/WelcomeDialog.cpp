#include "keymist/ui/WelcomeDialog.h"

#include "keymist/application/ApplicationSettings.h"
#include "keymist/application/ProjectSession.h"
#include "keymist/core/errors/Error.h"
#include "keymist/core/types/Version.h"
#include "keymist/ui/Icons.h"
#include "keymist/ui/Theme.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>

namespace
{

QString toQString(std::string_view text)
{
    if (text.empty())
    {
        return {};
    }

    return QString::fromUtf8(text.data(),
                             static_cast<qsizetype>(text.size()));
}

QString pathToQString(const std::filesystem::path &path)
{
#if defined(_WIN32)
    return QString::fromStdWString(path.wstring());
#else
    return QString::fromStdString(path.string());
#endif
}

std::string toStdString(const QString &text)
{
    if (text.isEmpty())
    {
        return {};
    }

    return std::string(text.toUtf8().constData(),
                       static_cast<std::size_t>(text.sizeUtf8()));
}

// Formats a wall-clock timestamp as a short, human-readable string.
QString formatTimePoint(keymist::project::WallClockTime timePoint)
{
    using namespace std::chrono;

    const auto sysTime =
        time_point_cast<system_clock::duration>(timePoint);
    const auto timeT = system_clock::to_time_t(sysTime);

    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &timeT);
#else
    localtime_r(&timeT, &tm);
#endif

    char buffer[64];
    const std::size_t written =
        std::strftime(buffer, sizeof(buffer), "%b %d, %Y", &tm);

    if (written == 0)
    {
        return {};
    }

    return QString::fromUtf8(buffer, written);
}

// Shortens a path for display: shows the filename and parent directory.
QString shortenPath(const std::filesystem::path &path)
{
    const QString full = pathToQString(path);

    if (full.length() <= 60)
    {
        return full;
    }

    const QString fileName = pathToQString(path.filename());
    const QString parent = pathToQString(path.parent_path());

    if (parent.isEmpty())
    {
        return fileName;
    }

    return parent + QStringLiteral("/…/") + fileName;
}

} // namespace

namespace keymist::ui
{

WelcomeDialog::WelcomeDialog(
    application::ProjectSession &session,
    application::ApplicationCommandHost &commandHost,
    configuration::ApplicationSettingsGateway &settings,
    QWidget *parent)
    : QDialog(parent),
      session_(session),
      commandHost_(commandHost),
      settings_(settings)
{
    setWindowTitle(QObject::tr("Welcome to Keymist"));
    setWindowIcon(ui::icon(ui::IconName::Application));
    setMinimumSize(700, 520);
    resize(800, 600);
    setModal(true);

    // Keep the dialog on top of the main window but allow it to be the focus
    // window. The main window stays hidden while the welcome screen is shown.
    setWindowFlags(windowFlags() | Qt::Window);

    buildUi();
    refreshRecentProjects();
    updateActionState();
}

WelcomeDialog::~WelcomeDialog() = default;

WelcomeDialogResult WelcomeDialog::result() const noexcept
{
    return dialogResult_;
}

void WelcomeDialog::buildUi()
{
    mainLayout_ = new QVBoxLayout(this);
    mainLayout_->setSpacing(16);
    mainLayout_->setContentsMargins(32, 32, 32, 32);

    // ── Header ──
    QHBoxLayout *headerLayout = new QHBoxLayout();
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(12);

    auto *brandIcon = new QLabel(this);
    brandIcon->setPixmap(
        ui::icon(ui::IconName::Application).pixmap(QSize(40, 40)));
    brandIcon->setFixedSize(40, 40);
    brandIcon->setScaledContents(true);
    brandIcon->setAccessibleName(tr("Keymist"));
    headerLayout->addWidget(brandIcon);

    QVBoxLayout *titleLayout = new QVBoxLayout();
    titleLayout->setContentsMargins(0, 0, 0, 0);
    titleLayout->setSpacing(2);

    headerLabel_ = new QLabel(QObject::tr("Keymist"), this);
    headerLabel_->setObjectName(QStringLiteral("welcomeTitle"));
    headerLabel_->setStyleSheet(
        QStringLiteral("QLabel#welcomeTitle { font-size: 32px; "
                       "font-weight: bold; }"));
    titleLayout->addWidget(headerLabel_);

    versionLabel_ = new QLabel(this);
    versionLabel_->setObjectName(QStringLiteral("welcomeVersion"));
    versionLabel_->setProperty("muted", true);
    titleLayout->addWidget(versionLabel_);

    headerLayout->addLayout(titleLayout);
    headerLayout->addStretch();
    mainLayout_->addLayout(headerLayout);

    // ── Welcome text ──
    auto *welcomeText = new QLabel(
        QObject::tr("Your creative workspace for audio and video editing."),
        this);
    welcomeText->setObjectName(QStringLiteral("welcomeSubtitle"));
    welcomeText->setProperty("muted", true);
    welcomeText->setWordWrap(true);
    welcomeText->setStyleSheet(
        QStringLiteral("QLabel#welcomeSubtitle { font-size: 15px; }"));
    mainLayout_->addWidget(welcomeText);

    mainLayout_->addSpacing(8);

    // ── Primary actions ──
    auto *actionsFrame = new QFrame(this);
    actionsFrame->setObjectName(QStringLiteral("welcomeActionsFrame"));
    actionsFrame->setStyleSheet(
        QStringLiteral("QFrame#welcomeActionsFrame { "
                       "background-color: #172554; border-radius: 8px; }"));

    auto *actionsLayout = new QVBoxLayout(actionsFrame);
    actionsLayout->setContentsMargins(24, 20, 24, 20);
    actionsLayout->setSpacing(12);

    auto *newProjectLayout = new QHBoxLayout();
    newProjectLayout->setContentsMargins(0, 0, 0, 0);
    newProjectLayout->setSpacing(12);

    newProjectButton_ = new QPushButton(
        ui::icon(ui::IconName::NewProject),
        QObject::tr("New Project"), this);
    newProjectButton_->setObjectName(QStringLiteral("newProjectButton"));
    newProjectButton_->setMinimumHeight(44);
    newProjectButton_->setCursor(Qt::PointingHandCursor);
    connect(newProjectButton_, &QPushButton::clicked, this, [this]() {
        const auto path = createNewProject();
        if (!path.empty() || session_.hasProject())
        {
            dialogResult_.action = WelcomeDialogResult::Action::NewProject;
            dialogResult_.projectPath = path;
            accept();
        }
    });
    newProjectLayout->addWidget(newProjectButton_);
    newProjectLayout->addStretch();

    actionsLayout->addLayout(newProjectLayout);

    auto *openProjectLayout = new QHBoxLayout();
    openProjectLayout->setContentsMargins(0, 0, 0, 0);
    openProjectLayout->setSpacing(12);

    openProjectButton_ = new QPushButton(
        ui::icon(ui::IconName::OpenProject),
        QObject::tr("Open Project…"), this);
    openProjectButton_->setObjectName(QStringLiteral("openProjectButton"));
    openProjectButton_->setMinimumHeight(44);
    openProjectButton_->setCursor(Qt::PointingHandCursor);
    connect(openProjectButton_, &QPushButton::clicked, this,
            &WelcomeDialog::openProjectFile);
    openProjectLayout->addWidget(openProjectButton_);
    openProjectLayout->addStretch();

    actionsLayout->addLayout(openProjectLayout);

    mainLayout_->addWidget(actionsFrame);

    mainLayout_->addSpacing(16);

    // ── Recent projects ──
    auto *recentLabel = new QLabel(QObject::tr("Recent Projects"), this);
    recentLabel->setObjectName(QStringLiteral("recentSectionTitle"));
    recentLabel->setStyleSheet(
        QStringLiteral("QLabel#recentSectionTitle { font-size: 16px; "
                       "font-weight: bold; }"));
    mainLayout_->addWidget(recentLabel);

    recentList_ = new QListWidget(this);
    recentList_->setObjectName(QStringLiteral("recentProjectsList"));
    recentList_->setSelectionMode(QAbstractItemView::SingleSelection);
    recentList_->setContextMenuPolicy(Qt::CustomContextMenu);
    recentList_->setAlternatingRowColors(true);
    recentList_->setMinimumHeight(180);
    connect(recentList_, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) {
                const auto path =
                    std::filesystem::path(toStdString(item->data(
                        Qt::UserRole).toString()));
                if (openExistingProject(path))
                {
                    dialogResult_.action =
                        WelcomeDialogResult::Action::OpenRecentProject;
                    dialogResult_.projectPath = path;
                    accept();
                }
            });
    connect(recentList_, &QListWidget::customContextMenuRequested, this,
            [this](const QPoint &pos) {
                auto *item = recentList_->itemAt(pos);
                if (!item)
                {
                    return;
                }

                const auto path =
                    std::filesystem::path(toStdString(item->data(
                        Qt::UserRole).toString()));

                QMenu menu(this);
                menu.addAction(QObject::tr("Open"), this,
                               [this, path]() {
                                   if (openExistingProject(path))
                                   {
                                       dialogResult_.action =
                                           WelcomeDialogResult::
                                               Action::OpenRecentProject;
                                       dialogResult_.projectPath = path;
                                       accept();
                                   }
                               });
                menu.addAction(QObject::tr("Remove from Recent"), this,
                               [this, item]() {
                                   removeRecentProject();
                                   (void)item;
                               });
                menu.addAction(QObject::tr("Show in File Manager"), this,
                               [this, path]() {
                                   showRecentProjectInFileManager();
                                   (void)path;
                               });
                menu.exec(recentList_->mapToGlobal(pos));
            });
    mainLayout_->addWidget(recentList_);

    mainLayout_->addSpacing(12);

    // ── Secondary actions ──
    auto *secondaryLayout = new QHBoxLayout();
    secondaryLayout->setContentsMargins(0, 0, 0, 0);
    secondaryLayout->setSpacing(8);

    settingsButton_ = new QPushButton(
        QObject::tr("Preferences…"), this);
    settingsButton_->setObjectName(QStringLiteral("welcomeSettingsButton"));
    connect(settingsButton_, &QPushButton::clicked, this, [this]() {
        // Preferences is handled by the application's settings command.
        // The welcome screen simply records that the user chose settings;
        // the caller can inspect the result if needed.
        dialogResult_.action = WelcomeDialogResult::Action::None;
    });
    secondaryLayout->addWidget(settingsButton_);

    secondaryLayout->addStretch();

    exitButton_ = new QPushButton(QObject::tr("Exit Keymist"), this);
    exitButton_->setObjectName(QStringLiteral("welcomeExitButton"));
    connect(exitButton_, &QPushButton::clicked, this, [this]() {
        dialogResult_.action = WelcomeDialogResult::Action::Exit;
        reject();
    });
    secondaryLayout->addWidget(exitButton_);

    mainLayout_->addLayout(secondaryLayout);
}

void WelcomeDialog::refreshRecentProjects()
{
    recentList_->clear();

    const auto &recent = settings_.recentProjects();
    if (recent.empty())
    {
        auto *emptyItem = new QListWidgetItem(
            QObject::tr("Your recent projects will appear here."));
        emptyItem->setFlags(Qt::NoItemFlags);
        emptyItem->setData(Qt::UserRole, QString());
        recentList_->addItem(emptyItem);
        return;
    }

    for (const auto &path : recent)
    {
        auto *item = new QListWidgetItem(
            shortenPath(path), recentList_);
        item->setData(Qt::UserRole, pathToQString(path));
        item->setToolTip(pathToQString(path));
        item->setAccessibleName(pathToQString(path.filename()));
        recentList_->addItem(item);
    }
}

void WelcomeDialog::updateActionState()
{
    const bool hasProject = session_.hasProject();
    newProjectButton_->setEnabled(!hasProject);
    openProjectButton_->setEnabled(!hasProject);
    settingsButton_->setEnabled(true);
    exitButton_->setEnabled(true);
}

std::filesystem::path WelcomeDialog::createNewProject()
{
    // New Project uses the command host's newProject operation. The command
    // host is responsible for showing any project-name dialog and creating
    // the project through ProjectSession.
    const auto result = commandHost_.newProject();
    if (!result)
    {
        QMessageBox::warning(
            this, QObject::tr("New Project"),
            QObject::tr("Could not create a new project: %1")
                .arg(toQString(result.error().format())));
        return {};
    }

    // If a project was created, return its path (empty if unsaved).
    if (session_.hasProject() && session_.filePath().has_value())
    {
        return *session_.filePath();
    }

    return {};
}

bool WelcomeDialog::openExistingProject(
    const std::filesystem::path &path)
{
    const auto result = commandHost_.openProject(path);
    if (!result)
    {
        QMessageBox::warning(
            this, QObject::tr("Open Project"),
            QObject::tr("Could not open the project: %1")
                .arg(toQString(result.error().format())));
        return false;
    }

    return true;
}

void WelcomeDialog::openProjectFile()
{
    const QStringList files = QFileDialog::getOpenFileNames(
        this, QObject::tr("Open Keymist Project"), {},
        QObject::tr("Keymist Projects (*.keymist);;All Files (*)"));

    if (files.isEmpty())
    {
        return;
    }

    const auto path = std::filesystem::path(toStdString(files.first()));
    if (openExistingProject(path))
    {
        dialogResult_.action = WelcomeDialogResult::Action::OpenProject;
        dialogResult_.projectPath = path;
        accept();
    }
}

void WelcomeDialog::removeRecentProject()
{
    auto *item = recentList_->currentItem();
    if (!item)
    {
        return;
    }

    const auto path =
        std::filesystem::path(toStdString(item->data(Qt::UserRole).toString()));
    if (path.empty())
    {
        return;
    }

    settings_.removeRecentProject(path);
    refreshRecentProjects();
}

void WelcomeDialog::showRecentProjectInFileManager()
{
    auto *item = recentList_->currentItem();
    if (!item)
    {
        return;
    }

    const auto path =
        std::filesystem::path(toStdString(item->data(Qt::UserRole).toString()));
    if (path.empty())
    {
        return;
    }

    QDesktopServices::openUrl(QUrl::fromLocalFile(pathToQString(path)));
}

void WelcomeDialog::showWelcomeResult(const WelcomeDialogResult & /*result*/)
{
    // Placeholder for future result handling. The result is already captured
    // in dialogResult_ and returned via result().
}

} // namespace keymist::ui
