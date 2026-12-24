#include "keymist/ui/SettingsDialog.h"

#include "keymist/application/ApplicationSettings.h"
#include "keymist/application/SettingsDraft.h"
#include "keymist/core/errors/Error.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QString>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <cstddef>
#include <string_view>
#include <utility>

namespace
{

QString toQString(std::string_view text)
{
    if (text.empty())
    {
        return {};
    }

    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

QLabel *makeTitle(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("pageTitle"));
    return label;
}

QLabel *makeIntro(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("muted", true);
    label->setWordWrap(true);
    return label;
}

QLabel *makeHint(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("muted", true);
    label->setWordWrap(true);
    return label;
}

QLabel *makeValue(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setWordWrap(true);
    return label;
}

QString dialogStyleSheet()
{
    return QStringLiteral(R"(
QDialog {
    background-color: #1e1f22;
    color: #e6e6e6;
}

QLabel {
    color: #e6e6e6;
    background: transparent;
}

QLabel[muted="true"] {
    color: #9aa0a6;
}

QLabel#pageTitle {
    font-size: 22px;
    font-weight: bold;
}

QLabel#aboutName {
    font-size: 28px;
    font-weight: bold;
}

QLabel#readOnlyBanner {
    background-color: #43351f;
    color: #ffd28a;
    padding: 10px 18px;
    border-bottom: 1px solid #5b4728;
}

QLabel#status {
    color: #9aa0a6;
    min-height: 18px;
}

QListWidget#navigation {
    background-color: #191a1d;
    border: none;
    border-right: 1px solid #2d2f34;
    color: #cfd2d6;
    outline: none;
    padding: 12px 8px;
}

QListWidget#navigation::item {
    border-radius: 6px;
    padding: 10px 12px;
}

QListWidget#navigation::item:selected {
    background-color: #2f333a;
    color: #ffffff;
}

QListWidget#navigation::item:hover {
    background-color: #26292e;
}

QGroupBox {
    border: 1px solid #34363b;
    border-radius: 8px;
    font-weight: bold;
    margin-top: 16px;
    padding: 18px 16px 14px 16px;
}

QGroupBox::title {
    subcontrol-origin: margin;
    left: 14px;
    padding: 0 6px;
    color: #e6e6e6;
}

QGroupBox QLabel {
    font-weight: normal;
}

QCheckBox {
    spacing: 8px;
}

QSpinBox {
    background-color: #26282c;
    border: 1px solid #3a3d43;
    border-radius: 6px;
    color: #e6e6e6;
    min-width: 90px;
    padding: 6px 8px;
    selection-background-color: #4c8dff;
}

QSpinBox:focus {
    border-color: #4c8dff;
}

QPushButton {
    background-color: #2c2f34;
    border: 1px solid #3a3d43;
    border-radius: 6px;
    color: #e6e6e6;
    padding: 7px 16px;
}

QPushButton:hover {
    background-color: #35393f;
}

QPushButton:pressed {
    background-color: #24272b;
}

QPushButton:default {
    background-color: #2f6fd8;
    border-color: #2f6fd8;
    color: #ffffff;
}

QPushButton:default:hover {
    background-color: #3a7ce8;
}

QPushButton:disabled {
    background-color: #24262a;
    border-color: #303237;
    color: #6f747b;
}

QPushButton#danger {
    color: #ffb4a9;
}
)");
}

} // namespace

