# Architecture decision records

Decision records capture choices that are expensive to change, along with the
context and consequences. Each record is numbered and immutable once accepted;
later changes are recorded in a new record that supersedes the old one.

| Number | Title | Status |
| --- | --- | --- |
| [0001](0001-repository-foundation.md) | Repository foundation | Accepted |
| [0002](0002-timeline-edit-command-undo-boundaries.md) | Timeline edit, command, and undo boundaries | Accepted |

## Adding a record

1. Copy the structure of an existing record.
2. Use the next available number and a short kebab-case title.
3. Describe the context honestly, including alternatives considered.
4. State the decision in the present tense and list its consequences.
