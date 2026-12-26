#include "keymist/ui/MediaImportDialog.h"

#include "keymist/application/MediaImportService.h"
#include "keymist/application/ProjectSession.h"

#include <QFileDialog>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <algorithm>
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

QString importResultKindLabel(
    keymist::application::ImportFileResultKind kind) noexcept
{
    switch (kind)
    {
    case keymist::application::ImportFileResultKind::Imported:
        return QObject::tr("Imported");
    case keymist::application::ImportFileResultKind::AlreadyImported:
        return QObject::tr("Already imported");
    case keymist::application::ImportFileResultKind::Unsupported:
        return QObject::tr("Unsupported");
    case keymist::application::ImportFileResultKind::Invalid:
        return QObject::tr("Invalid");
    case keymist::application::ImportFileResultKind::PermissionDenied:
        return QObject::tr("Permission denied");
    case keymist::application::ImportFileResultKind::ProbeFailed:
        return QObject::tr("Probe failed");
    case keymist::application::ImportFileResultKind::Cancelled:
        return QObject::tr("Cancelled");
    }
    return QObject::tr("Unknown");
}

} // namespace

namespace keymist::ui
{

MediaImportDialog::MediaImportDialog(
    application::ProjectSession &session,
    application::MediaImportService &importService,
    QWidget *parent)
    : QDialog(parent), session_(session), importService_(importService)
{
    setWindowTitle(QObject::tr("Import Media"));
    setMinimumWidth(700);
    setMinimumHeight(400);
    buildUi();
}

MediaImportDialog::~MediaImportDialog() = default;

MediaImportDialogResult MediaImportDialog::result() const noexcept
{
    return dialogResult_;
}

void MediaImportDialog::buildUi()
{
    mainLayout_ = new QVBoxLayout(this);

    infoLabel_ = new QLabel(
        QObject::tr("Select one or more media files to import into the "
                    "current project. Original files are not moved, copied, "
                    "or modified."));
    infoLabel_->setWordWrap(true);
    mainLayout_->addWidget(infoLabel_);

    fileTable_ = new QTableWidget(0, 3, this);
    QStringList headers;
    headers << QObject::tr("File") << QObject::tr("Status")
            << QObject::tr("Details");
    fileTable_->setHorizontalHeaderLabels(headers);
    fileTable_->horizontalHeader()->setStretchLastSection(true);
    fileTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    fileTable_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    fileTable_->setAlternatingRowColors(true);
    fileTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    mainLayout_->addWidget(fileTable_);

    progressBar_ = new QProgressBar(this);
    progressBar_->setRange(0, 100);
    progressBar_->setValue(0);
    progressBar_->hide();
    mainLayout_->addWidget(progressBar_);

    statusLabel_ = new QLabel(this);
    statusLabel_->setWordWrap(true);
    statusLabel_->hide();
    mainLayout_->addWidget(statusLabel_);

    QHBoxLayout *buttonLayout = new QHBoxLayout();

    addFilesButton_ = new QPushButton(QObject::tr("Add Files…"), this);
    addFilesButton_->setToolTip(
        QObject::tr("Open a file dialog and add media files to import."));
    connect(addFilesButton_, &QPushButton::clicked, this,
            &MediaImportDialog::addFiles);
    buttonLayout->addWidget(addFilesButton_);

    removeButton_ = new QPushButton(QObject::tr("Remove"), this);
    removeButton_->setToolTip(
        QObject::tr("Remove the selected files from the import list."));
    connect(removeButton_, &QPushButton::clicked, this,
            &MediaImportDialog::removeSelected);
    buttonLayout->addWidget(removeButton_);

    buttonLayout->addStretch();

    importButton_ = new QPushButton(QObject::tr("Import"), this);
    importButton_->setDefault(true);
    importButton_->setEnabled(false);
    connect(importButton_, &QPushButton::clicked, this,
            &MediaImportDialog::startImport);
    buttonLayout->addWidget(importButton_);

    closeButton_ = new QPushButton(QObject::tr("Close"), this);
    connect(closeButton_, &QPushButton::clicked, this,
            &MediaImportDialog::reject);
    buttonLayout->addWidget(closeButton_);

    mainLayout_->addLayout(buttonLayout);

    // Update button state whenever the selection changes.
    connect(fileTable_->selectionModel(),
            &QItemSelectionModel::selectionChanged, this,
            &MediaImportDialog::updateImportButtonState);
}

void MediaImportDialog::addFiles()
{
    const QStringList files = QFileDialog::getOpenFileNames(
        this, QObject::tr("Select Media Files to Import"), {},
        QObject::tr("Media Files (*.mp4 *.mov *.m4v *.mkv *.avi *.mp3 *.wav "
                    "*.m4a *.aac *.bmp *.png *.jpg *.jpeg);;"
                    "All Files (*)"));

    if (files.isEmpty())
    {
        return;
    }

    std::size_t added = 0;
    for (const QString &file : files)
    {
        std::filesystem::path path =
            std::filesystem::path(file.toStdString());

        // Avoid adding the same path twice.
        bool duplicate = false;
        for (const std::filesystem::path &existing : importPaths_)
        {
            if (existing == path)
            {
                duplicate = true;
                break;
            }
        }

        if (!duplicate)
        {
            importPaths_.push_back(path);

            const int row = fileTable_->rowCount();
            fileTable_->insertRow(row);

            QTableWidgetItem *pathItem =
                new QTableWidgetItem(toQString(path.filename().string()));
            pathItem->setData(Qt::ToolTipRole,
                              toQString(path.string()));
            fileTable_->setItem(row, 0, pathItem);

            QTableWidgetItem *statusItem =
                new QTableWidgetItem(QObject::tr("Pending"));
            fileTable_->setItem(row, 1, statusItem);

            QTableWidgetItem *detailItem =
                new QTableWidgetItem({});
            fileTable_->setItem(row, 2, detailItem);

            ++added;
        }
    }

    if (added > 0)
    {
        updateImportButtonState();
    }
}

void MediaImportDialog::removeSelected()
{
    const QModelIndexList selection =
        fileTable_->selectionModel()->selectedRows();

    // Remove from bottom to top so earlier indices stay valid.
    std::vector<int> rows;
    rows.reserve(selection.size());
    for (const QModelIndex &index : selection)
    {
        rows.push_back(index.row());
    }

    std::sort(rows.begin(), rows.end(), std::greater<int>());

    for (int row : rows)
    {
        importPaths_.erase(importPaths_.begin() +
                           static_cast<std::ptrdiff_t>(row));
        fileTable_->removeRow(row);
    }

    updateImportButtonState();
}

void MediaImportDialog::updateImportButtonState()
{
    bool canImport = session_.hasProject() && !importPaths_.empty();
    importButton_->setEnabled(canImport);

    if (!session_.hasProject())
    {
        importButton_->setToolTip(
            QObject::tr("Open or create a project before importing media."));
    }
    else if (importPaths_.empty())
    {
        importButton_->setToolTip(
            QObject::tr("Add at least one media file to import."));
    }
    else
    {
        importButton_->setToolTip({});
    }
}

void MediaImportDialog::startImport()
{
    if (!session_.hasProject())
    {
        QMessageBox::warning(
            this, QObject::tr("No Project"),
            QObject::tr("Open or create a project before importing media."));
        return;
    }

    if (importPaths_.empty())
    {
        return;
    }

    importButton_->setEnabled(false);
    addFilesButton_->setEnabled(false);
    removeButton_->setEnabled(false);

    progressBar_->setRange(0, static_cast<int>(importPaths_.size()));
    progressBar_->setValue(0);
    progressBar_->show();

    statusLabel_->setText(QObject::tr("Importing…"));
    statusLabel_->show();

    application::MediaImportBatchRequest batchRequest;
    batchRequest.paths = importPaths_;
    batchRequest.duplicateHandling =
        application::DuplicateHandling::Skip;

    const auto batchResult = importService_.importMediaBatch(batchRequest);

    progressBar_->hide();
    statusLabel_->hide();

    if (!batchResult)
    {
        QMessageBox::critical(
            this, QObject::tr("Import Failed"),
            QObject::tr("The import batch could not be started."));
        importButton_->setEnabled(true);
        addFilesButton_->setEnabled(true);
        removeButton_->setEnabled(true);
        updateImportButtonState();
        return;
    }

    dialogResult_ = MediaImportDialogResult{};
    dialogResult_.accepted = true;
    dialogResult_.importedCount = batchResult.value().importedCount;
    dialogResult_.skippedCount = batchResult.value().skippedCount;
    dialogResult_.failedCount = batchResult.value().failedCount;
    dialogResult_.cancelled = batchResult.value().cancelled;

    // Update the table with results.
    std::size_t index = 0;
    for (const auto &fileResult : batchResult.value().results)
    {
        if (index >= static_cast<std::size_t>(fileTable_->rowCount()))
        {
            break;
        }

        QTableWidgetItem *statusItem =
            fileTable_->item(static_cast<int>(index), 1);
        if (statusItem)
        {
            statusItem->setText(importResultKindLabel(fileResult.kind));
        }

        QTableWidgetItem *detailItem =
            fileTable_->item(static_cast<int>(index), 2);
        if (detailItem && fileResult.error.has_value())
        {
            detailItem->setText(toQString(fileResult.error->format()));
        }

        ++index;
    }

    importButton_->setEnabled(true);
    addFilesButton_->setEnabled(true);
    removeButton_->setEnabled(true);
    updateImportButtonState();

    showResults(batchResult.value());
}

void MediaImportDialog::showResults(
    const application::MediaImportBatchResult &batch)
{
    QString summary = QObject::tr("Import complete: %1 imported, %2 skipped, "
                                  "%3 failed.")
                          .arg(static_cast<int>(batch.importedCount))
                          .arg(static_cast<int>(batch.skippedCount))
                          .arg(static_cast<int>(batch.failedCount));

    if (batch.cancelled)
    {
        summary += " " + QObject::tr("(cancelled)");
    }

    QMessageBox::information(this, QObject::tr("Import Results"), summary);
}

} // namespace keymist::ui
