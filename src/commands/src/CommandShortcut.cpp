#include "keymist/commands/CommandShortcut.h"

#include "keymist/core/errors/Error.h"

#include <string>
#include <string_view>
#include <utility>

namespace keymist::commands
{

namespace
{

struct KeyName
{
    Key key;
    std::string_view name;
};

constexpr KeyName kKeyNames[] = {
    {Key::A, "A"},           {Key::B, "B"},
    {Key::C, "C"},           {Key::D, "D"},
    {Key::E, "E"},           {Key::F, "F"},
    {Key::G, "G"},           {Key::H, "H"},
    {Key::I, "I"},           {Key::J, "J"},
    {Key::K, "K"},           {Key::L, "L"},
    {Key::M, "M"},           {Key::N, "N"},
    {Key::O, "O"},           {Key::P, "P"},
    {Key::Q, "Q"},           {Key::R, "R"},
    {Key::S, "S"},           {Key::T, "T"},
    {Key::U, "U"},           {Key::V, "V"},
    {Key::W, "W"},           {Key::X, "X"},
    {Key::Y, "Y"},           {Key::Z, "Z"},
    {Key::Digit0, "0"},      {Key::Digit1, "1"},
    {Key::Digit2, "2"},      {Key::Digit3, "3"},
    {Key::Digit4, "4"},      {Key::Digit5, "5"},
    {Key::Digit6, "6"},      {Key::Digit7, "7"},
    {Key::Digit8, "8"},      {Key::Digit9, "9"},
    {Key::Comma, "Comma"},   {Key::Period, "Period"},
    {Key::Slash, "Slash"},   {Key::Semicolon, "Semicolon"},
    {Key::Apostrophe, "Apostrophe"},
    {Key::LeftBracket, "LeftBracket"},
    {Key::RightBracket, "RightBracket"},
    {Key::Backslash, "Backslash"},
    {Key::Minus, "Minus"},   {Key::Equal, "Equal"},
    {Key::Space, "Space"},   {Key::Enter, "Enter"},
    {Key::Escape, "Escape"}, {Key::Tab, "Tab"},
    {Key::Backspace, "Backspace"},
    {Key::Delete, "Delete"}, {Key::Insert, "Insert"},
    {Key::Home, "Home"},     {Key::End, "End"},
    {Key::PageUp, "PageUp"}, {Key::PageDown, "PageDown"},
    {Key::Up, "Up"},         {Key::Down, "Down"},
    {Key::Left, "Left"},     {Key::Right, "Right"},
    {Key::F1, "F1"},         {Key::F2, "F2"},
    {Key::F3, "F3"},         {Key::F4, "F4"},
    {Key::F5, "F5"},         {Key::F6, "F6"},
    {Key::F7, "F7"},         {Key::F8, "F8"},
    {Key::F9, "F9"},         {Key::F10, "F10"},
    {Key::F11, "F11"},       {Key::F12, "F12"},
};

char asciiLower(char character) noexcept
{
    if (character >= 'A' && character <= 'Z')
    {
        return static_cast<char>(character - 'A' + 'a');
    }

    return character;
}

std::string toLower(std::string_view text)
{
    std::string result;
    result.reserve(text.size());

    for (const char character : text)
    {
        result.push_back(asciiLower(character));
    }

    return result;
}

std::string_view trim(std::string_view text) noexcept
{
    std::size_t begin = 0;
    std::size_t end = text.size();

    while (begin < end &&
           (text[begin] == ' ' || text[begin] == '\t'))
    {
        ++begin;
    }

    while (end > begin &&
           (text[end - 1] == ' ' || text[end - 1] == '\t'))
    {
        --end;
    }

    return text.substr(begin, end - begin);
}

core::errors::Result<Shortcut> invalidShortcut(std::string_view reason,
                                               std::string_view text)
{
    return core::errors::Result<Shortcut>::failure(
        core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                core::errors::ErrorCategory::Command,
                                "Invalid shortcut")
            .withModule("commands")
            .withDetail(std::string(reason) + ": '" + std::string(text) + "'"));
}

bool parseModifier(std::string_view token, KeyModifier &modifier)
{
    const std::string lowered = toLower(token);

    if (lowered == "ctrl" || lowered == "control")
    {
        modifier = KeyModifier::Control;
        return true;
    }

    if (lowered == "alt" || lowered == "option")
    {
        modifier = KeyModifier::Alt;
        return true;
    }

    if (lowered == "shift")
    {
        modifier = KeyModifier::Shift;
        return true;
    }

    if (lowered == "meta" || lowered == "cmd" || lowered == "command" ||
        lowered == "super" || lowered == "win" || lowered == "windows")
    {
        modifier = KeyModifier::Meta;
        return true;
    }

    return false;
}

bool parseKey(std::string_view token, Key &key)
{
    const std::string lowered = toLower(token);

    for (const KeyName &entry : kKeyNames)
    {
        if (toLower(entry.name) == lowered)
        {
            key = entry.key;
            return true;
        }
    }

    return false;
}

std::string_view keyName(Key key) noexcept
{
    for (const KeyName &entry : kKeyNames)
    {
        if (entry.key == key)
        {
            return entry.name;
        }
    }

    return {};
}

} // namespace

std::string formatShortcut(const Shortcut &shortcut)
{
    if (!shortcut.isValid())
    {
        return {};
    }

    std::string result;

    const auto appendModifier = [&result](std::string_view name) {
        if (!result.empty())
        {
            result.push_back('+');
        }

        result.append(name);
    };

    if (hasModifier(shortcut.modifiers, KeyModifier::Control))
    {
        appendModifier("Ctrl");
    }

    if (hasModifier(shortcut.modifiers, KeyModifier::Alt))
    {
        appendModifier("Alt");
    }

    if (hasModifier(shortcut.modifiers, KeyModifier::Shift))
    {
        appendModifier("Shift");
    }

    if (hasModifier(shortcut.modifiers, KeyModifier::Meta))
    {
        appendModifier("Meta");
    }

    appendModifier(keyName(shortcut.key));
    return result;
}

core::errors::Result<Shortcut>
parseShortcut(std::string_view text)
{
    if (text.empty())
    {
        return invalidShortcut("the shortcut is empty", text);
    }

    Shortcut result;
    bool hasKey = false;
    std::size_t position = 0;

    while (position <= text.size())
    {
        const std::size_t separator = text.find('+', position);
        const std::size_t end =
            separator == std::string_view::npos ? text.size() : separator;
        const std::string_view token = trim(text.substr(position, end - position));

        if (token.empty())
        {
            return invalidShortcut("empty shortcut component", text);
        }

        KeyModifier modifier = KeyModifier::None;

        if (parseModifier(token, modifier))
        {
            if (hasModifier(result.modifiers, modifier))
            {
                return invalidShortcut("duplicate shortcut modifier", text);
            }

            result.modifiers = result.modifiers | modifier;
        }
        else
        {
            Key key = Key::Unknown;

            if (!parseKey(token, key))
            {
                return invalidShortcut("unknown shortcut key", text);
            }

            if (hasKey)
            {
                return invalidShortcut("a shortcut may contain only one key",
                                       text);
            }

            result.key = key;
            hasKey = true;
        }

        if (separator == std::string_view::npos)
        {
            break;
        }

        position = separator + 1;
    }

    if (!hasKey)
    {
        return invalidShortcut("the shortcut has no key", text);
    }

    return core::errors::Result<Shortcut>::success(result);
}

} // namespace keymist::commands
