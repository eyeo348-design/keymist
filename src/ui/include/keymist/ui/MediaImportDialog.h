#pragma once

// Media import dialog: lets the user select one or more media files and import
// them into the active project through MediaImportService.
//
// The dialog is presentation-only: it never calls FFmpeg or ffprobe directly.
// All probing, duplicate detection, and project mutation go through the
// Qt-free MediaImportService, which this dialog borrows from its caller.

#include <QDialog>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

class QPushButton;
class QTableWidget;
class QVBoxLayout;
class QProgressBar;
class QLabel;

namespace keymist::application
{
class MediaImportService;
class ProjectSession;
} // namespace keymist::application

namespace keymist::ui
{

// Result of the dialog: which files were imported, skipped, or failed.
struct MediaImportDialogResult
{
    bool accepted = false;
    std::size_t importedCount = 0;
    std::size_t skippedCount = 0;
    std::size_t failedCount = 0;
    bool cancelled = false;
};

// Modal dialog for importing media files into the active project.
//
// The caller must ensure session and importService outlive the dialog. The
// dialog shows the import results after the batch completes and does not keep
// any references after exec() returns.
class MediaImportDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit MediaImportDialog(
        application::ProjectSession &session,
        application::MediaImportService &importService,
        QWidget *parent = nullptr);
    ~MediaImportDialog() override;

    MediaImportDialog(const MediaImportDialog &) = delete;
    MediaImportDialog &operator=(const MediaImportDialog &) = delete;
    MediaImportDialog(MediaImportDialog &&) = delete;
    MediaImportDialog &operator=(MediaImportDialog &&) = delete;

    // Returns the aggregated result of the last exec() call.
    [[nodiscard]] MediaImportDialogResult result() const noexcept;

public slots:
    // Opens a native file dialog to append media files to the import list.
    void addFiles();

    // Removes the currently selected rows from the import list.
    void removeSelected();

    // Starts the batch import through MediaImportService and shows results.
    void startImport();

private:
    void buildUi();
    void updateImportButtonState();
    void showResults(const application::MediaImportBatchResult &batch);

    application::ProjectSession &session_;
    application::MediaImportService &importService_;
    MediaImportDialogResult dialogResult_;

    QVBoxLayout *mainLayout_ = nullptr;
    QLabel *infoLabel_ = nullptr;
    QTableWidget *fileTable_ = nullptr;
    QProgressBar *progressBar_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QPushButton *addFilesButton_ = nullptr;
    QPushButton *removeButton_ = nullptr;
    QPushButton *importButton_ = nullptr;
    QPushButton *closeButton_ = nullptr;

    std::vector<std::filesystem::path> importPaths_;
};

} // namespace keymist::ui
