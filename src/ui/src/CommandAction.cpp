#include "keymist/ui/CommandAction.h"

#include "keymist/commands/CommandMetadata.h"
#include "keymist/commands/CommandRegistry.h"
#include "keymist/commands/CommandShortcut.h"
#include "keymist/core/errors/ErrorHandler.h"
#include "keymist/ui/Icons.h"

#include <QCoreApplication>
#include <QIcon>
#include <QKeyCombination>
#include <QKeySequence>
#include <QPointer>
#include <QString>
#include <QtGlobal>

#include <string>
#include <string_view>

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

// Command labels, descriptions, and availability reasons are authored as
// English metadata and translated in the presentation layer. The command
// domain stays Qt- and locale-independent.
QString translateCommandText(const std::string &text)
{
    if (text.empty())
    {
        return {};
    }

    return QCoreApplication::translate("Commands", text.c_str());
}

Qt::Key toQtKey(keymist::commands::Key key)
{
    using keymist::commands::Key;

    switch (key)
    {
    case Key::A:
        return Qt::Key_A;
    case Key::B:
        return Qt::Key_B;
    case Key::C:
        return Qt::Key_C;
    case Key::D:
        return Qt::Key_D;
    case Key::E:
        return Qt::Key_E;
    case Key::F:
        return Qt::Key_F;
    case Key::G:
        return Qt::Key_G;
    case Key::H:
        return Qt::Key_H;
    case Key::I:
        return Qt::Key_I;
    case Key::J:
        return Qt::Key_J;
    case Key::K:
        return Qt::Key_K;
    case Key::L:
        return Qt::Key_L;
    case Key::M:
        return Qt::Key_M;
    case Key::N:
        return Qt::Key_N;
    case Key::O:
        return Qt::Key_O;
    case Key::P:
        return Qt::Key_P;
    case Key::Q:
        return Qt::Key_Q;
    case Key::R:
        return Qt::Key_R;
    case Key::S:
        return Qt::Key_S;
    case Key::T:
        return Qt::Key_T;
    case Key::U:
        return Qt::Key_U;
    case Key::V:
        return Qt::Key_V;
    case Key::W:
        return Qt::Key_W;
    case Key::X:
        return Qt::Key_X;
    case Key::Y:
        return Qt::Key_Y;
    case Key::Z:
        return Qt::Key_Z;
    case Key::Digit0:
        return Qt::Key_0;
    case Key::Digit1:
        return Qt::Key_1;
    case Key::Digit2:
        return Qt::Key_2;
    case Key::Digit3:
        return Qt::Key_3;
    case Key::Digit4:
        return Qt::Key_4;
    case Key::Digit5:
        return Qt::Key_5;
    case Key::Digit6:
        return Qt::Key_6;
    case Key::Digit7:
        return Qt::Key_7;
    case Key::Digit8:
        return Qt::Key_8;
    case Key::Digit9:
        return Qt::Key_9;
    case Key::Comma:
        return Qt::Key_Comma;
    case Key::Period:
        return Qt::Key_Period;
    case Key::Slash:
        return Qt::Key_Slash;
    case Key::Semicolon:
        return Qt::Key_Semicolon;
    case Key::Apostrophe:
        return Qt::Key_Apostrophe;
    case Key::LeftBracket:
        return Qt::Key_BracketLeft;
    case Key::RightBracket:
        return Qt::Key_BracketRight;
    case Key::Backslash:
        return Qt::Key_Backslash;
    case Key::Minus:
        return Qt::Key_Minus;
    case Key::Equal:
        return Qt::Key_Equal;
    case Key::Space:
        return Qt::Key_Space;
    case Key::Enter:
        return Qt::Key_Return;
    case Key::Escape:
        return Qt::Key_Escape;
    case Key::Tab:
        return Qt::Key_Tab;
    case Key::Backspace:
        return Qt::Key_Backspace;
    case Key::Delete:
        return Qt::Key_Delete;
    case Key::Insert:
        return Qt::Key_Insert;
    case Key::Home:
        return Qt::Key_Home;
    case Key::End:
        return Qt::Key_End;
    case Key::PageUp:
        return Qt::Key_PageUp;
    case Key::PageDown:
        return Qt::Key_PageDown;
    case Key::Up:
        return Qt::Key_Up;
    case Key::Down:
        return Qt::Key_Down;
    case Key::Left:
        return Qt::Key_Left;
    case Key::Right:
        return Qt::Key_Right;
    case Key::F1:
        return Qt::Key_F1;
    case Key::F2:
        return Qt::Key_F2;
    case Key::F3:
        return Qt::Key_F3;
    case Key::F4:
        return Qt::Key_F4;
    case Key::F5:
        return Qt::Key_F5;
    case Key::F6:
        return Qt::Key_F6;
    case Key::F7:
        return Qt::Key_F7;
    case Key::F8:
        return Qt::Key_F8;
    case Key::F9:
        return Qt::Key_F9;
    case Key::F10:
        return Qt::Key_F10;
    case Key::F11:
        return Qt::Key_F11;
    case Key::F12:
        return Qt::Key_F12;
    case Key::Unknown:
        return Qt::Key_unknown;
    }

    return Qt::Key_unknown;
}

