# Long-Term Vision

Project-wide technical map: [Project Technical Handbook](../docs/README.md). Rendering engineering direction: [Rendering Reference](../docs/handbook/RENDERING.md).

This directory stores ideas and capabilities that may shape the project beyond the current implementation phase.

It is a planning memory, not an implementation backlog and not an authorization to change the current architecture.

## How to use this directory

- Keep one document per independently meaningful idea.
- Group related ideas by topic when the collection grows (for example: `rendering/`, `watch-face-studio/`, `hardware/`, `infrastructure/`).
- Use `IDEA_TEMPLATE.md` when creating a new idea document.
- Keep this index updated when an idea is added, renamed, moved, promoted, deferred or rejected.
- Link related architecture specifications, source files, tests and decisions where useful.
- Record the reason for important changes so future contributors can understand the history.

## Status definitions

| Status | Meaning |
|---|---|
| `IDEA` | Captured for future consideration; not yet researched. |
| `RESEARCH` | Feasibility, options and constraints are being investigated. |
| `PROTOTYPE` | A small, isolated proof of concept is being built or evaluated. |
| `READY` | Evidence and prerequisites are sufficient for formal planning. |
| `IN_PROGRESS` | Approved and actively being implemented. |
| `DEFERRED` | Intentionally postponed; retain the rationale and revisit conditions. |
| `REJECTED` | Not pursuing the current proposal; retain the reason and evidence. |
| `COMPLETED` | The defined acceptance criteria have been met. |

## Importance and priority are different

- **Importance** describes the long-term value if the idea succeeds.
- **Priority** describes how much attention it should receive now.

An idea can be highly important but have low current priority because its prerequisites are not ready.

Suggested levels: `CRITICAL`, `HIGH`, `MEDIUM`, `LOW`.

## Scheduling rule

Prefer conditions and dependencies over guessed calendar dates or phase numbers.

Each idea should explain:
- What must be stable or completed before work begins.
- What evidence is needed to move from research to prototype and from prototype to implementation.
- Which current project phase must not be disrupted.

Ideas in this directory do not automatically enter the active development plan. Promotion requires an explicit review of scope, dependencies, memory/CPU/flash/power costs, risks and acceptance criteria.

## Project-wide guardrails

1. Phase 0 and its acceptance gates remain the active priority until explicitly changed.
2. Do not restructure current firmware merely to prepare for an unproven future idea.
3. Prefer small isolated experiments before adopting new engines, frameworks or libraries.
4. Keep candidate technologies separate from selected dependencies. Listing a library here is not approval to use it.
5. Preserve rejected and deferred ideas with their reasons; do not silently erase useful decision history.
6. Update the relevant implementation plan and technical specifications only after an idea is explicitly approved.

## Idea index

| ID | Idea | Importance | Current priority | Status | Suggested timing |
|---|---|---:|---:|---|---|
| RENDER-001 | Shared JavaScript watch-face source for Web and ESP32 | HIGH | LOW | DEFERRED | Retained as history; see `docs/handbook/RENDERING.md` |
| FONT-001 | Shared bitmap font assets for Web and ESP32 | HIGH | LOW | IDEA | Research after Phase 0 and WFS asset contract are stable; details consolidated in `docs/handbook/RENDERING.md` |

| WFS-001 | Multi-platform watch-face import/export (Google WFF and Samsung Watch Face Studio) | HIGH | LOW | IDEA | Deferred until the current ESP32-C3 product is complete; research/implementation on a separate branch. See `watch-face-studio/WFS-001-multi-platform-watch-face-import-export.md` |

Use stable IDs in filenames and document headings. Do not reuse an ID for a different idea.
