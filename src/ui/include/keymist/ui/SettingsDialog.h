#pragma once

#include <QDialog>
#include <QString>

#include <memory>

class QCheckBox;
class QCloseEvent;
class QLabel;
class QListWidget;
class QPushButton;
class QSpinBox;
class QStackedWidget;

namespace keymist::application
{
class ApplicationSettingsGateway;
class SettingsDraft;
} // namespace keymist::application

namespace keymist::ui
{

// Read-only identity shown on the About and Storage pages. The application
// passes plain strings so this dialog does not depend on the lifecycle module.
struct SettingsDialogInfo
{
    QString applicationName;
    QString version;
    QString buildType;
    QString commit;
    QString qtVersion;
    QString settingsFile;
};

// Application settings dialog.
//
// The dialog edits a SettingsDraft and never talks to QSettings or the concrete
// configuration infrastructure. It only depends on the Qt-free
// ApplicationSettingsGateway contract. Apply and OK pass the draft to the
// gateway, so Cancel discards the draft and a failed write leaves both the
// draft and the stored values in their previous state.
class SettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    SettingsDialog(application::ApplicationSettingsGateway &settings,
                   SettingsDialogInfo info, QWidget *parent = nullptr);
    ~SettingsDialog() override;

public slots:
    // Cancelling, pressing Escape, and closing the window all share the same
    // discard confirmation so unsaved edits are never lost silently.
    void reject() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildUi();
    [[nodiscard]] QWidget *createGeneralPage();
    [[nodiscard]] QWidget *createProjectsPage();
    [[nodiscard]] QWidget *createStoragePage();
    [[nodiscard]] QWidget *createAboutPage();

    void loadDraftIntoWidgets();
    void updateActionState();
    void updateProjectsSummary();
    void updateValidationFeedback();
    void markEdited();

    [[nodiscard]] bool applyChanges();
    void restoreDefaults();
    void confirmClearRecentProjects();
    [[nodiscard]] bool confirmDiscard();
    void showSaveError(const QString &message);

    application::ApplicationSettingsGateway &settings_;
    SettingsDialogInfo info_;
    std::unique_ptr<application::SettingsDraft> draft_;

    QListWidget *navigation_ = nullptr;
    QStackedWidget *pages_ = nullptr;
    QCheckBox *restoreGeometryCheck_ = nullptr;
    QSpinBox *recentLimitSpin_ = nullptr;
    QLabel *recentCountLabel_ = nullptr;
    QPushButton *clearRecentButton_ = nullptr;
    QLabel *validationLabel_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QLabel *readOnlyLabel_ = nullptr;
    QPushButton *restoreDefaultsButton_ = nullptr;
    QPushButton *cancelButton_ = nullptr;
    QPushButton *applyButton_ = nullptr;
    QPushButton *okButton_ = nullptr;
    bool updatingWidgets_ = false;
};

} // namespace keymist::ui