namespace keymist::ui
{

SettingsDialog::SettingsDialog(application::ApplicationSettingsGateway &settings,
                               SettingsDialogInfo info, QWidget *parent)
    : QDialog(parent), settings_(settings), info_(std::move(info)),
      draft_(std::make_unique<application::SettingsDraft>(settings))
{
    buildUi();
}

SettingsDialog::~SettingsDialog() = default;

void SettingsDialog::buildUi()
{
    setWindowTitle(tr("Settings"));
    setModal(true);
    resize(780, 540);
    setMinimumSize(700, 470);
    setStyleSheet(dialogStyleSheet());

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    readOnlyLabel_ = new QLabel(
        tr("Application settings are read-only. Changes cannot be saved."),
        this);
    readOnlyLabel_->setObjectName(QStringLiteral("readOnlyBanner"));
    readOnlyLabel_->setWordWrap(true);
    readOnlyLabel_->setVisible(settings_.isReadOnly());
    root->addWidget(readOnlyLabel_);

    auto *body = new QWidget(this);
    auto *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    navigation_ = new QListWidget(body);
    navigation_->setObjectName(QStringLiteral("navigation"));
    navigation_->setFrameShape(QFrame::NoFrame);
    navigation_->setFixedWidth(184);
    navigation_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    navigation_->addItem(tr("General"));
    navigation_->addItem(tr("Projects"));
    navigation_->addItem(tr("Storage"));
    navigation_->addItem(tr("About"));
    navigation_->setCurrentRow(0);
    bodyLayout->addWidget(navigation_);

    auto *content = new QWidget(body);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(30, 26, 30, 20);
    contentLayout->setSpacing(16);

    pages_ = new QStackedWidget(content);
    pages_->addWidget(createGeneralPage());
    pages_->addWidget(createProjectsPage());
    pages_->addWidget(createStoragePage());
    pages_->addWidget(createAboutPage());
    contentLayout->addWidget(pages_, 1);

    statusLabel_ = new QLabel(content);
    statusLabel_->setObjectName(QStringLiteral("status"));
    statusLabel_->setWordWrap(true);
    contentLayout->addWidget(statusLabel_);

    auto *actions = new QHBoxLayout();
    actions->setSpacing(8);

    restoreDefaultsButton_ = new QPushButton(tr("Restore Defaults"), content);
    cancelButton_ = new QPushButton(tr("Cancel"), content);
    applyButton_ = new QPushButton(tr("Apply"), content);
    okButton_ = new QPushButton(tr("OK"), content);
    okButton_->setDefault(true);

    actions->addWidget(restoreDefaultsButton_);
    actions->addStretch(1);
    actions->addWidget(cancelButton_);
    actions->addWidget(applyButton_);
    actions->addWidget(okButton_);
    contentLayout->addLayout(actions);

    bodyLayout->addWidget(content, 1);
    root->addWidget(body, 1);

    connect(navigation_, &QListWidget::currentRowChanged, pages_,
            &QStackedWidget::setCurrentIndex);

    connect(restoreGeometryCheck_, &QCheckBox::toggled, this,
            [this](bool checked) {
                if (updatingWidgets_)
                {
                    return;
                }

                draft_->setRestoreWindowGeometry(checked);
                markEdited();
            });

    connect(recentLimitSpin_, qOverload<int>(&QSpinBox::valueChanged), this,
            [this](int value) {
                if (updatingWidgets_)
                {
                    return;
                }

                draft_->setRecentProjectsLimit(value);
                updateProjectsSummary();
                markEdited();
            });

    connect(clearRecentButton_, &QPushButton::clicked, this,
            &SettingsDialog::confirmClearRecentProjects);
    connect(restoreDefaultsButton_, &QPushButton::clicked, this,
            &SettingsDialog::restoreDefaults);

    connect(cancelButton_, &QPushButton::clicked, this,
            &SettingsDialog::reject);

    connect(applyButton_, &QPushButton::clicked, this, [this]() {
        (void)applyChanges();
    });

    connect(okButton_, &QPushButton::clicked, this, [this]() {
        if (applyChanges())
        {
            accept();
        }
    });

    loadDraftIntoWidgets();
    updateActionState();

    if (draft_->isReadOnly())
    {
        statusLabel_->setText(
            tr("Settings are read-only; changes cannot be saved."));
        statusLabel_->setStyleSheet(QStringLiteral("color: #ffd28a;"));
    }
}

QWidget *SettingsDialog::createGeneralPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);

    layout->addWidget(makeTitle(tr("General"), page));
    layout->addWidget(makeIntro(
        tr("Application-wide preferences. Project-specific settings belong "
           "to each project file."),
        page));

    auto *windowGroup = new QGroupBox(tr("Window"), page);
    auto *windowLayout = new QVBoxLayout(windowGroup);
    windowLayout->setSpacing(8);

    restoreGeometryCheck_ = new QCheckBox(
        tr("Restore window size and position on startup"), windowGroup);
    windowLayout->addWidget(restoreGeometryCheck_);
    windowLayout->addWidget(makeHint(
        tr("Applies the next time Keymist starts. The current window is not "
           "resized."),
        windowGroup));

    layout->addWidget(windowGroup);
    layout->addStretch(1);

    return page;
}

