# C++ Rewrite Tracker

This file is the single source of truth for the Go → C++ rewrite. It lives on
the `cpp-rewrite` branch and is deleted in the final unit. Update it in the
same commit as the unit it describes.

## Goal

Rewrite poryscript in C++ so decomp projects can build it from source with the
compiler they already have. Language behaviour and CLI stay identical; the
release is 4.0.0. The code must stay as simple and well-documented as the Go
version.

## Ground rules

- **Port, don't redesign.** Each Go package becomes one header and one source
  file with the same names. Function names, struct names and doc comments
  carry over.
- **C++17, standard library only**, plus one vendored JSON header and one
  vendored single-header test framework.
- **Byte-identical output** to the Go binary is the acceptance gate.
- **Go stays frozen at 3.6.x** (bug fixes only) until the final unit removes it.
- Detailed C++ conventions live in `STYLE.md` (unit 0.1).

## Workflow for every unit

1. Orchestrator briefs an Opus implementation subagent with the unit's scope.
2. A separate Opus subagent does an adversarial review of the diff.
3. Implementer fixes confirmed findings; orchestrator runs the tests itself.
4. Work is left **uncommitted** on `cpp-rewrite` for Marcus to review.
5. On approval, the unit is committed (one commit per unit) and its row below
   is ticked. Nothing is pushed without being asked.

Status values: `todo`, `in review` (uncommitted, awaiting Marcus), `done`.

## Layout

```
src/        C++ sources (token.h/.cpp, lexer.h/.cpp, ...)
tests/      C++ unit tests, one file per source file
tests/fixtures/   language-neutral golden files shared by Go and C++
vendor/     vendored single-header dependencies
```

The Go packages stay where they are until unit 7.1.

## Units

### Phase 0 — Groundwork (poryscript)

| Unit | Scope | Status |
|---|---|---|
| 0.1 | `STYLE.md`: C++ conventions for this codebase | todo |
| 0.2 | Extract emitter and formattext test cases into `tests/fixtures/`; Go tests read them from files | todo |
| 0.3 | Differential-test script: run two poryscript binaries over a directory of `.pory` files and diff outputs | todo |

### Phase 1 — Core port (poryscript)

| Unit | Scope | Status |
|---|---|---|
| 1.1 | Build skeleton: `Makefile` targets, vendored test framework, CI job with ASan/UBSan | todo |
| 1.2 | `token` | todo |
| 1.3 | `lexer` + tests | todo |
| 1.4 | `ast` | todo |
| 1.5 | `parser` + tests (may split: top-level statements / expressions and control flow / compile-time switches) | todo |
| 1.6 | `formattext` + font config loading + tests | todo |
| 1.7 | `emitter` (`chunk`, `branch`, `emitter`) + fixture runner | todo |

### Phase 2 — CLI and release (poryscript)

| Unit | Scope | Status |
|---|---|---|
| 2.1 | `main.cpp`: Go-`flag`-compatible argument parsing, config loading, file I/O in binary mode | todo |
| 2.2 | Differential run against real project corpora; fix any divergences | todo |
| 2.3 | Release CI for Linux, macOS, Windows; same zip names and contents | todo |

### Phase 3 — Refactor library (poryscript)

| Unit | Scope | Status |
|---|---|---|
| 3.1 | `refactor` + tests (used only by pls) | todo |

### Phase 4 — Playground (poryscript-playground)

| Unit | Scope | Status |
|---|---|---|
| 4.1 | Emscripten build exposing one `compile()` function; DOM code moves to JS; remove Go files | todo |

### Phase 5 — Language server (poryscript-pls)

| Unit | Scope | Status |
|---|---|---|
| 5.1 | Build skeleton with poryscript as a git submodule | todo |
| 5.2 | `parse/` (commands, constants, symbols, tokens, document) + tests | todo |
| 5.3 | JSON-RPC transport and single-threaded message loop with client callbacks | todo |
| 5.4 | LSP structs for the methods in use | todo |
| 5.5 | Handlers: lifecycle, document sync, config, caches | todo |
| 5.6 | Handlers: completion, definition, signature help | todo |
| 5.7 | Handlers: diagnostics, semantic tokens, code actions | todo |
| 5.8 | Release CI; same binary names and `-v`; ship as 1.1.0 | todo |

### Phase 6 — VS Code extension (poryscript-language)

| Unit | Scope | Status |
|---|---|---|
| 6.1 | Update build-from-source message, debug build task, submodule pointer | todo |

### Phase 7 — Cleanup (poryscript)

| Unit | Scope | Status |
|---|---|---|
| 7.1 | Remove Go sources; update README build/install instructions and CHANGELOG; delete this file | todo |

## Known hazards

- **CLI flags** must match Go's `flag` package: `-optimize=false`, `-lm=false`,
  repeated `-s K=V`, single or double dash.
- **Windows newlines**: stdout and files must be in binary mode so `\n` is not
  rewritten to `\r\n`.
- **UTF-8 positions**: the lexer tracks byte and UTF-8 character columns; pls
  depends on both.
- **Error text**: `PORYSCRIPT ERROR: ...` messages stay identical.
- **Regexes in pls**: Go uses RE2 syntax; `std::regex` differs. The pattern
  compiled from a variable in `parse/token.go` needs tracing before 5.2.

## Decision log

| Date | Decision |
|---|---|
| 2026-12-21 | Rewrite poryscript-pls in C++ too, rather than leaving it on the frozen Go core. |
| 2026-12-21 | pls stays in its own repo (the extension downloads releases from there) and keeps the 1.x version line. |
| 2026-12-21 | pls uses a single-threaded message loop; no mutexes. |
