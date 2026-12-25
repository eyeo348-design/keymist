#include "keymist/application/UndoHistory.h"

#include "ApplicationError.h"
#include "keymist/application/EditOperationService.h"

#include <utility>

namespace keymist::application
{

UndoHistory::UndoHistory(std::size_t maxEntries) noexcept
    : maxEntries_(maxEntries == 0 ? 1 : maxEntries)
{
}

void UndoHistory::record(core::types::SequenceId sequenceId,
                         project::edit::EditOperation operation)
{
    // Discard any redoable future.
    if (position_ < entries_.size())
    {
        entries_.erase(entries_.begin() +
                           static_cast<std::ptrdiff_t>(position_),
                       entries_.end());
    }

    // Evict the oldest entries until the new one fits.
    while (entries_.size() >= maxEntries_)
    {
        entries_.erase(entries_.begin());
    }

    entries_.push_back(Entry{sequenceId, std::move(operation)});
    position_ = entries_.size();
}

core::errors::Result<void>
UndoHistory::undo(EditOperations &editOperations)
{
    if (!canUndo())
    {
        return core::errors::Result<void>::failure(
            detail::applicationError(
                core::errors::ErrorCode::ResourceUnavailable,
                "Nothing to undo",
                "the undo history is empty"));
    }

    const Entry &entry = entries_[position_ - 1];

    const auto result =
        editOperations.applyInverse(entry.operation);

    if (!result)
    {
        return result;
    }

    --position_;
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
UndoHistory::redo(EditOperations &editOperations)
{
    if (!canRedo())
    {
        return core::errors::Result<void>::failure(
            detail::applicationError(
                core::errors::ErrorCode::ResourceUnavailable,
                "Nothing to redo",
                "the undo history has no redoable entries"));
    }

    const Entry &entry = entries_[position_];

    const auto result =
        editOperations.applyForward(entry.operation);

    if (!result)
    {
        return result;
    }

    ++position_;
    return core::errors::Result<void>::success();
}

} // namespace keymist::application