Qt::KeyboardModifiers toQtModifiers(keymist::commands::KeyModifier modifiers)
{
    using keymist::commands::KeyModifier;

    Qt::KeyboardModifiers result = Qt::NoModifier;

    if (keymist::commands::hasModifier(modifiers, KeyModifier::Control))
    {
#if defined(Q_OS_MACOS)
        // QKeySequence swaps these two names on macOS: Qt::ControlModifier
        // represents the Command key and Qt::MetaModifier represents Control.
        result |= Qt::MetaModifier;
#else
        result |= Qt::ControlModifier;
#endif
    }

    if (keymist::commands::hasModifier(modifiers, KeyModifier::Alt))
    {
        result |= Qt::AltModifier;
    }

    if (keymist::commands::hasModifier(modifiers, KeyModifier::Shift))
    {
        result |= Qt::ShiftModifier;
    }

    if (keymist::commands::hasModifier(modifiers, KeyModifier::Meta))
    {
#if defined(Q_OS_MACOS)
        result |= Qt::ControlModifier;
#else
        result |= Qt::MetaModifier;
#endif
    }

    return result;
}

Qt::ShortcutContext
toQtShortcutContext(keymist::commands::ShortcutScope scope)
{
    switch (scope)
    {
    case keymist::commands::ShortcutScope::Application:
        return Qt::ApplicationShortcut;
    case keymist::commands::ShortcutScope::Context:
        return Qt::WidgetWithChildrenShortcut;
    case keymist::commands::ShortcutScope::Panel:
        return Qt::WidgetShortcut;
    }

    return Qt::WindowShortcut;
}

} // namespace

namespace keymist::ui
{

CommandAction::CommandAction(commands::CommandRegistry &registry,
                             const commands::CommandId &commandId,
                             commands::CommandContext context,
                             QObject *parent)
    : QAction(parent), registry_(&registry), commandId_(commandId),
      context_(context)
{
    connect(this, &QAction::triggered, this,
            &CommandAction::executeCommand);
    refresh();
}

void CommandAction::setContext(commands::CommandContext context)
{
    context_ = context;
    refresh();
}

void CommandAction::refresh()
{
    if (registry_ == nullptr)
    {
        setEnabled(false);
        setChecked(false);
        setShortcut(QKeySequence());
        return;
    }

    const auto metadataResult = registry_->metadata(commandId_);

    if (!metadataResult)
    {
        setEnabled(false);
        setChecked(false);
        setShortcut(QKeySequence());
        return;
    }

    const auto &metadata = metadataResult.value();

    setText(translateCommandText(metadata.name));
    setToolTip(translateCommandText(metadata.description));
    setStatusTip(translateCommandText(metadata.description));

    if (metadata.icon && !metadata.icon->empty())
    {
        const QIcon themedIcon = iconFromName(*metadata.icon);
        setIcon(themedIcon.isNull() ? QIcon(toQString(*metadata.icon))
                                    : themedIcon);
    }
    else
    {
        setIcon(QIcon());
    }

    setCheckable(metadata.checkable);

    const auto shortcut = registry_->shortcutFor(commandId_);

    if (shortcut && shortcut->isValid())
    {
        setShortcut(QKeySequence(QKeyCombination(
            toQtModifiers(shortcut->modifiers), toQtKey(shortcut->key))));
        setShortcutContext(toQtShortcutContext(metadata.shortcutScope));
    }
    else
    {
        setShortcut(QKeySequence());
    }

    const auto availabilityResult =
        registry_->availability(commandId_, context_);

    if (!availabilityResult)
    {
        setEnabled(false);
        setChecked(false);
        return;
    }

    const auto &availability = availabilityResult.value();

    setEnabled(availability.isAvailable);
    setChecked(metadata.checkable && availability.isAvailable &&
               availability.checked);

    if (!availability.isAvailable && !availability.reason.empty())
    {
        const QString description = translateCommandText(metadata.description);
        const QString reason = translateCommandText(availability.reason);

        setToolTip(description.isEmpty()
                       ? reason
                       : description + QStringLiteral("\n") + reason);
        setStatusTip(reason);
    }
}

void CommandAction::executeCommand()
{
    if (registry_ == nullptr)
    {
        return;
    }

    QPointer<CommandAction> self(this);
    const auto result = registry_->execute(commandId_, context_);

    if (!result)
    {
        core::errors::report(
            result.error(),
            "while executing a command from the user interface");
    }

    // A command handler may close or destroy windows. Only touch this action if
    // Qt has not already destroyed it during execution.
    if (self)
    {
        refresh();
    }
}

} // namespace keymist::ui
