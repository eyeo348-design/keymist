# 0002 — Timeline edit, command, and undo boundaries

- **Status:** Accepted
- **Date:** 2026-12-25
- **Scope:** Version 0.1.x

## Context

The project domain model owns clips, tracks, sequences, and validation, and
`ProjectSession::replaceProject()` is the single transactional publication point
for the active document. Basic timeline editing adds a second set of rules if
move/trim/add/remove logic is duplicated per caller.

Three boundaries overlap when a user edits a clip:

1. the **command system**, which owns command identity, metadata, availability,
   shortcuts, and dispatch;
2. the **editing operation**, which knows timeline/clip invariants and how to
   reverse a change;
3. **undo/redo history**, which records completed operations and replays them.

Without an explicit boundary, command handlers or history entries would mutate
`Sequence`/`Track`/`Clip` directly and reimplement range, identity, and
marker-preservation rules, or apply an operation twice through the command
registry during undo.

Alternatives considered:

- Put editing rules in the command system. Rejected: commands are an
  application interaction layer and must remain usable without a timeline, and
  internal domain operations should not require registry lookup/dispatch.
- Put all editing into `keymist_project` only. Rejected: the domain must not
  depend on `ProjectSession`, dirty state, or transaction publication.
- Give undo/redo its own mutation implementation. Rejected: two implementations
  of move/trim/add/remove inevitably diverge and bypass validation.
- Store only forward parameters and derive the inverse at undo time from the
  current document. Rejected: later edits or restored clip state can change the
  inverse; remove/restore must preserve the original identity and full state.

## Decision

### Domain operations return reversible values

`keymist_project::edit` (in `keymist_project`) provides `addClip`, `removeClip`,
`moveClip`, and `trimClip` as concrete free functions over `ProjectDocument&`.
Each validates its own inputs through the domain model, mutates the candidate
document, and returns `Result<EditOperation>` with both `forward` and `inverse`
parameters. Operations capture the actual prior state rather than trusting
caller-supplied `from` values:

- `AddClipData` has an optional `clipId` that is filled with the generated (or
  supplied) identity on the forward side, so redo re-adds the same clip.
- `RemoveClipData` carries the complete clip state; its inverse `AddClipData`
  restores the same `clipId`, source range, timeline position, name, link
  group, markers, and enabled state.
- `MoveClipData` and `TrimClipData` swap `from`/`to` for the inverse.

The only new domain support APIs are `Track::replaceClip()` (preserves clip
order while changing its value) and non-const `Sequence::tracks()` for domain
operations. Neither is an alternate public mutation path: edits go through
`project::edit`.

### Application layer owns session-bound execution

`keymist_application::EditOperations` borrows `ProjectSession` for the call
lifetime. Each operation:

1. copies the active document (or fails with `ResourceUnavailable` if no
   project is open);
2. calls `project::edit` on the copy;
3. publishes the candidate through `ProjectSession::replaceProject()`, which
   re-validates the whole document and leaves the session untouched on failure;
4. returns the operation only after successful publication.

`applyForward()` and `applyInverse()` use the same copy-mutate-publish path via
one shared `applyData()` visitor over the variant, so redo and undo cannot
diverge from the original edit.

`UndoHistory` owns only `Entry{sequenceId, EditOperation}` values and a bounded
capacity (default 50). Recording truncates the redoable future and evicts the
oldest entry when full. It does not depend on `ProjectSession`; undo/redo take
a concrete `EditOperations&` supplied by the caller, replay the stored
inverse/forward data, and advance the history position only after success.
Callers clear history when the active project is closed or replaced.

### Commands orchestrate, never contain or replay edits

`keymist_commands::CommandRegistry` stays domain-agnostic. Future edit commands
capture explicit `EditOperations`/`UndoHistory` references at composition time
and call them from handlers; they do not add clip rules to the registry, and
undo/redo handlers call `UndoHistory`, never the registry. The application
layer gains no dependency on `keymist_commands`, and the command system gains
no dependency on project or application.

All of these calls are synchronous on the session's owning/GUI thread. No
interface or virtual dispatch is introduced in the edit path, and no new global
service locator or event bus is added.

## Consequences

- There is one approved edit path and one implementation of each edit rule.
  Commands, future UI, and undo/redo reuse it instead of duplicating rules.
- Invalid edits fail before publication; the active document and dirty state
  remain unchanged. Undo/redo replay failures leave the history position
  unchanged.
- Undo/redo preserve clip identity and full clip state, including markers and
  enabled state, without reading potentially changed project state.
- Timeline edits are copy-on-write per operation. This is acceptable for the
  current small/medium project sizes and matches the single-owner value model;
  large-project incremental or command-pattern document mutation would be a
  later architectural change, not an alternative hidden path.
- Only basic clip add/remove/move/trim is covered. Split, ripple/roll,
  multi-clip transactions, and compound undo grouping are not implemented and
  must extend these interfaces rather than bypass them.
- `UndoHistory` does not auto-clear on project identity change; callers must
  clear it when closing/replacing a project. The unit tests cover this contract
  at the history/service level, not automatic wiring.
- Timeline editing lives in the existing `keymist_project` and
  `keymist_application` targets, so no new CMake target or architecture check
  rule is required. The reserved `src/timeline` directory would only be
  introduced later for evaluation/time-mapping work that shares this model.
