#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/project/edit/EditOperations.h"

#include <cstddef>
#include <vector>

namespace keymist::application
{

class EditOperations;

// Records edit operations and supports undo/redo. Each entry stores both the
// forward operation (sufficient to re-apply it) and the inverse operation
// (sufficient to reverse it). A newly recorded operation truncates any
// redoable future and appends itself as the newest undoable entry.
//
// UndoHistory does not execute operations itself. It delegates to an
// EditOperations instance supplied at undo/redo time, which keeps the history
// free of session and project dependencies. All undo/redo calls run on the
// session's owning thread.
class UndoHistory final
{
public:
    explicit UndoHistory(std::size_t maxEntries = 50) noexcept;

    UndoHistory(const UndoHistory &) = delete;
    UndoHistory &operator=(const UndoHistory &) = delete;
    UndoHistory(UndoHistory &&) = delete;
    UndoHistory &operator=(UndoHistory &&) = delete;
    ~UndoHistory() = default;

    // Records a completed edit operation. Any redoable future (entries after
    // the current position) is discarded, and the new entry becomes the most
    // recent undoable entry. When the history is full, the oldest entry is
    // evicted.
    void record(core::types::SequenceId sequenceId,
                project::edit::EditOperation operation);

    [[nodiscard]] bool canUndo() const noexcept
    {
        return position_ > 0;
    }

    [[nodiscard]] bool canRedo() const noexcept
    {
        return position_ < entries_.size();
    }

    // Undoes the most recent operation through the supplied edit operations.
    // Fails with ResourceUnavailable when nothing can be undone.
    [[nodiscard]] core::errors::Result<void>
    undo(EditOperations &editOperations);

    // Re-applies the most recently undone operation through the supplied edit
    // operations. Fails with ResourceUnavailable when nothing can be redone.
    [[nodiscard]] core::errors::Result<void>
    redo(EditOperations &editOperations);

    // Clears all history. Safe to call at any time, for example when the
    // active project is closed or replaced.
    void clear() noexcept
    {
        entries_.clear();
        position_ = 0;
    }

    [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }

    [[nodiscard]] std::size_t position() const noexcept { return position_; }

private:
    struct Entry
    {
        core::types::SequenceId sequenceId;
        project::edit::EditOperation operation;
    };

    std::vector<Entry> entries_;
    std::size_t position_ = 0; // entries_[0 .. position_) are undoable
    std::size_t maxEntries_;
};

} // namespace keymist::application