QWidget *SettingsDialog::createProjectsPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);

    layout->addWidget(makeTitle(tr("Projects"), page));
    layout->addWidget(makeIntro(
        tr("Recent project history is stored for this user and is never "
           "written into project files."),
        page));

    auto *group = new QGroupBox(tr("Recent projects"), page);
    auto *form = new QFormLayout(group);
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(10);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    recentLimitSpin_ = new QSpinBox(group);
    recentLimitSpin_->setRange(application::kMinRecentProjectsLimit,
                               application::kMaxRecentProjectsLimit);
    recentLimitSpin_->setSuffix(tr(" projects"));
    recentLimitSpin_->setValue(application::kDefaultRecentProjectsLimit);
    form->addRow(tr("Remember up to"), recentLimitSpin_);
    form->addRow(makeHint(
        tr("Lowering the limit removes the oldest entries when you apply."),
        group));

    recentCountLabel_ = makeHint(QString(), group);
    form->addRow(recentCountLabel_);

    clearRecentButton_ = new QPushButton(tr("Clear Recent Projects"), group);
    clearRecentButton_->setObjectName(QStringLiteral("danger"));
    form->addRow(clearRecentButton_);
    form->addRow(makeHint(
        tr("Clearing removes the list only. Project files are never deleted."),
        group));

    validationLabel_ = new QLabel(group);
    validationLabel_->setWordWrap(true);
    validationLabel_->setStyleSheet(QStringLiteral("color: #ff8a80;"));
    validationLabel_->setVisible(false);
    form->addRow(validationLabel_);

    layout->addWidget(group);
    layout->addStretch(1);

    return page;
}

QWidget *SettingsDialog::createStoragePage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);

    layout->addWidget(makeTitle(tr("Storage"), page));
    layout->addWidget(makeIntro(
        tr("Keymist keeps application preferences in one human-readable INI "
           "file."),
        page));

    auto *group = new QGroupBox(tr("Configuration file"), page);
    auto *form = new QFormLayout(group);
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(10);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    const QString path = info_.settingsFile.isEmpty()
                             ? tr("Not available")
                             : info_.settingsFile;
    form->addRow(tr("Location"), makeValue(path, group));
    form->addRow(
        tr("Status"),
        makeValue(settings_.isReadOnly() ? tr("Read-only") : tr("Writable"),
                  group));

    auto *openFolderButton =
        new QPushButton(tr("Open Configuration Folder"), group);
    openFolderButton->setEnabled(!info_.settingsFile.isEmpty());
    form->addRow(openFolderButton);

    connect(openFolderButton, &QPushButton::clicked, this, [this]() {
        const QFileInfo file(info_.settingsFile);
        const QUrl url = QUrl::fromLocalFile(file.absolutePath());

        if (!QDesktopServices::openUrl(url))
        {
            QMessageBox::warning(
                this, tr("Storage"),
                tr("Could not open the configuration folder."));
        }
    });

    form->addRow(makeHint(
        tr("Settings are written when you choose Apply or OK. The file can "
           "be backed up while Keymist is closed."),
        group));

    layout->addWidget(group);
    layout->addStretch(1);

    return page;
}

QWidget *SettingsDialog::createAboutPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);

    auto *name = new QLabel(info_.applicationName, page);
    name->setObjectName(QStringLiteral("aboutName"));
    layout->addWidget(name);

    layout->addWidget(
        makeIntro(tr("Version %1").arg(info_.version), page));
    layout->addWidget(makeIntro(
        tr("Keymist is an independent cross-platform video editor."), page));

    auto *group = new QGroupBox(tr("Build information"), page);
    auto *form = new QFormLayout(group);
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(10);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    form->addRow(tr("Version"), makeValue(info_.version, group));
    form->addRow(tr("Build"), makeValue(info_.buildType, group));
    form->addRow(tr("Commit"),
                 makeValue(info_.commit.isEmpty() ? tr("Not available")
                                                  : info_.commit,
                           group));
    form->addRow(tr("Qt runtime"), makeValue(info_.qtVersion, group));
    form->addRow(tr("Settings file"), makeValue(info_.settingsFile, group));

    layout->addWidget(group);
    layout->addWidget(makeHint(
        tr("Copyright (c) 2026 The Keymist Authors. All rights reserved. See "
           "the LICENSE file for licensing information."),
        page));
    layout->addStretch(1);

    return page;
}

void SettingsDialog::loadDraftIntoWidgets()
{
    updatingWidgets_ = true;
    restoreGeometryCheck_->setChecked(draft_->restoreWindowGeometry());
    recentLimitSpin_->setValue(draft_->recentProjectsLimit());
    updatingWidgets_ = false;

    updateProjectsSummary();
    updateValidationFeedback();
}

