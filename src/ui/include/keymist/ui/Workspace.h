#pragma once

#include "keymist/core/errors/Result.h"

#include <QByteArray>
#include <QObject>
#include <QSize>
#include <QString>

#include <functional>
#include <optional>
#include <string>
#include <vector>

class QDockWidget;
class QMainWindow;
class QWidget;

namespace keymist::ui
{

// Default home of a workspace panel. Center is the single primary panel that
// owns QMainWindow's central widget; the remaining areas map to dock widgets.
enum class WorkspaceArea
{
    Center,
    Left,
    Right,
    Bottom,
};

// Declarative description of one replaceable workspace panel.
//
// `title` and `description` are translation source keys interpreted in the
// "WorkspacePanels" context. `factory` optionally supplies the panel content;
// when it is empty, Workspace creates a lightweight placeholder. Ownership of
// the widget returned by the factory transfers to the workspace dock or
// central area.
struct WorkspacePanelDescriptor final
{
    std::string id;
    std::string title;
    std::string description;
    std::string icon;
    WorkspaceArea area = WorkspaceArea::Left;
    QSize initialSize{280, 220};
    QSize minimumSize{180, 120};
    bool visibleByDefault = true;
    std::function<QWidget *(QWidget *parent)> factory;
};

// Owns the main window's dockable panels and workspace layout state.
//
// Workspace is deliberately independent of application services and settings
// persistence. It receives default panel descriptors, creates dock widgets
// with stable object names, restores/exports QMainWindow state bytes, and can
// reset the layout without closing the application. MainWindow owns one
// Workspace; the application layer decides when state is persisted.
class Workspace final : public QObject
{
    Q_OBJECT

public:
    static constexpr int kLayoutVersion = 1;

    explicit Workspace(QMainWindow &window, QObject *parent = nullptr);
    ~Workspace() override;

    Workspace(const Workspace &) = delete;
    Workspace &operator=(const Workspace &) = delete;
    Workspace(Workspace &&) = delete;
    Workspace &operator=(Workspace &&) = delete;

    // Registers a panel. Duplicate IDs are rejected unless replaceExisting is
    // true, in which case the old panel is destroyed and replaced atomically.
    [[nodiscard]] core::errors::Result<void>
    registerPanel(WorkspacePanelDescriptor descriptor,
                  bool replaceExisting = false);

    // Registers the built-in Media Library, Preview Monitor, Properties, and
    // Timeline placeholders that are not already present.
    [[nodiscard]] core::errors::Result<void> registerDefaultPanels();

    [[nodiscard]] bool containsPanel(const std::string &id) const noexcept;
    [[nodiscard]] QDockWidget *dockWidget(const std::string &id) const noexcept;
    [[nodiscard]] QWidget *panelWidget(const std::string &id) const noexcept;
    [[nodiscard]] QWidget *centralWidget() const noexcept;
    [[nodiscard]] std::vector<std::string> panelIds() const;
    [[nodiscard]] std::optional<WorkspacePanelDescriptor>
    panelDescriptor(const std::string &id) const;
    [[nodiscard]] QString panelTitle(const std::string &id) const;
    [[nodiscard]] bool isCentralPanel(const std::string &id) const noexcept;

    // Shows or hides one panel. The central panel is always visible; asking to
    // hide it has no effect and returns false. Returns false for unknown IDs.
    bool setPanelVisible(const std::string &id, bool visible);
    [[nodiscard]] bool isPanelVisible(const std::string &id) const noexcept;

    // Returns all docks to their default areas, clears floating/tabbed state,
    // reopens closed panels, and reapplies the initial default sizes.
    void resetLayout();

    // Applies the initial default dock sizes. Called during construction,
    // reset, and the first show.
    void applyDefaultSizes();

    // Restores a full QMainWindow state stream (docks and toolbars). Invalid
    // data or a different layout version resets to the default layout and
    // returns false so the caller can report the fallback.
    [[nodiscard]] bool restoreLayout(const QByteArray &state);
    [[nodiscard]] QByteArray saveLayout() const;

    // Reapplies translated titles and placeholder copy after LanguageChange.
    void retranslateUi();

signals:
    // Emitted when a dock panel becomes shown or hidden, including through the
    // dock's own close button. The central panel never emits this signal.
    void panelVisibilityChanged(const QString &panelId, bool visible);

private:
    struct PanelRecord
    {
        WorkspacePanelDescriptor descriptor;
        QDockWidget *dock = nullptr;
        QWidget *widget = nullptr;
    };

    [[nodiscard]] PanelRecord *findRecord(const std::string &id) noexcept;
    [[nodiscard]] const PanelRecord *
    findRecord(const std::string &id) const noexcept;
    [[nodiscard]] QWidget *
    createPanelContent(const WorkspacePanelDescriptor &descriptor,
                       const QString &title, const QString &description,
                       QWidget *parent) const;

    QMainWindow *window_ = nullptr;
    std::vector<PanelRecord> panels_;
};

} // namespace keymist::ui
