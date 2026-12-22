#pragma once

#include <cstdint>

namespace keymist::commands
{

// The active application-level model roots a command may require.
//
// A context is a small value describing which existing application/model roots
// are active at the call site. It does not own, copy, or hold pointers to the
// models themselves. Only roots that actually exist in the application belong
// here: Project, Media, and Timeline contexts are added when those models become
// active in the application, not as placeholders.
enum class CommandContextKind : std::uint32_t
{
    Application = 1U << 0U,
};

// A set of active command contexts and the requirements checked by the
// registry before a command runs.
//
// Commands capture their actual non-owning dependencies (for example an
// application host callback) in their handler rather than looking them up in a
// generic service locator. The registry validates this small value first, so a
// command can never modify state in a context it does not support.
class CommandContext final
{
public:
    constexpr CommandContext() noexcept = default;

    [[nodiscard]] static constexpr CommandContext none() noexcept
    {
        return CommandContext(0);
    }

    [[nodiscard]] static constexpr CommandContext application() noexcept
    {
        return CommandContext(
            static_cast<std::uint32_t>(CommandContextKind::Application));
    }

    [[nodiscard]] constexpr bool contains(CommandContextKind kind) const noexcept
    {
        return (flags_ & static_cast<std::uint32_t>(kind)) != 0;
    }

    [[nodiscard]] constexpr bool
    satisfies(const CommandContext &required) const noexcept
    {
        return (flags_ & required.flags_) == required.flags_;
    }

    friend constexpr bool operator==(const CommandContext &lhs,
                                     const CommandContext &rhs) noexcept = default;

private:
    explicit constexpr CommandContext(std::uint32_t flags) noexcept
        : flags_(flags)
    {
    }

    std::uint32_t flags_ = 0;
};

} // namespace keymist::commands