void SettingsDialog::updateActionState()
{
    const bool readOnly = draft_->isReadOnly();
    const bool writable = !readOnly;
    const bool valid = draft_->isValid();
    const bool dirty = draft_->isDirty();

    restoreGeometryCheck_->setEnabled(writable);
    recentLimitSpin_->setEnabled(writable);
    restoreDefaultsButton_->setEnabled(writable);
    applyButton_->setEnabled(writable && valid && dirty);
    okButton_->setEnabled(valid);

    updateValidationFeedback();
    updateProjectsSummary();

    if (readOnly)
    {
        clearRecentButton_->setEnabled(false);
    }
    else
    {
        clearRecentButton_->setEnabled(draft_->recentProjectsCount() > 0 &&
                                       !draft_->clearRecentProjects());
    }
}

void SettingsDialog::updateProjectsSummary()
{
    const std::size_t count = draft_->recentProjectsCount();
    const int limit = draft_->recentProjectsLimit();

    if (draft_->clearRecentProjects())
    {
        recentCountLabel_->setText(
            tr("The recent-projects list will be cleared when you apply."));
        return;
    }

    QString summary;

    if (count == 0)
    {
        summary = tr("No recent projects.");
    }
    else if (count == 1)
    {
        summary = tr("1 recent project remembered.");
    }
    else
    {
        summary = tr("%1 recent projects remembered.")
                      .arg(static_cast<qulonglong>(count));
    }

    if (count > static_cast<std::size_t>(limit))
    {
        summary += QLatin1Char(' ');
        summary += tr("The list will be trimmed to %1 when you apply.")
                       .arg(limit);
    }

    recentCountLabel_->setText(summary);
}

void SettingsDialog::updateValidationFeedback()
{
    const bool valid = draft_->isValid();
    validationLabel_->setVisible(!valid);

    if (!valid)
    {
        validationLabel_->setText(
            toQString(draft_->validationError()));
    }
}

void SettingsDialog::markEdited()
{
    if (!draft_->isReadOnly())
    {
        statusLabel_->setText(tr("Unsaved changes."));
        statusLabel_->setStyleSheet(QString());
    }

    updateActionState();
}

bool SettingsDialog::applyChanges()
{
    if (!draft_->isValid())
    {
        updateValidationFeedback();
        return false;
    }

    if (!draft_->isDirty())
    {
        statusLabel_->setText(tr("No changes to save."));
        statusLabel_->setStyleSheet(QString());
        return true;
    }

    const auto applied = draft_->apply(settings_);

    if (!applied)
    {
        const auto &error = applied.error();
        QString message = toQString(error.message());

        if (error.hasDetail())
        {
            message += QStringLiteral("\n\n");
            message += toQString(error.detail());
        }

        showSaveError(message);
        updateActionState();
        return false;
    }

    statusLabel_->setText(tr("Settings saved."));
    statusLabel_->setStyleSheet(QStringLiteral("color: #8fd694;"));
    updateActionState();
    updateProjectsSummary();

    return true;
}

void SettingsDialog::restoreDefaults()
{
    draft_->resetToDefaults();
    loadDraftIntoWidgets();
    statusLabel_->setText(
        draft_->isDirty()
            ? tr("Defaults restored. Choose Apply or OK to save.")
            : tr("Default settings are already active."));
    statusLabel_->setStyleSheet(QString());
    updateActionState();
}

void SettingsDialog::confirmClearRecentProjects()
{
    if (draft_->recentProjectsCount() == 0)
    {
        return;
    }

    const auto answer = QMessageBox::question(
        this, tr("Clear Recent Projects"),
        tr("Remove all recent project entries? Project files are not "
           "deleted."),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

    if (answer != QMessageBox::Yes)
    {
        return;
    }

    draft_->setClearRecentProjects(true);
    markEdited();
    updateProjectsSummary();
}

bool SettingsDialog::confirmDiscard()
{
    if (!draft_->isDirty())
    {
        return true;
    }

    const auto answer = QMessageBox::question(
        this, tr("Discard Changes"),
        tr("Discard your unsaved settings changes?"),
        QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);

    return answer == QMessageBox::Discard;
}

void SettingsDialog::showSaveError(const QString &message)
{
    statusLabel_->setText(tr("Could not save settings."));
    statusLabel_->setStyleSheet(QStringLiteral("color: #ff8a80;"));

    QMessageBox::critical(this, tr("Settings"),
                          tr("Could not save settings.\n\n%1").arg(message));
}

void SettingsDialog::reject()
{
    if (confirmDiscard())
    {
        QDialog::reject();
    }
}

void SettingsDialog::closeEvent(QCloseEvent *event)
{
    if (!confirmDiscard())
    {
        event->ignore();
        return;
    }

    event->accept();
    // Call the base implementation directly: reject() would ask again because
    // the close event and the Cancel button share the same confirmation.
    QDialog::reject();
}

} // namespace keymist::ui
