#pragma once

#include "keymist/core/errors/Result.h"

#include <compare>
#include <cstdint>
#include <string>
#include <string_view>

namespace keymist::commands
{

// Logical keyboard keys. The set grows when a real command needs another key;
// the names are stable and are used by the shortcut text format.
enum class Key : std::uint16_t
{
    Unknown = 0,
    A,
    B,
    C,
    D,
    E,
    F,
    G,
    H,
    I,
    J,
    K,
    L,
    M,
    N,
    O,
    P,
    Q,
    R,
    S,
    T,
    U,
    V,
    W,
    X,
    Y,
    Z,
    Digit0,
    Digit1,
    Digit2,
    Digit3,
    Digit4,
    Digit5,
    Digit6,
    Digit7,
    Digit8,
    Digit9,
    Comma,
    Period,
    Slash,
    Semicolon,
    Apostrophe,
    LeftBracket,
    RightBracket,
    Backslash,
    Minus,
    Equal,
    Space,
    Enter,
    Escape,
    Tab,
    Backspace,
    Delete,
    Insert,
    Home,
    End,
    PageUp,
    PageDown,
    Up,
    Down,
    Left,
    Right,
    F1,
    F2,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    F10,
    F11,
    F12,
};

// Physical modifier keys. "Meta" is the Command key on macOS and the Windows /
// Super key elsewhere. Standard shortcuts are resolved per platform; the Qt
// adapter translates these names to QKeySequence's platform conventions.
enum class KeyModifier : std::uint8_t
{
    None = 0,
    Control = 1U << 0U,
    Shift = 1U << 1U,
    Alt = 1U << 2U,
    Meta = 1U << 3U,
};

constexpr KeyModifier operator|(KeyModifier lhs, KeyModifier rhs) noexcept
{
    return static_cast<KeyModifier>(static_cast<std::uint8_t>(lhs) |
                                    static_cast<std::uint8_t>(rhs));
}

constexpr KeyModifier operator&(KeyModifier lhs, KeyModifier rhs) noexcept
{
    return static_cast<KeyModifier>(static_cast<std::uint8_t>(lhs) &
                                    static_cast<std::uint8_t>(rhs));
}

constexpr bool hasModifier(KeyModifier modifiers, KeyModifier flag) noexcept
{
    return (static_cast<std::uint8_t>(modifiers) &
            static_cast<std::uint8_t>(flag)) ==
           static_cast<std::uint8_t>(flag);
}

// One structured keyboard shortcut: a key plus zero or more modifiers.
//
// A shortcut is independent of Qt and of the platform. `isValid()` is true for
// every real key; the default value (Unknown) is invalid and is rejected by the
// registry.
struct Shortcut
{
    Key key = Key::Unknown;
    KeyModifier modifiers = KeyModifier::None;

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return key != Key::Unknown;
    }

    friend constexpr bool operator==(const Shortcut &lhs,
                                     const Shortcut &rhs) noexcept = default;

    friend constexpr std::strong_ordering
    operator<=>(const Shortcut &lhs, const Shortcut &rhs) noexcept = default;
};

// Resolution scope of a shortcut binding. A narrower scope wins when it is
// active; bindings at the same scope must be unique. The application scope is
// the only scope used by current commands, while the narrower values keep the
// conflict policy ready for future context and panel commands.
enum class ShortcutScope : std::uint8_t
{
    Application = 0,
    Context = 1,
    Panel = 2,
};

[[nodiscard]] constexpr int shortcutScopeRank(ShortcutScope scope) noexcept
{
    return static_cast<int>(scope);
}

[[nodiscard]] constexpr bool
isKnownShortcutScope(ShortcutScope scope) noexcept
{
    switch (scope)
    {
    case ShortcutScope::Application:
    case ShortcutScope::Context:
    case ShortcutScope::Panel:
        return true;
    }

    return false;
}

// Platform names used to resolve standard shortcuts deterministically in tests
// and in documentation. hostPlatform() is a compile-time choice.
enum class Platform
{
    Windows,
    Linux,
    MacOs,
};

enum class StandardShortcut
{
    Preferences,
    Quit,
};

[[nodiscard]] constexpr Platform hostPlatform() noexcept
{
#if defined(_WIN32)
    return Platform::Windows;
#elif defined(__APPLE__) && defined(__MACH__)
    return Platform::MacOs;
#else
    return Platform::Linux;
#endif
}

// Resolves a conventional platform shortcut. These are defaults only; a user
// override is stored in the command registry and resolved through the same
// single shortcut path.
[[nodiscard]] constexpr Shortcut
standardShortcut(StandardShortcut shortcut, Platform platform) noexcept
{
    const KeyModifier primary =
        platform == Platform::MacOs ? KeyModifier::Meta : KeyModifier::Control;

    switch (shortcut)
    {
    case StandardShortcut::Preferences:
        return Shortcut{Key::Comma, primary};
    case StandardShortcut::Quit:
        return Shortcut{Key::Q, primary};
    }

    return Shortcut{};
}

[[nodiscard]] constexpr Shortcut
standardShortcut(StandardShortcut shortcut) noexcept
{
    return standardShortcut(shortcut, hostPlatform());
}

// Deterministic, canonical text form used by future settings persistence.
// Modifiers are emitted in Ctrl, Alt, Shift, Meta order. Returns an empty string
// for an invalid shortcut.
[[nodiscard]] std::string formatShortcut(const Shortcut &shortcut);

// Parses the canonical form produced by formatShortcut(). Modifier and key
// tokens are case-insensitive; duplicate modifiers, unknown tokens, and empty
// input are rejected with ErrorCode::InvalidArgument.
[[nodiscard]] core::errors::Result<Shortcut>
parseShortcut(std::string_view text);

} // namespace keymist::commands
