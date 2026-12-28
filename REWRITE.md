# C++ Rewrite Tracker

This file is the single source of truth for the Go → C++ rewrite. It lives on
the `cpp-rewrite` branch. Unit 7.1 kept it, because the release of pls and the
removal of pls's Go code still depend on it; "Open decisions" says what is to
happen to each section when it is deleted. Update it in the same commit as the
work it describes.

## Goal

Rewrite poryscript in C++ so decomp projects can build it from source with the
compiler they already have. Language behaviour and CLI stay identical, apart
from the bug fixes of unit 2.3; the release is 4.0.0. The code must stay as simple and well-documented as the Go
version.

## Ground rules

- **Port, don't redesign.** Each Go file becomes one header and one source
  file with the same base name. Function names, struct names and comments
  carry over verbatim. Ported Go standard-library helpers live in
  `src/goutil.h`/`.cpp`.
- **C++17, standard library only**, plus one vendored JSON header and one
  vendored single-header test framework.
- **Byte-identical output** to the Go binary is the acceptance gate. Unit 2.2
  passed it. From unit 2.3 on, output differs from Go where a fixed bug is
  involved (see the bug lists and the CHANGELOG), and nowhere else.
- **The Go code is gone** since unit 7.1. The last commit that has it is 254a3d4:
  `git show 254a3d4:parser/parser.go`. The last Go release is 3.6.1. pls keeps
  its own Go code until after its 1.1.0 tag.
- Detailed C++ conventions live in `STYLE.md` (unit 0.1).

## Workflow for every unit

1. Orchestrator briefs an Opus implementation subagent with the unit's scope.
2. A separate Opus subagent does an adversarial review of the diff.
3. Implementer fixes confirmed findings; orchestrator runs the tests itself.
4. Work is left **uncommitted** on `cpp-rewrite` for Marcus to review.
5. On approval, the unit is committed (one commit per unit) and its row below
   is ticked. Nothing is pushed without being asked.

Status values: `todo`, `in review` (uncommitted, awaiting Marcus), `done`.

## Resuming in a new session

Read this file and `STYLE.md` first; together they hold everything a new
session needs. Then:

- The orchestrator never writes the port itself. Implementation and
  adversarial review each go to a separate Opus subagent, and the reviewer
  gets the diff, not the implementer's conclusions.
- Development moved to a WSL clone after unit 1.1. Clone with
  `core.autocrlf=false`. Build and test with
  `make all check STRICT=1 SANITIZE=1`. `all` is there because `check` alone
  never compiles `src/main.cpp`.
- To compare with Go, use the released 3.6.1 binary, or build the `3.6.1` tag
  with Go 1.19 in a directory of its own, and run `tests/difftest.sh`.
- Windows check, once per unit: MSYS2 UCRT64 at `D:\msys64` (g++ 14), on a
  Windows-side checkout, with `make all check STRICT=1`.
- Sibling repos: the playground is worked on in `~/poryscript-playground`, a
  copy Marcus made that holds its latest state (the Windows-side checkout has
  uncommitted history and is not the one to use). On the Windows side:
  `poryscript-pls` under `D:\Documents\GoWork\src\github.com\huderlem\`
  (see "Language server build" below), and the VS Code extension at
  `D:\Documents\JavaScript Projects\poryscript-language`.
- A local pokeemerald-expansion checkout, for checking Makefile variable
  clashes and as a differential-test corpus:
  `D:\Documents\GBA-ROM-Hacking\pokeemerald`.

## Layout

```
src/        C++ sources (token.h/.cpp, lexer.h/.cpp, ...)
            and poryscript.manifest/.rc, embedded in the Windows tool
tests/      C++ unit tests, one file per source file
tests/fixtures/   golden files for the emitter and parser tests
vendor/     vendored single-header dependencies
```

poryscript-pls has the same layout, next to its Go packages:

```
src/         C++ sources, named after the Go package and file (see STYLE.md),
             and poryscript-pls.manifest/.rc
tests/       C++ unit tests
poryscript/  this repo, as a git submodule
```

## Units

### Phase 0 — Groundwork (poryscript)

| Unit | Scope | Status |
|---|---|---|
| 0.1 | `STYLE.md`: C++ conventions for this codebase | done |
| 0.2 | Extract the emitter test cases into `tests/fixtures/emitter/`; a Go fixture runner reads them from files | done |
| 0.3 | Extract the parser's `TestErrors` cases (input, expected message, line and column positions) into `tests/fixtures/parse_errors/` | done |
| 0.4 | Two Go fixes so the port does not copy quirks: the end-of-input UTF-8 column, and sorting the font ID list in the "unknown fontID" message (that case then becomes a fixture) | done |
| 0.5 | Two more Go lexer fixes: the end column of raw strings, and of numbers starting with `0` | done |
| 0.6 | Differential-test script: run two poryscript binaries over a directory of `.pory` files and diff outputs. The reference is the released 3.6.1 binary, not a local Go build. It only compares output for valid programs, so the unit 0.4 and 0.5 fixes (error text and columns) do not show up | done |

### Phase 1 — Core port (poryscript)

| Unit | Scope | Status |
|---|---|---|
| 1.1 | Build skeleton: `Makefile` targets, vendored json11 and doctest, `.gitattributes` keeping C++ sources LF, CI workflow | done |
| 1.2 | `goutil`: ported Go standard-library helpers (strings, UTF-8, generated Unicode tables, `strconv.ParseInt`, `fmtSprintf`) + tests | done |
| 1.3 | `token` | done |
| 1.4 | `lexer` + tests | done |
| 1.5 | `ast` | done |
| 1.6 | `parse_error` + tests | done |
| 1.7 | `formattext` + font config loading + tests. Comes before the parser, which calls `LoadFontConfig` | done |
| 1.8 | `parser` + tests (may split: top-level statements / expressions and control flow / compile-time switches) | done |
| 1.9 | `emitter` (`chunk`, `branch`, `emitter`) + fixture runner | done |

### Phase 2 — CLI and release (poryscript)

| Unit | Scope | Status |
|---|---|---|
| 2.1 | `main.cpp`: Go-`flag`-compatible argument parsing, config loading, file I/O in binary mode | done |
| 2.2 | Differential run against real project corpora; fix any divergences | done |
| 2.3 | Fix the parser and emitter bugs listed under "Go parser bugs to fix before 4.0.0". After 2.2, because the fixes change output and 2.2 compares against Go | done |
| 2.4 | Release CI for Linux, macOS, Windows; same zip names and contents. Change the version that `-v` prints from `3.6.1` to `4.0.0` here | done |

### Phase 3 — Refactor library (poryscript)

| Unit | Scope | Status |
|---|---|---|
| 3.1 | `refactor` + tests (used only by pls) | done |

### Phase 4 — Playground (poryscript-playground)

| Unit | Scope | Status |
|---|---|---|
| 4.1 | Emscripten build exposing one `compile()` function; DOM code moves to JS; remove Go files | done |

### Phase 5 — Language server (poryscript-pls)

| Unit | Scope | Status |
|---|---|---|
| 5.1 | Build skeleton with poryscript as a git submodule | done |
| 5.2 | LSP structs for the methods in use. Comes before `parse/`, whose files import the `lsp` package | done |
| 5.3 | `parse/` (commands, constants, symbols, tokens, document) + tests | done |
| 5.4 | JSON-RPC transport and single-threaded message loop with client callbacks | done |
| 5.5 | Handlers: lifecycle, document sync, config, caches. Done in one pass with 5.6 and 5.7, because the handlers call each other (`didOpen` runs the diagnostics) and only the whole server can be compared with Go's | done |
| 5.6 | Handlers: completion, definition, signature help | done |
| 5.7 | Handlers: diagnostics, semantic tokens, code actions | done |
| 5.8 | Release CI; same binary names and `-v`; ship as 1.1.0, with release notes that mention the four "Deliberate fixes of Go behaviour in pls" and the new rules for `symbolIncludes` expressions (see "Parsing (unit 5.3)") | done |

### Phase 6 — VS Code extension (poryscript-language): no changes

| Unit | Scope | Status |
|---|---|---|
| 6.1 | No extension changes (decided): verified that the released extension 3.2.0 works with the C++ server; findings and manual trial checklist recorded | done |

### Phase 7 — Cleanup (poryscript)

| Unit | Scope | Status |
|---|---|---|
| 7.1 | Remove Go sources; update README build/install instructions and CHANGELOG; fix the message typos. This file stays for now, see "Open decisions" | done |

## Release builds (unit 2.4)

`.github/workflows/cpp-dev.yml` builds the three zips on pushes to `master` or
`cpp-rewrite`, on pull requests to `master`, and on any tag. On a tag, once
every other job has passed, its `release` job publishes them. `go-dev.yml` was
removed in unit 7.1. Zip names, directory names and file lists are
the same as for 3.6.1.

| Zip | Built with | Runs on | 3.6.1 (Go 1.19) ran on |
|---|---|---|---|
| `poryscript-linux` | `make CXX=g++ LDFLAGS=-static` | x86-64, kernel 3.2 or later, any or no libc | x86-64, kernel 2.6.32 or later |
| `poryscript-mac` | `make CXX="clang++ -arch arm64 -arch x86_64 -mmacosx-version-min=11.0"` | macOS 11 or later, Apple silicon and Intel | Apple silicon only (inferred from the runner image), macOS 11 or later |
| `poryscript-windows` | `make CXX=g++` in MSYS2 UCRT64 | x86-64 Windows 10 or later | Windows 7 or later |

- **Linux**: linked statically with glibc. A default build needs the glibc of
  the machine that built it, and one from Ubuntu 22.04 does not start on 20.04.
  Static glibc's usual problems (`dlopen`, name lookups, iconv, locales) don't
  apply: poryscript uses none of those.
- **Windows**: the UCRT is part of Windows 10. The older systems it can be
  installed on are untested.
- **Unsigned**, as the Go releases were, so Gatekeeper and SmartScreen warn as before.

### Cutting a release

Move this section to a maintainer document when this file is deleted (see "Open decisions").

- **Any tag publishes a normal release, which can become "Latest".** Never push a
  throwaway tag to test the workflow. Push a branch it runs on and use the zips
  attached to the run instead.
- **A tag runs the workflows of the commit it points at.** A Go 3.6.x fix tagged
  on a commit from before unit 2.4 is published by the old Go workflow, and
  could take "Latest" from 4.0.0.

1. Read the README and the CHANGELOG once more. They go into the zips, so
   they have to be right before the tag. Also settle whether `LICENSE.md` and
   `vendor/json11.LICENSE.txt` go into the zips ("Open decisions").
2. In the CHANGELOG, rename `[Unreleased]` to `[4.0.0] - <date>`, add a new empty
   `[Unreleased]` above it, and update the links at the bottom: `[Unreleased]`
   compares from `4.0.0`, and `[4.0.0]`, from `3.6.1`, is new.
3. Push the branch. Check that every job passes, the macOS ones above all, since
   nothing has been tested there. Download the three artifacts from the run's
   page and try them.
4. Merge to `master` with a merge commit; don't squash or rebase, because `STYLE.md`
   and this file point to the Go code in commit 254a3d4,
   whose hash would change (see also "Open decisions"). Remove the `cpp-rewrite` line from the triggers in
   `cpp-dev.yml`, and wait for CI to pass on `master`. If `master` has
   required status checks, take out the ones of the removed Go workflow
   (`Build & Test on ...`) first, or the pull request can't be merged.
5. Tag that commit without a `v`, like the existing tags:
   `git tag 4.0.0 && git push origin 4.0.0`.
6. Wait for the whole run. If a job before `release` fails, nothing has been
   published.
7. Add the release notes on GitHub, and check that the release is marked "Latest".
8. Download each zip from the release and run `-v`.

## Playground build (unit 4.1)

In `~/poryscript-playground`, `make` compiles `main.cpp` and this repo's sources
(`PORYSCRIPT ?= ../poryscript`, without `src/main.cpp` and `src/refactor.cpp`)
into `poryscript.js` and `poryscript.wasm`. `main.cpp` exports one function,
`compile(inputScript, optimize, switches)`, which returns `{output, error}`.
`index.html` holds the DOM code. The only source file changed here is
`src/emitter.cpp`, for speed (see "Compile time" below).

- **Publish after 4.0.0.** The README's steps build from this repo's C++
  sources, which outsiders can't get until the release, and the page says 4.0.0.
- **Emscripten**: 7.0.5, from emsdk.
- **Browsers**: Chrome 95, Firefox 100 or Safari 15.2 at least (Emscripten's
  feature table), because of the legacy form of wasm exception handling, which is
  Emscripten's default. Browsers from 2021 or earlier that ran the Go page may
  not run this one. The standard form needs Chrome 137, Firefox 131 or Safari 18.4.
- **The Go playground was never built from `main.go` alone.** `main.wasm`
  contains a copy of `font_config.json`, and a stash in the Windows checkout of
  this repo shows how: `LoadFontConfig` was edited locally to read it from a
  string. Without it, `format()` knows no widths and never breaks a line.
  `main.cpp` therefore holds the same copy (`getFontConfig`), put straight into
  `parser.fonts`. The font config path stays empty, as in Go, so the config's
  `textReplacements` are not applied, and `std::regex` never runs. The copy has
  to be updated by hand when `font_config.json` changes.
- **Flags**: `-Os` (500 KB against 606 KB for `-O2` and 386 KB for `-Oz`, before
  the font config was added; nesting depth is about the same).
  `-fwasm-exceptions`, because `-fexceptions` calls through JavaScript, which
  makes the file larger and allows only about 250 nested `if`s.
  `-sFILESYSTEM=0`, because nothing reads files (31 KB of JavaScript instead of 78 KB).
- **Size**: `poryscript.wasm` 518 KB (185 KB gzipped) and `poryscript.js` 30 KB;
  the Go `main.wasm` was 4,561 KB (1,233 KB gzipped). Building with another
  `PORYSCRIPT=` path changes the bytes: an `assert` in `json11.cpp` stores its
  file name, whose length moves the data after it. That is harmless.
- **Memory**: steady at 25 MB over 90,000 compiles (measured in review).
- **Compile time**: `checkScriptLabels`, added in unit 2.3, went through every
  top-level statement for every script, so 20,000 small scripts took 9.2 s
  against 0.5 s in Go. It now returns early for a script without labels. In
  node 24, before and after:

  | Scripts | Before | After | After, a label in each |
  |---|---|---|---|
  | 5,000 | 0.59 s | 0.04 s | 0.61 s |
  | 20,000 | 9.2 s | 0.16 s | 10.5 s |
  | 40,000 | 36 s | 0.31 s | 38 s |
- **Stack**: a wasm program has two stacks. `-sSTACK_SIZE=8MB` sets one; the
  browser fixes the other, at about 1 MB in Chrome and node, and that one runs
  out first (from `STACK_SIZE=2MB` up, a larger value changes nothing). So 8 MB native
  depth can't be reached. `-Wl,--stack-first` is needed: with `-Os`, overflowing
  the first stack otherwise overwrites data silently.

  All figures are about right only: they vary with the calling stack and with
  how far the JIT has got. The review measured 9,218 `&&` and 2,578 `||` terms in
  node, and in Chrome 1,500 nested `if`s passing and 1,800 failing.

  | Deepest that compiles, about | Playground (node 24) | Go playground (node 24) | Native, 8 MB | Native, 1 MB |
  |---|---|---|---|---|
  | nested `if` | 1,500 to 2,100 | 4,100 | 4,800 | 590 |
  | nested parentheses | 5,950 | 15,200 | 18,600 | 2,300 |
  | `&&` terms | 10,900 | over 16,000 | over 25,000 | 4,400 |
  | <code>&#124;&#124;</code> terms | 2,900 | 8,900 | 9,200 | 1,130 |
  | `A && B` groups joined by <code>&#124;&#124;</code> | 1,900 | 8,900 | 6,000 | 745 |

  Chrome 159 gave about 1,875 `if`s, 5,900 parentheses and 2,870 `||` terms here. A
  `format()` text of 5,000,000 characters compiles.
- **After an overflow** the page shows
  `Error: the compiler crashed (RangeError: Maximum call stack size exceeded)` and
  loads a fresh module (19 ms in Chrome). Without that, the old one kept working
  through 8 overflows, and from the 9th failed on every script.
- **Checks**: `u41/run.sh` in the session's scratch directory
  (`/tmp/claude-1000/s/039245652374/scratchpad/u41`), which a reboot can clear.
  It compared 89,487 inputs in 538,882 runs. wasm equals the same `main.cpp`
  built with g++ (but see the byte order mark under "Known hazards"), and every
  difference from Go is a bug fixed in unit 2.3 or a listed divergence. The Go
  side had the font config edit; on 67,374 of the runs it gave the same results
  as the shipped `main.wasm`.
- **The Go files are gone**: `main.go`, `go.mod`, `go.sum` and `wasm_exec.js`
  were removed in the unit's commit, after a commit ("Update 3.6.1") that
  recorded Marcus's long-uncommitted state of them. `main.wasm` and
  `main.wasm.bk` were never tracked and were deleted; the harness's copy of
  the shipped `main.wasm` lives only in the scratch snapshot, and the live
  site still serves it until the new page is published.
- **`.gitignore`** covers both build outputs, `*.wasm` and `poryscript.js`.
- **Errors are written with `textContent`.** The Go page used `innerHTML`, so
  a crafted `?code=` or `?switches=` link could run JavaScript in the page
  after a click on Compile (confirmed in Chrome on the old page).

## Language server build (unit 5.1)

Work in `/mnt/d/Documents/GoWork/src/github.com/huderlem/poryscript-pls`, on its
`cpp-rewrite` branch, from WSL. `make` compiles `src/`, the submodule's
`poryscript/src/` without `main.cpp`, and the submodule's `json11.cpp` into
`poryscript-pls`. `make check` runs only the tests in pls's own `tests/`: first the unit tests and then,
except on Windows, the session tests. Without `python3` it runs the unit tests and then fails.
Variables and build directories are the same as here, and `make go` writes the
Go server to `build/poryscript-pls-go`.

- **Submodule**: `.gitmodules` has the GitHub URL, but the commit was fetched from
  this clone. A fresh clone of pls, and its CI, can't check out the submodule
  until `cpp-rewrite` is pushed here, so push this repo first.
- **To use newer poryscript commits**, commit them here, then run this in pls and
  commit the result there:

  ```
  git -C poryscript fetch ~/poryscript cpp-rewrite
  git -C poryscript checkout --detach FETCH_HEAD
  git add poryscript
  ```

  Never edit files inside the submodule.
- **Test** with `make all check STRICT=1 SANITIZE=1`, with `CXX=g++` and with
  `CXX=clang++`, and run `make clean` between the two, because both use the same
  build directory. The Go tests still have to pass too: `go vet ./... && go test ./...`.
- **Windows check**: on a copy of the whole directory under
  `C:\Users\huder\AppData\Local\Temp`, submodule included, with
  `make all check STRICT=1`. In the real directory the build would
  overwrite, and `make clean` would delete, Marcus's Go-built `poryscript-pls.exe`,
  which git ignores. From WSL the output has no `.exe`, so it is safe there.
- **Manifest**: the server gets file contents from the editor, except for the font
  config, which `NewLintParser` opens by the path in the client's settings. Without the UTF-8
  manifest, a path such as `café日/f.json` can't be opened (tried on Windows 11).

## LSP types (unit 5.2)

`src/lsp_*.h`/`.cpp` and `src/lspext_partial.h` hold the part of Go's `lsp` package
that the server uses, 60 structs with JSON. "JSON in pls" in STYLE.md says how they are read
and written. This unit added `jsonParse`, `jsonMarshal`, `jsonStructDecoder` and a few
smaller JSON functions to goutil. They are now in pls's `src/plsutil` (W2).

- **Left out**, because nothing uses it: the types of requests the server doesn't
  handle (hover, references, symbols, rename, formatting, code lens, messages,
  cancel, `SemanticHighlighting*` tokens), the `String()` methods,
  `InitializeParams.Root`, and `SemanticTokensProviderFull.UnmarshalJSON`. So three of
  the four Go tests are not ported: `TestMarkedString_MarshalUnmarshalJSON`,
  `TestHover` and `TestSemanticHighlightingTokens`.
- **The client and the log see decoding errors.** A bad request gets
  `{"code":0,"message":"json: cannot unmarshal ...","data":null}`, and a bad
  notification is written to stderr. The port has the texts of the Go versions up to
  1.23, which built 1.0.14. Newer ones also name embedded structs
  (`Position.TextDocumentPositionParams.position.line`).
- **What the handlers rely on**:
  - `textDocument/codeAction` returns a nil slice, so `"result":null`, when there is
    nothing to convert. Completion and definition always return `[]`.
  - `SignatureHelp{}` is written with `"signatures":null`.
  - Every error reply of the Go server contains `"data":null`.
  - A request with no `params` crashes the Go server (nil dereference in `handle`),
    while `"params":null` works and gives the zero value.
  - The client's replies to the server's own requests are a string or an array, not a
    struct. "JSON in pls" in STYLE.md says how to decode them.
  - `CodeAction.Data` is `nullopt` when missing. Go's `json.Unmarshal` then fails with
    `unexpected end of JSON input`; a `null` gives a zero `codeActionData`.
- **Harness**: `u52/run.sh` in the session's scratch directory
  (`/tmp/claude-1000/s/039245652374/scratchpad/u52`), which a reboot can clear.

### Deliberate fixes of Go behaviour in pls

All four date from 2026-12-26. The release notes of 1.1.0 (unit 5.8) must mention them; pls
has no CHANGELOG file.

1. **A diagnostic with a numeric `code`** (TypeScript's, for example), which made
   `textDocument/codeAction` fail when it overlapped the cursor.
2. **A numeric `workDoneToken`** in `initialize`, `textDocument/definition`,
   `signatureHelp` and `semanticTokens/full`, and a numeric `partialResultToken` in
   `semanticTokens/full`.
3. **Assembly constants and movement actions in a file with CRLF line endings**, which Go doesn't
   find, except on a last line without a line ending. The review found one real project where the
   movement macro file gives 160 commands with LF and 1 with CRLF. All 20 checkouts examined force
   LF for `.inc` files in `.gitattributes`, so it takes a project without that.
4. **A `textReplacements` pattern in the font config that doesn't compile** is shown as an error on line 1 of
   the script. Go ignores the pattern, but in C++ it is a hard error of the parser, which would otherwise leave the script without any
   diagnostics and without a reason. It replaces the script's warnings.

For 1 and 2, the LSP specification declares the fields as `integer | string`, but Go declares
them as strings, so the Go server answers such a message with an error.
`IntegerOrStringFromJson` reads them into a `json11::Json`, which is `""` when missing.
A `bool`, array, object, fraction or integer beyond 64 bits still gives Go's error.

- `diagnostics.go` only writes `Code`, with string literals, and nothing in the server
  reads it or a token, so those lines are ported as they are. A comparison such as
  `Code == "x"` would be false for a number.
- `codeAction/resolve` sends the client's `CodeAction` back, including the diagnostics
  in it, and a numeric `code` stays the same number there.

For 3, `isLineEnd` in `src/parse_commands.cpp` accepts a `\r\n` where Go's `$` accepts only a
`\n`. For any text, `ParseCommands` gives what Go gives after every `\r\n` is replaced with
`\n`. A `\r` without a `\n` right after it, at the end of the text too, is still not a line ending.

For 4, `validatePoryscriptFile` publishes every parser error that is not a `ParseError` this way, with range 0:0 to 0:0,
severity Error, source `Poryscript` and the error's text. The other such errors are ones for which Go crashes (U+FFFD in a script, a negative
`var_name_arg_position`), and with libc++ a pattern that is too complex for a text. Go's parser returns nothing but `ParseError`s,
so Go's own branch for this is never reached.

- The font config is only read for a string or `format()`. A script without one, or with a syntax error before it, gets its usual diagnostics.
- A font config that is missing or is not valid JSON gives no diagnostic, as in Go.

Harmless Go oddities, kept: the `initialize` result contains `"id":0` and
`"tokenModifiers":null`, and `SemanticTokensProviderFull.UnmarshalJSON` stores nothing.

## Parsing (unit 5.3)

`src/parse_*.h`/`.cpp` hold Go's `parse` package. Nothing in it uses poryscript's lexer
or parser: everything is matched against text. This unit added `stringsTrimSpace`,
`bufioScanLines`, `regexpIsWord`, `regexpSkipWord` and `regexpSkipSpace` to goutil. They
are now in pls's `src/plsutil` (W2).

### Regexes

libstdc++'s `std::regex` uses about 320 bytes of stack for each character that a `+` or
`*` matches, and more for each group inside it. libc++ in MSYS2 had no such limit up to
1,000,000 characters. The longest match before a crash, about:

| Expression | Linux, 8 MB | Windows, 8 MB | Windows, 2 MB | Linux, 1 MB |
|---|---|---|---|---|
| `(.+)`, and all of Go's own patterns | 26,000 | 19,700 | 4,900 | 3,200 |
| `((?:(a\|b)\|(c\|(d)\|(x\|(A)))\|z)+)` | 6,200 | 5,000 | 1,230 | 780 |
| `((((((a)?)?)?)?)*)` | 3,400 | 2,600 | 660 | 410 |
| `((((((((((a))))))))))*` | 2,600 | 2,100 | 500 | 310 |

Every pattern but `\w` reaches it: a macro file is matched
as a whole, and a line of a script can have 65,535 bytes.

| Go pattern | In | C++ |
|---|---|---|
| `\.macro[ \t]+(\w+)[ \t]*([ \t,\w:=]*)` | whole file | scan, `findMacros` |
| `(\w+)([:=]?)(\w+)*` | one macro's parameters | scan, `findMacroParameters` |
| `(?m)^[\t ]*(\w+)[\t ]*=[\t ]*([\w\d]+)[\w\t]*$` | whole file | scan, `findAssemblyConstants` |
| `(?m)^[\t ]*(?:create_movement_action)[\t ]* ([\w\d]+)(\s*,[\t ]*([\w\d]*))?$` | whole file | scan, `findMovementActions` |
| `\bconst\s+(\w+)\s*=` | line | scan, `findDefinitions` |
| `\b(script\|movement\|mart\|mapscripts\|text)\s+(\w+)\s*\{`, five patterns in Go | line | scan, `findDefinitions` |
| `^\s*(\w+)\s*(\(\s*(local\|global)\s*\))?\s*:` | line | scan, `findLabels` |
| `\w` | one byte | `regexpIsWord` |
| the `expression` of each `symbolIncludes` setting | line | `std::regex`; a line over 1,000 bytes is skipped |

- The scans take time proportional to the input (5 MB in at most 0.25 s) and have run on
  5 MB with a 1 MB stack. `ParseMiscTokens` with a default expression takes up to 1.2 s for 5 MB.
  `ParseCommands` as a whole can be slower: `parseCommandDocumentation` walks back to the start of
  the line for each macro, as in Go, so many macros on one line take quadratic time (450 KB of
  `.macro a ` on one line: 3.3 s; for 400 KB, 2.6 s in both Go and C++).
- **Skipping longer lines makes a crash unlikely, not impossible.** The Windows build of pls asks for an
  8 MB stack (`--stack` in its Makefile), as Linux gives by default, and at that size every expression
  above has room for twice the 1,000 bytes. An expression with more nested groups, or a
  smaller `ulimit -s`, can still overflow. Other threads can get less, so the message loop runs on
  the main thread.
- The extension's default expressions are `^\s*def_special\s+(\w+)` and six of the form
  `^\s*#define\s+(FLAG_\w+)\s+(.+)`, but users can write their own. No line in the macro
  files, headers and scripts of the decomp projects tried is longer than 388 bytes.
- **What users can notice in their own expressions**: an expression that `std::regex` rejects
  gives no tokens, as an invalid one does in Go, and is logged to stderr, which Go doesn't do. Likeliest is an unescaped `{`, as in
  `^\s*(\w+)\s*{`, which has to become `\{`. `(?i)`, `(?m)`, `(?P<name>...)` and `[[:word:]]` are
  rejected too. libstdc++ accepts `\A`, `\z`, `\pL` and `\Q...\E` but reads them as
  letters, so they match nothing useful. The 1.1.0 release notes
  must say this. `\s` also matches `\v`, and `.` doesn't match a lone `\r`.
  The other differences in "Regexes in `textReplacements`" below apply too, among them
  catastrophic backtracking, which hangs the server: `^((?:\w+\s?)+);$` takes 0.4 s
  on one line of 24 letters and 6.4 s on 28, four times as long for every two more. libc++
  throws instead.
- **A line longer than 1,000 bytes gives no tokens** (accepted 2026-12-26), where Go gives all of them. Its line ending
  doesn't count. The other lines of the file are matched as in Go, with the same line numbers.
  Matching only the start of a long line was tried and rejected: `^.*\s(\w+)`, for the last word
  of a line, then gave a word in the middle.

### For callers

- **Positions are byte offsets**, in `lsp::Position.Character`, in the results and in the
  arguments of `GetTokenAt` and `GetCommandCallParts`. LSP's are UTF-16 code units, and Go
  passes one for the other. After a non-ASCII character on the line, both go wrong.
  Lines and columns count from 0. `ToLocation` ends at the name's length in bytes.
- **Any line and column is safe**: negative ones and ones past the end give `""` or an
  error string.
- **`ParseMiscTokens` can throw**, where Go panics and the server dies: a
  `std::out_of_range` if the expression has no first group, or its first group (or for a
  `define`, its second) is not part of a match. With libc++, also a `std::regex_error` for
  an expression that is too complex. Nothing else exported throws. `getAndCacheMiscTokensInFile` catches it, logs it
  and caches an empty result, or one bad expression would disable all completion.
- **Order**: the package uses no map and no sort, so results are in the order of the text;
  within a line, symbols are in the order of Go's table (script, movement, mart, mapscripts,
  text, label). The server builds maps by name, in which the last one wins. Go's result is
  random only where `server.go` loops over a map; see "Order" in "Server (units 5.5 to 5.7)".
- An empty result is an empty slice in Go too, never nil.
- **Line endings**: the other functions don't depend on them. The ones that go line by line drop one `\r`
  at the end of each, and macros and their documentation end before it.

### Go oddities kept

- An assembly constant followed by a space or a comment, or with a negative value or an
  expression, is not found.
- On the empty line after a file's last newline, `GetTokenAt` and `GetCommandCallParts` look
  at the line before it.
- Reading stops at the first line of 65,536 bytes or more; nothing after it is found.
- `#` and `//` start a comment inside a string too, so signature help fails after `"http://"`.
- `.macro` is also found in a comment. On the first line of a file, a macro in a comment is
  its own documentation.
- A macro parameter written `b = 1` gives two parameters, `b` and `1`.
- `create_movement_action a` can take its `, B` from a later line.
- The `poryswitch` keyword has no `Kind`, unlike the others.

**Harness**: `u53/run.sh` in the session's scratch directory
(`/tmp/claude-1000/s/039245652374/scratchpad/u53`), which a reboot can clear.

## Message loop (unit 5.4)

`src/jsonrpc2.h`/`.cpp` replace the part of `github.com/sourcegraph/jsonrpc2` v0.1.0 that the
server uses, and `src/server_stdio_conn.h`/`.cpp` are `server/stdio_conn.go`.

**Design.** `Conn::readMessages` reads a message, handles it, and reads the next. When a handler
uses `Conn::Call`, that function reads until it has the response with its id, and puts every
request and notification it reads on the way in a queue. `readMessages` empties the queue, in
order, after the handler has returned. So one handler runs at a time, on the main thread, at most
one call to the client is waiting, and the stack doesn't grow with the number of messages.

### Differences from Go

Go handles each message in a goroutine of its own.

- **Order**: replies are sent in the order of the requests, and notifications take effect in the
  order they arrive. In Go both are a race: a completion could be computed before the
  `didChange` that the client sent first, and of two `didChange`s the older one's diagnostics could be
  published last. A client matches replies by id, so it can't depend on Go's order.
- **A slow handler delays everything after it.** What a user can notice is the start.
  `onInitialized` reads every `.pory` file (at most 1,024) with one `poryscript/readfs` each. The extension
  answers with `workspace.openTextDocument`, and for every document that opens, vscode-languageclient 7.0.0
  sends a `textDocument/didOpen` (`DidOpenTextDocumentFeature`), for which the server then
  asks for the settings, parses the file and publishes diagnostics. So behind the files, as many `didOpen`s are
  waiting. Measured with `startup.py`: a completion is requested every 100 ms, and each answer to the
  server takes 5 ms (an assumption; nothing was measured in VS Code). "One at a time" is a scratch copy
  of the Go server without `handleRequests`. In seconds:

  | `.pory` files | Server | Completion wait, median | longest | Last file read | Last diagnostics |
  |---|---|---|---|---|---|
  | 30 | Go | 0.03 | 0.13 | 0.2 | 0.3 |
  | | one at a time | 0.28 | 0.38 | 0.2 | 0.6 |
  | | C++ | 0.01 | 0.11 | 0.6 | 0.6 |
  | 300 | Go | 0.01 | 0.12 | 1.6 | 3.2 |
  | | one at a time | 2.1 | 3.3 | 1.6 | 5.0 |
  | | C++ | 0.01 | 0.11 | 5.0 | 5.0 |
  | 1,000 | Go | 0.01 | 0.12 | 5.4 | 10.8 |
  | | one at a time | 7.0 | 11.2 | 5.3 | 16.5 |
  | | C++ | 0.01 | 0.11 | 16.9 | 16.9 |

  Decided by Marcus (2026-12-26): `onInitialized` calls `handleRequests` before each file, which gives the C++ rows. Since unit 6.1 it also calls it once before the `poryscript/getPoryscriptFiles` request (decided 2026-12-26).
  The cost is that all symbols are known later, after 17 s instead of 5 s for 1,000 files;
  until then completion and go to definition lack those of the files not read yet. Unit 6.1 measured far less of a
  difference with the extension's real client library, because only `poryscript/readfs` takes time there, while `startup.py`
  delays every answer by 5 ms; see "Startup, measured" in "VS Code extension (unit 6.1)". Look at it again only if it
  feels slow in VS Code.
- **A client that never answers a call** stops the server from handling anything else, until the
  input ends. Go loses one goroutine, or more if it holds a mutex. The extension always answers: vscode-jsonrpc
  replies with an error when a handler throws, rejects or doesn't exist, and none of the
  handlers in `extension.ts` waits for the server. The exception would be a
  `workspace.openTextDocument` that never finishes. There is no timeout.
- **A client that writes without reading** can block for good: while the server waits for
  its output to be read, it doesn't read its input. Go goes on reading. Confirmed with 20 requests of 1 MB each.
  This is accepted, without a reader thread, because VS Code is safe: with the extension's own
  vscode-jsonrpc 6.0.0 under Node, 200 requests and notifications of 1 MB, and 5,000 of 20 KB, in both
  directions, went through.
- **The queue has no limit.** 50,000 notifications (105 MB) during one waiting call were handled in
  order, with a peak of 208 MB of memory.
- **The input ends during a call**: the call returns `unexpected EOF`, later ones
  `jsonrpc2: connection is closed`, and queued messages are dropped. Go's process exits at that
  moment, so what its handlers still do or log is a race.
- `"params"` can be missing: it is null, where the Go server crashes if it handles the method.
- An id is kept as a `json11::Json`, so negative ones work, which end the Go server, and integers
  above 2^53 are rounded.
- A null result for `Call` clears the variable; in Go it keeps its value. All of the server's are empty before the call.
- Log lines have no date and time in front.

The same as in Go: the ids of the server's calls count from 0; errors have code 0, the
error text and `"data":null`, except that a client's own error, returned by a handler, keeps
its code, message and data; a response that no call waits for is logged (`jsonrpc2: ignoring response #7 with no
corresponding request`); and the end of the input ends the server with status 0 and no message.

**Malformed input** isn't matched to Go (decided by Marcus, 2026-12-26). Anything that can't be read as a message (a bad header, a
`Content-Length` over 256 MB, invalid JSON, a batch, neither a request nor a response) is logged as
`jsonrpc2: protocol error: ...` and ends `readMessages`, as if the input had ended there. This
includes JSON nested deeper than 200, which Go accepts. The 256 MB are checked before any memory is allocated for
the message, but a parsed one can need about 33 bytes for each byte of its text.

### Go oddities kept

- **`shutdown` and `exit` are not handled.** `shutdown` gets the error `unsupported request method
  'shutdown'`, and `exit` is only logged, so the server goes on until its input ends.
  vscode-languageclient 7.0.0 therefore never sends `exit`: `stop()` waits for
  `shutdown` to succeed first.
- `$/cancelRequest`, `$/setTrace`, `textDocument/didClose` and `didSave` each write
  `jsonrpc2 handler: notification "..." handling error: unsupported request method '...'` to stderr.
- `onInitialized` writes errors to stderr without a newline.

### Session tests

- **Session tests**, in pls's `tests/session/` (105 KB). `fakeclient.py` plays VS Code with the extension: it runs a
  script of steps, answers the server's requests (`poryscript/*`, `workspace/configuration`,
  `client/registerCapability`) from the files in `project/`, and prints every message in both directions, stderr
  and the exit status. `transcripts/` has what the Go server gave, built with Go 1.19.13, whose
  JSON error texts are those of the released 1.0.14.

  | Script | Covers |
  |---|---|
  | `startup` | `initialize`, `initialized` with a `didOpen` for each file the server reads, diagnostics, then completion and semantic tokens |
  | `features` | a line-too-long warning, completion, definition, signature help, semantic tokens, code actions and `codeAction/resolve` |
  | `edits` | opening a `.pory` file, one with a syntax error, a `scripts.inc` and a missing file; `didChange`, changed watched files, changed settings |
  | `errors` | a client without `workspaceFolders`, unhandled methods, `shutdown` and `exit`, bad params, errors from the client |

  - In pls, from WSL: `make check-session`, or `python3 tests/session/fakeclient.py --check SERVER` for another server. `make check`
    includes it, except on Windows, and so do CI's Linux and macOS jobs. `--help` lists the steps and options.
  - Record a transcript from the Go server, never from the C++ one, as long as there is a Go server, and before the Go sources are removed:

    ```
    GOTOOLCHAIN=go1.19.13 make go    # Go downloads that version if it is missing
    cd tests/session
    python3 fakeclient.py ../../build/poryscript-pls-go project scripts/NAME.json > transcripts/NAME.txt
    ```

    Changing a file in `project/` means recording all four again.
  - `--check` runs on a copy of `project/` in the temporary directory, so the path of the checkout can contain spaces.
    When recording, it can't.
  - They also pass on Windows, although `make check` doesn't run them there:
    `python3 tests/session/fakeclient.py --timeout 30 --quiet 1500 --check ./poryscript-pls.exe` from WSL.
  - The order of messages and the ids of calls have to match too, except while `startup` opens files, because Go's order is random
    there. Completion items are sorted.
  - A step for a notification ends after 400 ms without a message. On a slow machine use a longer `--quiet`.
  - The scripts avoid the "Deliberate fixes of Go behaviour in pls", where the output has to differ from Go's.
- **Only in scratch**, `/tmp/claude-1000/s/039245652374/scratchpad/u54`, which a reboot can clear: the eleven sessions these four
  were made from (`session/`), which add a client without any capabilities and the end of the input during a call;
  `startup.py`, which gives the table above; and `run.sh [SESSIONS]`, which compares the C++ layer with the Go library on
  random well-formed sessions.

## Server (units 5.5 to 5.7)

`src/config.*`, `src/server.*`, `src/server_cache.cpp`, `src/server_diagnostics.*` and
`src/server_codeaction.*`. "The server in pls" in STYLE.md has the rules. This unit added
`urlQueryUnescape` to goutil. It is now in pls's `src/plsutil` (W2).

**Checks.** `make check` in pls has the unit tests and the session tests ("Session tests" above).
`/tmp/claude-1000/s/039245652374/scratchpad/u57`, which a reboot can clear, also has:

- `run.sh [FIRST [COUNT]]`, which builds both servers and compares them over generated sessions, from seed FIRST on.
  A class of differences whose name starts with `?` is one that nobody has explained. The last run,
  2,500 sessions with 388,288 requests, had none; 1,426 sessions were fully equal. 128 sessions crashed the Go
  server and none the C++ one.
- `robust.py FIRST COUNT SERVER`, which sends well-formed messages with bad content and looks for crashes and hangs;
  `deep.py SERVER...` for deep nesting and `mem.py SERVER` for memory. With ASan and UBSan, 3,000 sessions of `robust.py` (139,520
  messages) gave no report, crash or hang. Memory was 9.7 MB after 1,000 requests and 9.9 MB after 50,000, and never more than 14.2 MB when it was read.
- `mutate.py COUNT`, which tries 69 mutations of the server. The session tests caught 37, the unit tests 2 more, and 150
  generated sessions 21 more, so `make check` alone misses about a third. Nine survived. Two unit tests written
  afterwards catch five of them, one changes nothing, and three are left: a token defined twice in one file by one `symbolIncludes`
  entry, a line-too-long warning that starts exactly at the limit, and a client that returns more settings than asked for.

The fixture `tests/session/project/data/scripts/broken.pory` has another syntax error than in unit 5.4, because the C++ parser
reports the old one differently (a unit 2.3 fix). All four transcripts were recorded again from Go.

### Order

Go's order is random where it loops over a map. In C++:

- **The completion list** has commands, constants, symbols and `symbolIncludes` tokens, in that order as in Go. Each
  group is sorted by name, and the symbols by file first. VS Code sorts the list itself.
- **A name defined in two files**: go to definition and the color of a semantic token come from the file
  that is open, or else from the one with the lowest URI. In Go it is any of them, at random each time.
- When two command files or `symbolIncludes` entries define the same name, the last one in the settings wins, in Go too.

### Differences from Go

Besides the "Deliberate fixes of Go behaviour in pls", the differences of `symbolIncludes` expressions in "Parsing
(unit 5.3)" and those in "Message loop (unit 5.4)":

- **Newer parser.** The Go server of pls uses a poryscript commit without the unit 0.4 and 0.5 fixes, and the C++ parser has the unit
  2.3 ones too. So columns after non-ASCII text, some error messages and some valid scripts differ. For example,
  `format("a", fontId="x", ...)` after a positional font id now gives `duplicate parameter 'fontId'`.
- **After a bad `textReplacements` pattern** (fix 4), `didOpen` and `didChange` don't ask for the macro files, because
  only the warnings need them. The next request that needs them does.
- **Where Go crashes, C++ goes on**, and the client gets an ordinary error reply:
  - U+FFFD in a script: the error is shown on line 1, and there is an error for semantic tokens and code actions.
  - A negative `var_name_arg_position` in the command config: an error on line 1 of a script that uses the command, with the
    standard library's text.
  - A `symbolIncludes` expression without a first group, or whose group is not part of a match: no tokens from that file, and one line
    in the log.
  - A request without `params`.
  - A message that arrives right at the start, before Go has set `s.connection` (1 of 2,500 sessions).
- **Nesting** beyond the limits in "Deep nesting overflows the stack" crashes the server, where Go goes on. 4,500 nested
  `if`s and 17,000 parentheses work on Linux.

### Windows

Drive-letter URIs (`file:///c%3A/...`, as VS Code sends them, and `file:///c:/...`) work the same as in Go: 160 generated sessions with the
Windows builds of both servers gave only the differences above. The server never turns a URI into a
path; it unescapes it and sends it back to the client, or uses it as a key.

### Go bugs kept

They are not fixed. The first five can be noticed by a user.

1. **URIs are unescaped more than once**, so a file whose path contains `%` or `+` is not read: the client is asked for
   an empty URI, or for one with a space. The URIs in the server's results are unescaped too, which makes `#`, `?` and `%` ambiguous.
2. **A `.pory` file changed on disk keeps its old text and symbols.** `clearWatchedFileCaches` leaves out documents, symbols
   and constants, and `didOpen` doesn't read the file again. A `didChange` does.
3. **An unknown `targetStyle` in `codeAction/resolve` replaces the string with nothing.** The server itself only sends
   0, 1 and 2.
4. **Converting all strings takes quadratic time**, because `refactor` splits the whole file again for every string. In C++ it takes
   2.3 times as long as in Go, because it copies the lines: 0.03 s for 500 strings (26 KB), 0.5 s for 2,000 (108 KB; Go 0.2 s) and 7.4 s for
   8,000 (438 KB; Go 3.2 s). `refactor.cpp` could split it once.
5. **A string whose text is the name of a command or symbol is colored** like that command or symbol.
6. **The command config is read again for every validation**: `cachedAutovarCommands` is never written.
7. **`getCommands` runs for every command statement**, and asks the client for the files again each time if it can't cache
   them, after an error for example.
8. `cachedMiscTokens` has the URI and the expression as its key, so clearing it by URI does nothing, and two settings that
   differ only in `type` share the first one's result.
9. Settings are cached under both the escaped and the unescaped URI, so the client is asked twice.
10. Signature help and semantic tokens read a file that isn't cached, but don't cache it.

## Release builds of pls (unit 5.8)

pls's `.github/workflows/cpp-dev.yml` follows this repo's ("Release builds (unit 2.4)"): it builds
the three files on pushes to `master` or `cpp-rewrite`, on pull requests to `master` and on any tag, and on a
tag its `release` job publishes them once every other job has passed. `go-dev.yml` no longer runs on
tags or publishes. The Makefile needed no change.

| File | Built with | Runs on | 1.0.14 (Go 1.23) ran on |
|---|---|---|---|
| `poryscript-pls-linux` | `make CXX=g++ LDFLAGS=-static` | x86-64, kernel 3.2 or later, any or no libc | x86-64, kernel 2.6.32 or later |
| `poryscript-pls-mac` | `make CXX="clang++ -arch arm64 -arch x86_64 -mmacosx-version-min=11.0"` | macOS 11 or later, Apple silicon and Intel | Apple silicon only (inferred from the runner image), macOS 11 or later |
| `poryscript-pls-windows.exe` | `make CXX=g++` in MSYS2 UCRT64 | x86-64 Windows 10 or later | x86-64 Windows 10 or later |

They are bare executables with the same names as before, not zips, and unsigned as before.

**What the extension relies on** (3.2.0, `client/src/env.ts`, `net.ts` and `util/version.ts`):

- At every start it lists the releases of `huderlem/poryscript-pls` and takes the highest one whose *title* is
  `1.x.y`. A pre-release counts too; a draft isn't visible to it. **A release without a title breaks the extension for
  everyone**, whatever its version (`release.name.split` on `null`), so the workflow always sets it.
- That release must already have the three files, or the extension fails to start with `Bad release`. The
  workflow uploads them before it publishes.
- It runs the installed file with `-v` and offers a download if the output differs from the title. The
  workflow therefore checks on a tag that `-v` prints the tag, so a tag such as `v1.1.0` fails before publishing.
- It makes the file executable, and starts it without arguments, over stdin and stdout.
- An installed file that can't start stops the extension with an error, before it offers a newer one. Intel Mac
  users who have the arm64-only file must delete `~/.local/bin/poryscript-pls-mac` first.
- **On an arm64 VS Code it doesn't work at all**, on any system. `activate()` first evaluates
  `path.join('poryscript-pls', getPlsDebugBinaryName())`, and that function returns `undefined` on arm64, so it always throws a
  `TypeError`, whether or not `languageServerPoryscript.poryscript-pls.path` is set. `getServer`, with its "We don't ship
  binaries for your platform yet" message, is never reached. The extension is not changed (decided), so on
  a Mac the server still needs an x86_64 VS Code, although its file is universal from 1.1.0 on. There is no arm64 file for Linux or Windows, as before.

### Cutting a pls release

Move this section to a maintainer document in pls when this file is deleted (see "Open decisions").

- **Publishing is the rollout.** Every user of the extension is offered the new version at the next start. The extension
  itself gets no update for this rewrite.
- **Never push a throwaway tag**, not even to test the workflow. A tag equal to the version that `-v` prints publishes a
  release, which is offered to every user; any other tag fails in `package`. Push a branch the workflow runs on and use the files attached to the run instead.
- **Don't publish the release on GitHub's release page.** It would have no files, so the extension
  fails to start for everyone who isn't on that version yet, and the workflow refuses to add them to a published release. If it
  has happened, turn the release back into a draft at once, and let the workflow (re-)run. Push the tag with git. A draft is fine.
- **Never re-run the workflow after the release is published.** A repaired build is a new version. The `release` job
  fails on a published release without changing it.
- **A tag runs the workflows of the commit it points at.** On a commit from before unit 5.8, any tag is published, by
  the old Go workflow.

1. Push poryscript's `cpp-rewrite`. Until then nobody, CI included, can check out the submodule. Then push pls's
   `cpp-rewrite`, and check that every job passes, the macOS ones above all.
2. Release poryscript 4.0.0 ("Cutting a release" above).
3. In pls, move the submodule to the commit of poryscript's `4.0.0` tag, commit that, push it, and check the jobs again. It has to be a commit that
   stays reachable: after a squash merge and the deletion of `cpp-rewrite`, one from the branch would not be.
4. Download the files from that run's page and try them in VS Code, by setting
   `languageServerPoryscript.poryscript-pls.path`: go through the checklist in "VS Code extension (unit 6.1)". On Linux and macOS run `chmod +x`
   on them first, and on macOS `xattr -d com.apple.quarantine`. On a Mac this takes an x86_64 VS Code.
5. Merge to `master`, remove the `cpp-rewrite` line from the triggers in `cpp-dev.yml`, and wait for CI to pass on `master`.
6. Check that `./poryscript-pls -v` prints the new version, then tag that commit without a `v`:
   `git tag 1.1.0 && git push origin 1.1.0`.
7. Wait for the whole run. If a job before `release` fails, nothing has been published.
8. Add the release notes below on GitHub, leave the title as `1.1.0`, and check that the release is marked "Latest".
9. Start VS Code without the custom path, accept the download, and open a `.pory` file ("With the published 1.1.0" in the checklist).

**If a release is bad**, publish a fixed one as 1.1.1 or later. Never rebuild 1.1.0: the extension compares only the
version, so those who have the bad 1.1.0 would not be offered the new one. Deleting the release is the last resort. The
extension then offers the highest one left, 1.0.14, whose macOS file is arm64-only (inferred, see the table): on an Intel Mac it would replace a
working server with one that can't start.

### Release notes for 1.1.0 (draft)

pls has no CHANGELOG, so they only go on GitHub's release page.

> The language server has been rewritten in C++. It does the same as before, apart from what is listed here.
> The VS Code extension offers the update by itself.
>
> **Requirements**
> - Windows 10 or later (64-bit), macOS 11 or later, or any 64-bit x86 Linux.
> - The macOS version now runs on both Apple silicon and Intel. If the extension doesn't start after
>   this update, on any Mac, delete `~/.local/bin/poryscript-pls-mac`, restart VS Code and accept the download. (If you have set
>   `XDG_BIN_HOME` or `XDG_DATA_HOME`, the file is in `$XDG_BIN_HOME` or `$XDG_DATA_HOME/../bin` instead.)
> - The extension does not support the arm64 version of VS Code, on any system. On an Apple silicon Mac, use the Intel (x86_64) version of
>   VS Code.
>
> **Fixed**
> - Converting strings with a code action no longer fails when another extension reports a problem with a numeric code at the cursor.
> - Editors that send numeric progress tokens now work.
> - Constants and movement commands are now found in assembly files with Windows (CRLF) line endings.
> - An invalid `textReplacements` pattern in the font config is now shown as an error on the first line of the script. It was silently ignored before.
>
> **Changed**
> - Scripts are checked by the parser of Poryscript 4.0.0, so some errors differ from those of older versions.
> - If a name is defined in several files, "go to definition" now always picks the same one: the file that is open, or
>   else the first by path. Before, it was a random one.
>
> **If you changed the `symbolIncludes` setting**, check your expressions. The default ones work as before.
> - They now use the ECMAScript syntax of C++'s `std::regex` instead of Go's RE2. For example, literal `{` and `}` must be
>   written `\{` and `\}` (`\\{` and `\\}` in `settings.json`), and `(?i)` and `(?P<name>...)` are not supported.
> - An expression that is not valid finds nothing, and is reported in the "Language Server Poryscript" output panel.
> - `\A`, `\z`, `\pL` and `\Q...\E` are not supported either, but on Windows and Linux they may **not** be reported: the expression just finds
>   nothing. Use `^` for `\A` and `$` for `\z`, list the letters you need instead of `\pL` (`[A-Za-z]`), and put a `\` before each
>   special character instead of using `\Q...\E`.
> - Repetition inside repetition, as in `((\w+\s?)+)`, can be very slow, and the server does nothing else in the meantime.
> - Lines longer than 1,000 bytes are skipped.
> - `\s` also matches a vertical tab.
>
> **Known limits**
> - In very large projects (many hundreds of `.pory` files), it can take longer than before after startup until the
>   symbols of all files are known. The editor stays responsive in the meantime.
> - A script with thousands of nested statements or parentheses can crash the server.

### Left for later units

- After the 1.1.0 tag, in pls: the Go sources and `go-dev.yml`; the README's Go workflow and codecov badges, its paragraph about the Go
  version and its "Notes". Its "Testing with the Poryscript VS Code Extension" tells people to edit paths into `extension.ts`;
  setting `languageServerPoryscript.poryscript-pls.path` is enough.
- **The `symbolIncludes` expression rules are only in the 1.1.0 release notes** (decided 2026-12-26: not added to pls's README).

## VS Code extension (unit 6.1)

**The extension is not changed for this rewrite** (decided by Marcus): the released 3.2.0 downloads the server while it runs, so it needs no new version.
Its repository is `/mnt/d/Documents/JavaScript Projects/poryscript-language` and belongs to another maintainer.

**Checked** with the unmodified code of 3.2.0, compiled and run in node with its own vscode-languageclient 7.0.0 and a stand-in for `vscode`, on Linux and
Windows: first install, the update from 1.0.14, Skip and the custom path. Completion, go to definition, signature help, semantic tokens, diagnostics and code actions
agree with the Go server's on the project in `tests/session/project`, apart from the order of the completion list and the case of a drive letter. It also works on Windows with a space or a
non-ASCII character in the project's path. VS Code itself was not used.

**How 3.2.0 gets and starts the server.** If `languageServerPoryscript.poryscript-pls.path` is set, it starts that file and never asks GitHub. Otherwise see "What the
extension relies on" in "Release builds of pls (unit 5.8)". A new version is written over the installed file, in `~/.local/bin` on Linux and macOS
(or `$XDG_BIN_HOME`, or `$XDG_DATA_HOME/../bin`) and `%LocalAppData%\poryscript-pls` on Windows.

| VS Code | Downloads | Custom path |
|---|---|---|
| Linux, x64 or ia32 | `poryscript-pls-linux` | works |
| macOS, x64 | `poryscript-pls-mac` | works |
| Windows, x64 or ia32 | `poryscript-pls-windows.exe` | works |
| any system, arm64 | nothing: `activate()` throws a `TypeError` | the same `TypeError` |

The platforms and architectures other than Linux x64 and Windows x64 were faked, and Windows ia32 is only read from the code.

- **Settings**: the names and types in the extension's `package.json` are the ones `src/config.cpp` reads. The server's own `symbolIncludes` default is
  empty, as in Go, and is only used for a client that can't be asked for settings.
- **Log**: the server's stderr goes to the output channel "Language Server Poryscript", so a rejected `symbolIncludes` expression shows up there.
  `workspace/didChangeWorkspaceFolders`, which the client sends at every start, logs one harmless "unsupported request method" line, as in Go.
- **`shutdown` fails**, as in Go, so `client.stop()` is rejected. The server ends when its input is closed.
- The harness is in `/tmp/claude-1000/s/039245652374/scratchpad/u61/h`, which a reboot can clear.

### Known extension issues, not changed (decided)

- **An arm64 VS Code can't use the extension at all**, on any system, even with the custom path (`TypeError`, above). The universal macOS file doesn't help there.
- **An update overwrites the installed file in place, and a file that can't run is never repaired.** The extension runs the installed file with `-v` before it
  offers a download, so if that fails, every start fails until the user deletes the file. This hits a download that breaks off midway (reproduced on
  Linux), an Intel Mac with 1.0.14, and any Mac that refuses a signed file changed in place (known from Apple's documentation, not tried). If
  another window runs the server, the update fails and the old file stays (`ETXTBSY` on Linux, `EBUSY` on Windows).
- **The path of the installed server isn't quoted** in `exec(dest + ' -v')`, so a space in it, such as in a Windows user name, breaks every start after the
  first. Reproduced on Linux; not tried on Windows. The custom path avoids it.
- When GitHub can't be reached, or lists no 1.x release, the extension doesn't start, even with a server installed. The custom path avoids it.
- The message for platforms without a file still says to run `go build`. No architecture that VS Code supports reaches it, because of the `TypeError`.
- The extension's `poryscript-pls` submodule still points at the Go server, 02c8f7c, so debug builds from it keep building the Go server of that commit.

### Startup, measured

With the same setup; the stand-in for `vscode` reads files directly from
disk. Seconds after the client is ready; a completion is requested at once and then every 100 ms. Repeated runs differed by up to
0.3 s for 1,000 files on Windows, and by up to 0.1 s otherwise.
"Large headers" has 3 scripts and 1.3 MB of constants.

| Project | Server | First completion | Completion wait, median | Last file read | Last diagnostics |
|---|---|---|---|---|---|
| 3 files, Linux | Go / C++ | 0.01 / 0.01 | 0.00 / 0.00 | 0.01 / 0.01 | 0.01 / 0.01 |
| A real one, 50 files, Linux | Go / C++ | 0.03 / 0.21 | 0.01 / 0.01 | 0.32 / 0.49 | 0.46 / 0.49 |
| 300 files, Linux | Go / C++ | 0.01 / 0.02 | 0.00 / 0.00 | 0.19 / 0.21 | 0.20 / 0.22 |
| 1,000 files, Linux | Go / C++ | 0.01 / 0.04 | 0.01 / 0.01 | 0.62 / 0.63 | 0.63 / 0.63 |
| 300 files, Windows | Go / C++ | 0.01 / 0.04 | 0.00 / 0.00 | 0.41 / 0.45 | 0.41 / 0.45 |
| 1,000 files, Windows | Go / C++ | 0.01 / 0.09 | 0.01 / 0.01 | 1.24 / 1.39 | 1.24 / 1.39 |
| Large headers, Windows (one run) | Go / C++ | 0.13 / 0.16 | 0.04 / 0.06 | 0.09 / 0.31 | 0.02 / 0.31 |

- **The client library takes 0.2 to 0.3 ms to answer a `poryscript/readfs`** (median), and the other requests need no waiting. What VS Code's own
  `workspace.openTextDocument` adds is **not measured**. With 5 ms added to it, the last of 1,000 files is read after 6.2 s in C++ and 5.8 s in Go,
  not the 16.9 s and 5.4 s of `startup.py`. The longest completion wait was then 0.09 s in C++ and 0.05 s in Go (`startup.py`: 0.11 s and 0.12 s).
- **"First completion" measures responsiveness, not completeness.** It has only the items known so far: 44 in the generated projects,
  against 2,131 (300 files) and 7,031 (1,000 files) at the end.
- **The 0.21 s of the real project is the wait for the list of files.** The server asks for it with `poryscript/getPoryscriptFiles`, and handles nothing else until
  the answer comes, which took the stand-in 0.2 s for that directory tree. The open file's `didOpen` and the first completion wait in the queue; Go handles
  them meanwhile. The first `handleRequests` comes only after the answer. The headers are not the cause: without any `symbolIncludes` it is still
  0.20 s. In VS Code the answer takes as long as `workspace.findFiles`, which is not measured. In a scratch copy, a
  `connection->handleRequests()` before that call brought the first completion to 0.02 s; what arrives during the call still waits (0.12 s at most).
- All of this holds for the client library only, until step 2 of the checklist has been done in VS Code.

### Checklist for the trial in VS Code

All with the released extension 3.2.0.

**Before publishing 1.1.0**, on Windows with a real project and the custom path:

1. Take the file from pls's CI run, or build pls in a copy of its directory ("Language server build"), and set `languageServerPoryscript.poryscript-pls.path` to it.
   Reload. No download is offered, and `poryscript-pls` runs from that path (Task Manager, "Command line").
2. Open the largest project available and a `.pory` file at once. Completion, colors and errors should appear without a noticeable wait. Set
   `languageServerPoryscript.trace.server` to `messages`: the output channel "Language Server Poryscript" then shows `Sending response 'poryscript/readfs - (n)'.
   Processing request took N ms`, the figure that is missing above, and the same for `poryscript/getPoryscriptFiles`, for which the first completion waits.
3. Try completion, Ctrl+click on a script and on a flag, the hint after `applymovement(`, and the light bulb on a string. Type an error and
   remove it again: the diagnostics must follow while typing.
4. Put `{"pattern": "(", "replacement": "", "regex": true}` into `textReplacements` of a *copy* of the font config. Point `fontConfigFilepath` at the
   copy, and edit a script with a string. The error must be in the Problems panel at line 1; note whether a squiggle shows too, because its range is empty.
5. Add a `symbolIncludes` entry with the expression `^\\s*(\\w+)\\s*{`. The output channel must say `Failed to compile the symbolIncludes expression`.
6. Repeat step 3 in a project whose path has a space, and in one whose path has a non-ASCII character. (Both work with the stand-in on Windows.)
7. Close the window. No `poryscript-pls` process may be left after a few seconds. The server rejects `shutdown`, as Go's does, so it only ends when its input is closed.

**With the published 1.1.0:**

8. Remove the custom path and start with 1.0.14 installed. Accept the download; it must not be offered at the next start. Repeat step 3 briefly.
9. **The riskiest trial**: in an x86_64 VS Code on an Apple silicon Mac, take the update from 1.0.14 to 1.1.0, then restart
   VS Code. The extension writes over the installed file. If macOS refuses the result, `poryscript-pls-mac -v` fails at every start, before any offer, until the
   user deletes the file. **Imitate it before publishing**, in a terminal: run the installed 1.0.14 with `-v`, then
   `cat NEW > ~/.local/bin/poryscript-pls-mac` (not `cp` or `mv`), and run it with `-v` again. If it is killed, every such user needs the advice in the release notes about
   deleting the file.

## Known hazards

- **CLI flags** must match Go's `flag` package: `-optimize=false`, `-lm=false`,
  repeated `-s K=V`, single or double dash.
- **Windows newlines**: stdout and files must be in binary mode so `\n` is not
  rewritten to `\r\n`.
- **UTF-8 positions**: the lexer tracks byte and UTF-8 character columns; pls
  depends on both.
- **Error text**: `PORYSCRIPT ERROR: ...` messages stay identical, except for the
  typos fixed in unit 7.1 (parser bug 7 below).
- **JSON decoding**: Go matches keys case-insensitively and rejects wrong
  types; json11 does neither by default. Error text will differ. json11 also
  truncates `2.9` to 2, reads a string or boolean as 0, cannot tell `1.0`
  from `1`, is undefined for numbers that do not fit an `int`, keeps both of
  `{"n":1,"N":2}` (Go: last wins), and rejects nesting deeper than 200.
  For duplicate keys, Go merges objects, reuses array elements, and keeps an
  earlier string, number or boolean when a later value is `null`; json11 keeps
  one value only. Go replaces lone surrogates and invalid UTF-8 in strings with
  U+FFFD; json11 keeps the bytes. pls's `jsonParse` does what Go does.
  `tests/json11_test.cpp` records the behaviour the port relies on.
- **JSON in pls** (unit 5.2). What is left of the differences above, none of which a
  known editor triggers:
  - `1.0` and `1e2` are accepted for an integer; Go returns an error.
  - Of several keys for one field, only one is used: the last with the exact name, or
    else the first in byte order. Go merges them all.
  - An integer beyond 32 bits becomes the nearest `int`, where Go keeps it. It is
    not an error, because another extension's diagnostic could end at a column such
    as `9007199254740991`, and Go accepts that.
  - A 64-bit unsigned number above 2^53 is rounded, as it is in JavaScript.
  - The first integers past the 64-bit limits (`9223372036854775808` and
    `-9223372036854775809` for an int, `18446744073709551616` for an unsigned one) are
    accepted as the limit; Go returns an error. As doubles they are the same.
  - `-0` is accepted as 0 for an unsigned field or an `ID`; Go returns an error.
  - A negative difference or length in the semantic tokens, which Go wraps to 64 bits, is
    written `1.8446744073709552e+19`, not `18446744073709551615`. Both are the same
    double, but a client with a strict integer parser could treat them differently.
  - Keys are matched with ASCII case folding only, so `ſ` (U+017F) doesn't match `s`, nor
    the Kelvin sign (U+212A) `k`, as they do in Go. See the decision log, 2026-12-21.
  - A number too large for a `double`, `1e999`, is infinite and written as `null`;
    Go returns an error, or in `CodeAction.Data` keeps the text.
  - `CodeAction.Data` keeps its value but not its text: numbers are respelled, and
    invalid UTF-8 and lone surrogates become U+FFFD already here.
  - Error texts: with several errors, the port reports the first in the order of the Go
    struct, or of the sorted keys inside `WorkspaceEdit.changes`, not of the message. An
    unnamed struct type is written `struct { ... }`, and a number as json11 prints it.
    Syntax errors have json11's text.
  - Nesting deeper than 200 is a syntax error; Go allows 10,000.
- **Unicode**: the lexer accepts any non-ASCII character in identifiers, except
  a short list of invisible ones, where Go accepts only Unicode letters. The port first carried generated tables to match
  Go; W1 removed them (see "Warts").
- **`strconv.ParseInt` base-0 rules** (`0435` octal, `09` an error) and its
  user-visible error text.
- **OS error text** (`open x: no such file or directory`) matches Go on Linux.
  On Windows the port prints the C runtime's text where Go prints the system's
  (`The system cannot find the file specified.`); the exit status and stdout
  are the same. `tests/difftest.sh --ignore-error-text` exists for this.
- **Non-ASCII command-line arguments on Windows**: `src/poryscript.manifest`
  sets the tool's code page to UTF-8, so `-i 日本.pory`, `-s V=é` and line
  markers match Go. Windows versions before 10 1903 ignore the manifest;
  there, arguments arrive in the ANSI code page, a `-s` value with non-ASCII
  characters does not match a UTF-8 script, and file names outside the code
  page cannot be opened. Not tested on such a system.
- **Non-ASCII text written straight to a Windows console** (not a pipe or a
  file) shows as garbage under code page 437, where Go shows it correctly:
  `é 日本` appears as `├⌐ µùÑµ£¼`. The bytes are the same UTF-8.
- **Other CLI differences from Go**: the text after
  `Failed to load command config file: ` comes from json11, not
  `encoding/json`; an unprintable non-ASCII character in a flag error is
  printed raw where Go writes `\u00a0`; `-o /dev/full` with empty output exits
  0 where Go exits 1; a file-size limit kills the port with SIGXFSZ where Go
  reports `file too large`; with SIGPIPE ignored by the parent and the reader
  gone, Go dies from the signal and the port exits 0; `""` inside a quoted argument is split differently by
  the Windows C runtime.
- **Non-blocking stdin or stdout** (an `O_NONBLOCK` pipe): Go waits; the port's
  stdio gets `EAGAIN`. On stdin it fails with
  `read /dev/stdin: resource temporarily unavailable`. On stdout with a slow
  reader it stops after the pipe buffer (65,536 bytes) and still exits 0,
  which is silent truncation. Not expected from a Makefile; `-o` is unaffected.
- **`LDFLAGS` from a parent make**: pokeemerald's Makefile sets
  `LDFLAGS = -Map ...` for its own linker. If the user also has `LDFLAGS` in
  the environment, make exports that value to this Makefile and the link
  fails. pokeemerald's other tool Makefiles use `$(LDFLAGS)` the same way.
- **UTF-8 columns count code points**, not bytes and not UTF-16 units. pls
  passes them to the editor as LSP character offsets, which are UTF-16 by
  default; that mismatch for characters outside the BMP exists today and the
  port must not change it by accident.
- **Lexer oddities the port reproduces on purpose**: a valid U+FFFD character
  is rejected as invalid UTF-8; a NUL byte is treated as end of input but
  lexing continues past it, and the end-of-input token it produces is placed
  after the NUL; a lone `\r` is whitespace but not a line break. Two more went away with W7: the
  wrong position in the invalid-UTF-8 error after a newline, and the wrong start
  byte column of an illegal multi-byte character.
- **Static initialisation order**: MSYS2's clang++ initialises `inline` header
  constants out of order across files, which emptied the `keywords` table. Header
  constants are `static const` instead; see "Types and values" in `STYLE.md`.
- **Regexes in `textReplacements`**: 4.0.0 uses `std::regex` (ECMAScript), not
  Go's RE2. The README's "Regular Expression Patterns" has what users need. See
  `regexp` in `STYLE.md`. Tested with libstdc++ 11 and libc++ 14; Apple's
  version is untested. Users can hit these differences:
  - Patterns match bytes, so `.` or a class such as `[é]` can split a UTF-8
    character, and `é+` repeats only its last byte (write `(?:é)+`). An empty
    match between its bytes, such as one of `\B`, is skipped.
  - A pattern that can match empty text matches in more places than in Go. See W8
    in "Warts".
  - `(?i)`, `(?m)`, named groups and an unescaped literal `{` are errors. The
    error text comes from the platform's standard library.
  - libstdc++ rejects `[a-é]`; libc++ accepts it bytewise. libstdc++ accepts
    `\A`, `\z`, `\pL` and `\Q...\E`, but reads the escapes as plain letters (`\A`
    matches an `A`); libc++ rejects them. libc++ also rejects a literal `}` or
    `]`, `[]a]` and `\_`.
  - libc++ misses an empty match of `$` or `\b` at the end of the text.
  - Any repetition (`a+`, `.*`, `(?:a|b)*`) over a run of tens of thousands of
    matching characters (thousands with a 1 MB stack) overflows the stack in
    libstdc++'s recursive matcher.
  - libc++ throws `std::regex_error` at match time for a pattern it finds too
    complex (`(a+)+b` on 18 `a`s); libstdc++ backtracks exponentially instead.
    `main` catches it. The pls handlers catch
    `const std::exception&`, not only `ParseError`, for this and
    for the bad-pattern error below.
- **Bad `textReplacements` patterns**: a regex that fails to compile is a hard
  error (`PORYSCRIPT ERROR`, exit 1) as soon as the font config is loaded, in
  lint mode too. Go 3.6.x is left as it is: it warned at most once, exited 0, and
  inserted the bad rule's replacement around every character of the strings
  after the first `format()`. Patterns that only Go accepts (`(?i)x`, an
  unescaped `{`) now stop the build.
- **Negative `var_name_arg_position`**: Go panics with a stack trace and exit
  code 2. The port throws a `std::out_of_range`, which `main` reports as
  `PORYSCRIPT ERROR` (exit 1); its text comes from the standard library.
- **Unchecked boolean operator as a right operand**: Go lets
  `if (flag(X) || flag(A) && flag(B) | flag(C)) { a }` through and then panics
  with a nil dereference (exit 2). Since unit 2.3 the port's parser reports it
  as an error, so the emitter never sees such an expression and has no check
  of its own.
- **Deep nesting overflows the stack.** Go's stacks grow; C++'s do not. With a
  1 MB stack the parser segfaults at about 590 nested `if`s, 2,300 nested
  parentheses in a condition, 4,400 `&&` terms, 1,130 `||` terms, or 745
  alternating `A && B || A && B ...` groups; with 8 MB at about 4,800, 18,600,
  over 25,000, 9,200 and about 6,000 (g++ 11, `-O2`). The native Windows build
  (g++ 14.2) compiles 1,350 nested `if`s; the others were not measured there.
- **Playground differences from Go** (unit 4.1): invalid UTF-8 (typing U+FFFD is
  enough) shows an error, where Go panicked and the page stayed dead until a
  reload; a byte order mark at the start of an output of 16 bytes or less is
  kept, where Go dropped it; a lone UTF-16 surrogate in the switches field is
  shown as three U+FFFD, not one.
- **A `Parser` is single-use after an error.** `breakStack` and
  `continueStack` are never reset, in Go or in C++. In Go the abandoned loop
  node stays alive; in C++ it has been freed, so calling `ParseProgram()` again
  on a parser that threw can leave `ScopeStatment` dangling. Nothing in this
  repo reuses a parser; pls builds a new one for every parse.
- **`refactor` panics in Go for some arguments; the port throws.** The pls
  server catches `const std::exception&`. No token lexed from the content
  passed with it did this in the differential run (33,535 scripts, of which the
  lexer accepted 32,353).
  - `IsFormatStringToken`: an index of 2 or more that is greater than the number
    of tokens (`std::out_of_range`).
  - `ExtractTokenSourceText`, when both lines exist (`std::out_of_range`): a
    negative start or end column, or, for a token on one line, a start column
    after the end column once both are limited to the length of the line.
  - `ComputeConversionIndent`, unless the target is single-line: a line number
    below 1 (`std::out_of_range`), or a start column below 0 for concatenated or
    below -1 for auto (`std::length_error`). For auto, -1 gives an empty string.
- **`refactor` oddities**: converting a string can change its text. See "Go
  refactor bugs" below.
- **A bare `go build` in pls writes the same file as `make`** on each platform, so
  `make` can then take the Go binary for its own. Use `make go`.
- **Regexes in pls**: the `symbolIncludes` expressions in the user's settings are now
  ECMAScript, not RE2. See "Parsing (unit 5.3)".

## Go parser bugs to fix before 4.0.0

The section title is referred to by unit 2.3; it covers the parser bugs here
and the emitter bugs listed after them.

Found while porting `parser.go` (unit 1.8). The port reproduces each one on
purpose, so that it stays byte-identical to Go until unit 2.2 has run. Marcus
decided on 2026-12-23 to fix them for 4.0.0 in unit 2.3, not during the port.
Each fix needs a test and a CHANGELOG entry; pls shares the parser, so check
its behaviour too. Go 3.6.x stays as it is.

1. **Wrong precedence of `||` after `&&`.** The most serious of these: real
   scripts are miscompiled. Two forms, both confirmed:
   - `flag(A) && flag(B) && flag(C) || flag(D)`, with no parentheses, parses as
     `(A && B) && (C || D)`. Run through the Go CLI with A unset and D set, the
     script returns without reaching the body. After `A && B`, a following `&&`
     parses everything to its right with `parseBooleanExpression(false, ...)`
     (`parser.go:1901`).
   - `flag(A) && (flag(B)) || flag(C)` parses as `A && (B || C)`.

   `A && B || C`, `A && B || C && D`, `(A) && B || C` and `A || B && C` parse
   correctly. A fix must cover both forms. Fixed in unit 2.3.
2. **Text `poryswitch` loses the string type on the `_` fallback.** With
   `_: ascii"foo"` selected as the fallback, the text gets the `ascii`
   terminator but an empty `StringType`. Fixed in unit 2.3.
3. **Tokens that are never checked.** `flag(A) && flag(B) foo flag(C)` is
   accepted, with the token type `IDENT` stored as the operator. `switch (var(X) foo {` is
   accepted with any token in place of `)`. Fixed in unit 2.3.
4. **Duplicate `format()` parameter not reported.** The second unnamed
   parameter is not recorded as given, so
   `format("a", 100, "TEST", fontId="...")` reports no duplicate. Fixed in unit 2.3.
5. **Error position for an unknown default font.** The error is reported at
   line 0. Fixed in unit 2.3.
6. **Brace-form `poryswitch` cases fail inside `moves(...)`.**
   `moves(poryswitch(V) { A { up } })` fails with "expected movement command,
   but got '}' instead", because the closing token `)` is passed down into the
   braced case (`parser.go:1005`). The colon form works. Fixed in unit 2.3.
7. **Typos in error messages** (lowest priority; changing them changes
   user-visible text and the parse-error fixtures): a mismatched quote in
   ``Got '%s` instead``, and "mulplier" for "multiplier". Fixed in unit 7.1, with
   "separate by" for "separated by" in the error for a bad `-s` value.
   That last one has no automated test, because `src/main.cpp` is outside the test
   runner; fixtures 020 and 063 to 067 cover the other five texts.

Items 1 to 4 and 6 were confirmed against real Go output; 5 and 7 by reading.

### Go emitter bugs

Found while porting and reviewing the emitter (unit 1.9), and reproduced on
purpose like the parser bugs above. Marcus decided on 2026-12-24 that unit 2.3
fixes these too. Item 5 may have been intended. Each was confirmed against real
Go output; "invalid" was checked with `arm-none-eabi-as`/`ld`. Bodies are
inside `script S { ... }`.

1. **A `default` body is dropped when only empty cases follow it
   (miscompile).** `switch (var(V)) { default: foo case 2: }` emits `return`
   and leaves `foo` unreachable (early return at `emitter.go:564`). Fixed in unit 2.3.
2. **Trailing empty cases run the `default` body (miscompile).**
   `switch (var(V)) { case 0: bar default: foo case 1: case 2: }` never lists
   cases 1 and 2, so `V == 1` runs `foo`. Fixed in unit 2.3.
3. **A `default` that shares a later case's body is processed twice**
   (`emitter.go:535`). `switch (var(V)) { default: case 2: if (flag(F)) { foo } MyLabel: bar }`
   emits the nested chunks twice, once as dead code. With a label in the body
   the output is invalid (`MyLabel` defined twice). Fixed in unit 2.3.
4. **Everything after `break` in a block is dropped, labels included.**
   `goto(Lost) while (flag(F)) { a break Lost: c }` is invalid (undefined
   reference to `Lost`). Harmless when no label follows. Fixed in unit 2.3.
5. **`continue` in `do...while` skips the condition.**
   `do { a if (flag(X)) { continue } b } while (flag(F))` jumps to the top of
   the body, not to the test. The README says `continue` "returns to the start
   of the loop", so this may be intended. Fixed in unit 2.3.
6. **Autovar operands get line marker 0.** With line markers on,
   `if (specialvar(VAR_X, Foo) == 1) { a }` emits `# 0 "file"` before
   `compare` and no marker before the `specialvar` line, because the parser
   gives the operand token no line number. A `switch` on an autovar does the
   same. Fixed in unit 2.3.
7. **The label-clash check is incomplete (invalid: symbol already defined).**
   It misses an implicit movement label (`applymovement(1, moves(up)) S_Movement_0: b`),
   another script's chunk label (`script S { a T_1: b } script T { if (flag(A)) { c } d }`),
   a script named like another script's chunk label
   (`script S { if (flag(A)) { a } b } script S_1 { c }`), and the same user
   label written twice (`L: a L: b`). Partly fixed in unit 2.3: a label that
   repeats within its script or equals one of its implicit movement labels is
   an error; clashes between different top-level statements are left to the
   assembler.
8. **An unchecked operator reaches the emitter** (parser bug 3).
   `if (flag(A) && flag(B) foo flag(C)) { a }` emits `goto S_-1`, which does
   not link. When the bad expression is the right operand of another `&&` or
   `||`, Go panics; see "Known hazards". Fixing parser bug 3 removes both. Fixed in unit 2.3.

### Go refactor bugs

Found while porting `refactor.go` (unit 3.1). The port reproduces them; none is
fixed. Marcus deferred them until after the rewrite (see "After the rewrite").
The outputs are Go's.
`<LF>` and `<CR>` stand for real line breaks, and the indent argument is empty.

1. **A backslash hides the quote after it**, but the lexer has no escaped quotes.
   `"a\" "b"` becomes `"a\" "` as auto or single-line, losing the `b`.
2. **Quotes in a comment between concatenated strings count as text.**
   `"a\n" // say "hi"<LF>"b"` becomes `"a\nhib"` as single-line.
3. **Converting to auto loses break codes and spaces.** `"a\n"` becomes
   `"a<LF>"`, which the lexer reads as `a`. `"a\n\nb"` becomes `"a<LF><LF>b"`,
   read as `a\pb`. `"a\lb"` becomes `"a<LF>b"`, read as `a\nb`. `"a\n  b"` becomes
   `"a<LF>  b"`, read as `a\nb`.
4. **A lone `\r` inside a line of an auto string is kept**, though the lexer
   treats it as a line break; at the end of a line it is dropped. `"a<CR>b"`
   comes out unchanged as single-line.
5. **The indent counts bytes, not columns.** `ComputeConversionIndent` returns
   one space per byte before the quote for concatenated, and one more for auto.
   For `é"a\nb"` that is 2 and 3 spaces, where the quote is in column 1. A tab
   counts as one space.
6. **Mixed styles count as concatenated.** `"a\nb" "c<LF>d"` becomes
   `"a\nbc<LF>d"` as single-line, which still contains a real line break.

## Differential run on real projects (unit 2.2)

Run on 2026-12-24 with `tests/difftest.sh` and a second, independent
comparison. The corpus was 7,794 `.pory` files from 53 project trees (49
public GitHub repositories and four local projects), plus 1,551 files derived
from them to exercise text replacements. No source file changed as a result.

- **Linux**: stdout, stderr and exit status of the C++ tool equal the Go
  tool's (3.6.1, built with Go 1.19.13 and with Go 1.25.5) on every file, with
  each project's own flags, with `-optimize=false`, with `-lm` flipped, with
  both, and with `-f`/`-l` set; through `-i`, stdin and `-o`. The
  `STRICT=1 SANITIZE=1` build gives the same output with no sanitizer report.
- **Windows** (MSYS2 UCRT64 g++ against a cross-compiled Go `.exe`): identical
  on every file with the projects' own flags, with `/` and with `\` paths.
  Other flag sets were not run there.
- **59 real files fail in both tools.** 54 of them put a line break inside
  `format("...")`, which 3.5.x joined with a space and 3.6.0 rejects
  ("auto strings cannot be used with format()"); three public projects still
  on 3.5.2 are affected, and the CHANGELOG lists that change only as "Added".
  The other five are not poryscript or are never compiled.
- **How often the listed Go bugs occur in the corpus**: the `&&`/`||`
  precedence forms, the two `switch` `default` miscompiles, code after
  `break`, `continue` in `do...while`, and duplicate labels do not occur.
  A `default` sharing a later case's body occurs in 21 switches, all harmless
  (no nested control flow or label in the body). Autovar line marker 0 has
  367 uses in source, 366 emitted (one is in a file that fails to compile in
  both tools). `poryswitch` and string types are almost unused in the corpus,
  so they rest on the generated-input comparisons of units 1.8 and 1.9.
- **Speed**: the totals are equal within noise (about 1 ms per file). Files
  with many `format()` calls are up to 1.6 times slower in C++ (11.9 ms
  against 7.2 ms for 1,145 calls), which profiling attributes to copying the
  font's width table on each call (`font = it->second` in `src/parser.cpp`),
  not to `std::regex`. Not changed.
- **Run again in unit 7.1** on Linux, with `tests/difftest.sh`, against 3.6.1 built from its tag with Go
  1.19.13: 46,737 runs over the same files and flag sets. 634 differ, all explained by unit 2.3: 633 only
  in the line markers of autovar commands, and one in the line number of an unknown default font. None of the
  files has an error whose text changed in unit 7.1.

## Left for after 4.0.0

- **Release pls 1.1.0**: "Cutting a pls release", and the "Checklist for the trial in VS Code" before it.
- **Then remove pls's Go code**: see "Left for later units" in "Release builds of pls (unit 5.8)". It waits for the 1.1.0 tag, so
  that the session transcripts can still be recorded from the Go server.
- **Publish the playground**: "Playground build (unit 4.1)".
- **Delete this file**, once the plan in "Open decisions" is carried out.
- Everything under "After the rewrite" below.

Removing the Go code here doesn't affect pls's Go code. pls's `go.mod` takes the module from GitHub, at
`v0.0.0-20261004142702-c32481161c76`, which is commit c324811 on `master`, and has no `replace`. Its transcripts don't contain any of
the messages changed in unit 7.1. Once pls moves its submodule past unit 7.1, `poryscript/` has no `go.mod` any more and counts as
part of pls's own module, but it has no Go files, so `go vet ./...` and `go test ./...` find nothing in it.

## After the rewrite

Things Marcus wants to come back to once the port is finished (after unit
7.1). They are not part of any unit above.

- **`format()` is up to 1.6 times slower than in Go.** Measured in unit 2.2:
  a file with 1,145 `format()` calls takes 11.9 ms in C++ against 7.2 ms in
  Go, and one with fewer takes 3.3 ms against 2.0 ms. Whole-corpus totals are
  equal within noise. Profiling points at copying `std::map` nodes: `Fonts
  font; ... font = it->second;` in `src/parser.cpp` copies the font's whole
  width table on every `format()` call, a form STYLE.md prescribes for
  `fonts.Fonts[fontID].X`. A `const Fonts*` with a zero fallback should avoid
  the copy; untested. Removing the regex replacements barely changed the
  time, so `std::regex` is not the cause.
- **Other performance work and remaining bugs**: the surviving-mutant test
  gaps noted in units 1.8 and 1.9, and anything on the bug lists that unit 2.3
  leaves open.
- **`parseCommandDocumentation` in pls takes quadratic time** for many macros on one line, as in
  Go (unit 5.3). No real file has that.
- **`checkScriptLabels` is still linear in the top-level statements for each
  script that has labels**, so a file of many such scripts takes quadratic time.
- **Two bugs of the Go language server** (unit 5.3), kept in C++ for now:
  - Signature help fails after `//` or `#` inside a string, as in `msgbox("http://x", FOO)`, because
    `stripComment` doesn't know about strings.
  - An assembly constant followed by a space or a comment, or set to an expression or a negative
    number (`A = 1 @ note`, `A = B + 1`, `A = -1`), is not found.
- **The bugs of the Go language server's handlers**, listed in "Go bugs kept" in "Server (units 5.5 to 5.7)".
- **The six "Go refactor bugs"** in the string-style conversion (unit 3.1),
  listed in their own subsection above. Two of them lose or corrupt text. They
  affect only the language server's convert-string code actions.

## Warts (C++ cleanup after the port)

The port followed "port, don't redesign", so the C++ still reads like Go. The owner wants these triaged and addressed
(2026-12-27). The list comes from a survey by counts and headers, not from a full read. Where an item is taken up,
"Port, don't redesign" and the matching `STYLE.md` rules give way to it; update `STYLE.md` in the same commit.

| # | Wart | Size | What C++ written first would do | Status |
|---|---|---|---|---|
| W1 | Unicode tables (`src/unicode_tables.cpp`), only there so five lexer checks match Go's `unicode.IsLetter`, `IsDigit`, `IsSpace` | 700 lines | ASCII digits and whitespace; any non-ASCII character is an identifier letter, except a few invisible ones | done, with W7 |
| W2 | `goutil` carries code only pls uses (JSON decoding, URL unescape, line scanning), with its tests | about 27 functions | Move it to pls. Reverses the unit 5.1 decision | done; see below |
| W3 | A clone of Go's `flag` package, with flags as `shared_ptr` | part of `goutil.cpp` | A short argument loop in `main.cpp`. Usage and error text would no longer match Go's | won't do (owner, 2026-12-27): the flag parser stays the same |
| W4 | Two error styles: Go's `(value, err)` as `std::tuple<T, std::string>`, next to exceptions for parse errors | 122 tuple mentions, 133 throws | One style | done; see below |
| W5 | `fmtSprintf` with `.c_str()` on every argument | 160 call sites | Concatenation or a small typed formatter | done; see below |
| W6 | AST type switches through `dynamic_cast`; `shared_ptr` where Go shared pointers | 22 casts, 53 `shared_ptr` mentions | `std::variant` or virtual methods, single ownership. The largest redesign | won't do (owner, 2026-12-28): not worth doing |
| W7 | The lexer decodes UTF-8 into `char32_t`; `readString` returns a 6-element tuple | `lexer.cpp` | Work on bytes; return a struct | done, with W1; see below |
| W8 | Go-emulating wrappers around `std::regex`, and Go-identical OS and number error text | part of `goutil.cpp` | `std::regex` directly, plain messages. Error text changes | first part done; see below. The `$1` templates and the Go-style error text: won't do (owner, 2026-12-28) |
| W9 | Go naming and layout: capitalised exports, all-public structs, `this->` in the lexer, `int` sizes with casts | everywhere | C++ conventions. Pure churn | won't do (owner, 2026-12-28): not worth doing |

Suggested order: W1 with W7, then W2, then W4 and W5. A full file-by-file read has not been done and may add to the list.
The measured speed gap to Go (see "After the rewrite") has not been profiled.

**W1 with W7** (2026-12-27). The lexer reads bytes, and its constructor checks once that the input is valid UTF-8. That check stays because passing
the bytes on would put a Latin-1 script's bad bytes in the output without an error, and a script saved as UTF-16 would end at its first NUL byte
and fail with a confusing error. The tables were also used outside the lexer, by two goutil functions. What changed, against Go and the C++ before it:

- A visible non-ASCII character that isn't a Unicode letter, such as `♀` or an emoji, is part of an identifier; it was an ILLEGAL token, or an INT for
  a non-ASCII digit. The effects, each checked by running both versions:
  - The parser accepts ILLEGAL tokens as command arguments and puts spaces between tokens, so `foo(A♀B)` gave `foo A ♀ B`, and now gives `foo A♀B`.
  - In the body of a `script`, `movement` or `mart`, one was a compile error, such as "could not parse statement for '♀'". Now `lock♀`, `walk_up♀`
    and `ITEM_A♀` are written to the output as they are, and `end♀` isn't recognised as `end`.
  - A constant followed by one no longer matches. With `const A = 5`, `setvar(X, A♀)` gave `setvar X, 5 ♀`, and now gives `setvar X, A♀`.
  - One directly before a string is now a string type: `msgbox(♀"Hi")` emitted `.string "Hi$"`, and now `.♀ "Hi"`.
  - A non-ASCII digit is no longer part of a number: `foo(-٣, 0٣)` gave `foo -٣, 0٣`, and now gives `foo - ٣, 0 ٣`.
- Invisible characters are the exception: the non-ASCII spaces, U+200B to U+200D, U+2060 and U+FEFF are never part of an identifier, and each is still
  an ILLEGAL token. In a name nobody would see them, and the error would only come from the assembler. So a no-break space around `lock` is still
  "could not parse statement for ' '" (with that space in the quotes), and `setvar(X, A<NBSP>)` still gives `setvar X, 5 <NBSP>`. Only the start byte
  column of the token changed: it is now right. Other invisible characters, such as the soft hyphen U+00AD, are not on the list and join the name.
- The end of a `raw` block keeps non-ASCII spaces.
- Invalid UTF-8 is reported before any other error, even after a NUL byte, and with the right line and column after a newline.
- In a `textReplacements` replacement, a group name ends at a non-ASCII letter or digit: `$1é` is group 1 and an `é`. It was empty, as in Go.
- `stringsTrimSpace`, which only pls uses, trims ASCII whitespace only. In pls that affects macro descriptions and header lines.

Old and new gave the same output, errors and exit codes in 46,737 runs over the real-project corpus, and the same tokens for its 9,347 files. On 180,000
generated scripts every difference was one of the first three above. Lexing the whole corpus is about 1.7 times as fast (140 to 240 MB/s), but compiling
takes only about 4% less time for a 17 KB script (2.14 to 2.05 ms) and 13% less for a 1.2 MB one (47 to 41 ms).

**W2** (2026-12-27). The helpers that only pls uses are in its `src/plsutil.h`/`.cpp`, tested by `tests/plsutil_test.cpp`: `stringsTrimSpace`,
`bufioScanLines`, `urlQueryUnescape`, `regexpIsWord`, `regexpSkipWord`, `regexpSkipSpace`, `jsonParse`, `jsonMarshal`, `jsonSetOmitEmpty`,
`jsonNullable`, the `jsonUnmarshal...` functions and `jsonStructDecoder`. goutil keeps only what poryscript's `src/` uses; pls uses some of that too
(`fmtSprintf`, `jsonField`). No helper was left without a user. pls's sources with `plsutil` need the poryscript commit of W2 or a later one in the
submodule, because an older goutil defines the same functions.

**W4 with W5** (2026-12-27). A function that fails now throws and returns only its value: `ioutilReadAll`, `ioutilReadFile`, `LoadFontConfig`,
`FontConfigFromJson`, `FormatText`, `CommandConfigFromJson` and `ConvertString`, with the texts they returned before. `STYLE.md` ("Errors") has the rules,
and lists what still returns an error: `strconvParseInt`, the flag parser and the JSON checks. Two traps, both tested by `InvalidFontConfig`:

- `format()` goes on with the valid part of an invalid font config, so `LoadFontConfig` fills in a `FontConfig&` before it throws.
- An invalid `textReplacements` regex is an error even where every other font config problem is ignored. A `catch` around `LoadFontConfig` would have
  swallowed it, so `Parser::loadFonts` calls `compileReplacements` itself, after the `try`.

Other results are unpacked with structured bindings, or are small structs. The emitter's `remainingChunks` is a reference, no longer copied into and out of
every call, and `splitBooleanExpressionChunks` lost its `firstID`, which was always the id of the chunk it returns.

`fmtSprintf` is a template that takes strings, chars and integers as they are. A call whose arguments don't match its format throws a `std::logic_error`;
before, the compiler rejected it, through `-Werror=format`, which is gone from both Makefiles because no printf-style
function is left. `tests/fmtsprintf_test.cpp` checks the number of arguments of every call instead, in pls too.
pls needs its matching commit, because `ConvertString` and `CommandConfigFromJson` changed.

Old and new gave the same output, errors and exit codes in 46,737 runs over the real-project corpus, 20,000 generated scripts and 1,625 runs with invalid
input, configs and flags. One `fmtSprintf` call takes about 52 ns instead of 87, and compiling two scripts of 1.2 and 1.4 MB takes about 14% and 11% less time
(51 to 44 ms, 201 to 179 ms). For small files the gain is about 4%, close to the noise.

**W8, first part** (2026-12-28). `regexpFindAllStringSubmatchIndex`, a copy of Go's loop, is gone. `ApplyTextReplacementsWithOffsets`, and
`ParseMiscTokens` in pls, loop over `std::sregex_iterator` instead. The rest stays: `${1}` in a replacement must keep working, so `regexpExpandString`
keeps Go's rules (it now takes the `std::smatch`), the flag parser needs `strconvParseInt`, and `osPathError` is already tiny.

With libstdc++, a pattern that never matches empty text gives the same results as before. One that can match empty text differs, here with `-` as the replacement:

- An empty match directly after another match counts. `a*` on `aa` gave `-`, and now gives `--`. `\s*$` on `ab` and two spaces gave `ab-`, and now gives `ab--`.
- After an empty match, the iterator looks for a non-empty one at the same place. `a*?` on `aa` gave `-a-a-`, and now gives `-----`; `^|a` on `ab`
  gave `-ab`, and now gives `--b`. If the first match found is an empty one, this second look doesn't see the text before it, so with
  libstdc++ `^b|(?=b)` on `ab` matches the `b`: it gave `a-b`, and now gives `a--`.
  With libc++ it is the other way around: it gave `a--`, and now gives `a-b`.
- An empty match inside a UTF-8 character is skipped. `(?=\xA9)` on `é` put the `-` between its two bytes. But the second look can now match a single byte, as `.`
  always could: `.*?` on `é` gave `-é-`, and now gives `----`, and with `$0-` the output is invalid UTF-8.
- In pls, `(\w*)` now also gives tokens with an empty name directly after a word. `(\w+)?` used to give the words of a
  file whose lines all consist of words separated by single ASCII characters, such as `word` and `x y`. Now it also matches the empty text after each
  word, where the group is not part of the match, so the file gives no tokens. Any other line, such as an empty one, already had that effect.

With libc++ (macOS), `^` no longer matches again at the end of the previous match, also in patterns that never match empty text: `^a` on `aab` matched twice, and
now matches once, as in Go and with libstdc++.

On 1,000,000 generated pairs of a pattern and a text (libstdc++ 11), old and new differed only for patterns that can match empty text.
In 46,737 runs over the real-project corpus the output, errors and exit codes were the same, and in 18,690 more with nine extra regex replacements in each
font config. In the corpus, 32 of 58 font configs have a regex, always `\\h(\d+)`, and 1,297 of 9,345 scripts have text for it to match.

## Not yet verified

- **macOS**: nothing has been run on macOS or built with Apple's clang++,
  including the universal binary for releases.
  Unit 1.1 was built with g++ 11 (WSL) and g++ 14 (MSYS2 UCRT64), and the
  Makefile was run under GNU make 3.81 built from source. Units 1.2 to 1.9
  were built with g++ 11 and clang++ 14 (both WSL) and g++ 14 (MSYS2 UCRT64).
- **MSYS2 clang++**: units 1.1 to 1.9 pass `make check STRICT=1` with clang++ 23
  (CLANG64), run by hand during units 1.3 to 1.9. It is not part of the per-unit
  Windows check or CI, and no test in `tests/` covers the initialisation order.
- **CI**: no job of `cpp-dev.yml`, as it now stands, has ever run on GitHub;
  the branch is local. Unit 2.4 ran every Linux job of `cpp-dev.yml` in an Ubuntu
  26.04 root filesystem (g++ 15.2, clang++ 21), the Windows `package` steps in a
  local MSYS2, and the `release` step with a stand-in for `gh`. Not run at all:
  the macOS jobs (both architectures, `lipo`, Rosetta on the runner), passing the
  zips between jobs, and publishing with `gh`.
- **Newer compilers**: MSYS2 now ships GCC 16; only g++ 14 was used there locally.
  The runners' compilers change over time, and the `STRICT=1` jobs gate
  releases, so a new compiler warning on tag day blocks publishing. The fix is
  a commit and moving the tag to it, not a re-run.
- **poryscript-pls CI**: its `cpp-dev.yml` has never run on GitHub, and can't pass before `cpp-rewrite` is pushed
  here. Unit 5.8 ran the Linux and Windows steps of `package` from the YAML locally (g++ 11 and MSYS2 g++ 14.2), built all four
  Linux configurations in the Ubuntu 26.04 root filesystem and ran the session tests on them, and ran the `release`
  step with a stand-in for `gh`. Not run at all: the macOS jobs (building the universal file, `lipo`, `otool`, Rosetta, and the
  session tests against transcripts that so far have only been compared on Linux and Windows), passing the files between jobs, publishing with `gh`, and checking
  out the submodule from GitHub.
- **poryscript-pls release files**: the Linux one runs on Ubuntu 22.04 and prints its version on 18.04, 20.04 and 26.04 and
  Alpine 3.10; the Windows one has run on Windows 11 only. Updating an installed macOS file is untested: the extension
  writes over the old file, and macOS may refuse to run a signed file that was changed in place. See "The riskiest trial" in "VS Code extension (unit 6.1)".
- **The extension with the C++ server**: unit 5.8 ran the extension's own `getServer` in node with stand-ins for VS Code
  and the download, and talked to the server it "downloaded" through `vscode-jsonrpc`, on Linux and Windows.
- **The C++ language server in VS Code**: never tried. Unit 6.1 ran `activate()` of the unmodified extension 3.2.0 and its real client library in node, with
  a stand-in for `vscode`, on Linux and Windows, and with faked platforms for macOS and arm64. The checklist in "VS Code extension (unit 6.1)" is still to be done.
- **Playground**: tried only in Chrome 159 on Windows and node 24, not in Firefox
  or Safari, and not built on Windows or macOS.
- **Release binaries**: the Linux one has run on Ubuntu 18.04, 20.04, 22.04 and
  26.04 and Alpine 3.10, all on a 5.15 kernel. The Windows one has run on
  Windows 11 only.
- **`tests/difftest.sh`**: not run on macOS or through `shellcheck`.

## Open decisions

**On hold (decided 2026-12-27).** The rewrite stays on the `cpp-rewrite` branches of poryscript and pls for now, while the owner
sees whether the community takes it up. Until he says otherwise: no merge to `master`, no 4.0.0 or pls 1.1.0 release, and
`master` keeps the Go implementation in both repositories. The decisions below wait for that, and so do "Cutting a release" and
"Cutting a pls release".

From unit 7.1. Each has a recommendation; nothing here has been decided.

1. **What happens to this file.** Delete it after pls's Go code is gone, and move these parts first:

   | Section | Goes to |
   |---|---|
   | Release builds, Cutting a release | a new `RELEASING.md` here, without the steps that are only for 4.0.0 |
   | Playground build | the playground's README: flags, browsers, the copied font config |
   | Language server build, LSP types, Parsing, Message loop, Server | a maintainer document in pls, without the comparisons with Go |
   | Release builds of pls, Cutting a pls release, "What the extension relies on" | a `RELEASING.md` in pls |
   | Release notes for 1.1.0 | GitHub's release page |
   | VS Code extension | nowhere, except for what the extension relies on |
   | Known hazards | `STYLE.md`, if they explain code that looks wrong (lexer oddities, regexes, JSON, deep nesting); what users need is in the README and CHANGELOG |
   | Go refactor bugs, "Go bugs kept", After the rewrite, what is left of Not yet verified | GitHub issues |
   | Everything else: goal, rules, units, the fixed bugs, the differential run, the decision log | nowhere; it stays in git's history |

2. **What happens to `STYLE.md`.** Keep it. Its rules still apply to every change, and pls uses it. When this file is deleted,
   replace its references to this file, and move "poryscript-pls" to pls.
3. **How to point to the Go code.** `STYLE.md` and this file name commit 254a3d4, whose hash changes with a
   squash, a rebase or GitHub's "Rebase and merge". Recommended: push a permanent branch, such as `go-final`, at that commit, and name it in
   the text instead of the hash. Not a tag, because any tag publishes a release. The branch has not been created.
4. **json11's license.** It is MIT, which asks for its notice in copies of the software. The zips contain neither
   `vendor/json11.LICENSE.txt` nor `LICENSE.md` (nor did 3.6.1's have the latter). Recommended: add both to the zips in `cpp-dev.yml`.

## Decision log

| Date | Decision |
|---|---|
| 2026-12-21 | Rewrite poryscript-pls in C++ too, rather than leaving it on the frozen Go core. |
| 2026-12-21 | pls stays in its own repo (the extension downloads releases from there) and keeps the 1.x version line. |
| 2026-12-21 | pls uses a single-threaded message loop; no mutexes. |
| 2026-12-21 | One header and source per Go file (not per package), plus `goutil` for ported standard-library helpers. |
| 2026-12-21 | Go comments are carried over verbatim and none are invented; most Go functions have no doc comment today. |
| 2026-12-21 | Invalid UTF-8 input prints `PORYSCRIPT ERROR: ...` and exits 1. Go panicked with a stack trace and exit code 2. |
| 2026-12-21 | Values beyond 32 bits from user input (Go `int` is 64-bit) are an accepted divergence. |
| 2026-12-21 | JSON keys are matched exactly, then ASCII case-insensitively. Go also folds two non-ASCII characters (Kelvin sign, long s); that gap is accepted. |
| 2026-12-21 | Only input-to-output cases become fixtures. Tests that inspect the AST, tokens or internal functions (most parser tests, all formattext tests) stay as Go tables and are hand-ported. |
| 2026-12-21 | Fixtures are marked `-text` so git never changes their bytes; comparisons are byte-exact. |
| 2026-12-21 | Parse-error fixtures assert the UTF-8 columns and the full error text, which the old Go table declared but never compared. Values come from real parser output. |
| 2026-12-21 | Fix the end-of-input UTF-8 column and the random font ID list order in Go before the port (unit 0.4), rather than reproducing them in C++. |
| 2026-12-21 | Fix the raw-string and leading-zero number end columns in Go (unit 0.5). The other lexer oddities found in review are kept and reproduced by the port. |
| 2026-12-21 | The developer build switches are `STRICT=1` and `SANITIZE=1`, not `DEBUG`: pokeemerald-expansion passes `DEBUG` and `BUILD` down to tool Makefiles, and a ROM build must never get `-Werror`. |
| 2026-12-21 | `make check` builds and runs the C++ tests. The default `make` target keeps building the Go binary until unit 2.1. |
| 2026-12-23 | User-written `textReplacements` regexes use `std::regex` (ECMAScript). A custom RE2-compatible engine was considered and rejected as far too much code for what poryscript needs. The differences from Go are accepted and documented. |
| 2026-12-23 | `formattext` is ported before the parser (units renumbered: 1.6 `parse_error`, 1.7 `formattext`, 1.8 `parser`, 1.9 `emitter`), because the parser cannot be built without `LoadFontConfig`. |
| 2026-12-23 | A `textReplacements` regex that fails to compile is a hard error (`PORYSCRIPT ERROR`, exit 1). Go warned once and kept a partial config that corrupted later text; with `std::regex` rejecting patterns Go accepted, that would have hit configs that work today. |
| 2026-12-23 | The Go parser bugs found during the port are reproduced for now and fixed in unit 2.3, before the 4.0.0 release. |
| 2026-12-24 | From unit 2.1 the default `make` target builds the C++ tool; `make go` builds the Go binary to `build/poryscript-go` for comparison. |
| 2026-12-24 | Windows builds link with `-static`, so `poryscript.exe` runs outside an MSYS2 shell without MinGW DLLs. |
| 2026-12-24 | The Windows tool embeds a UTF-8 `activeCodePage` manifest (`src/poryscript.manifest`, compiled with `windres`). Without it a non-ASCII `-s` value silently selected the wrong `poryswitch` case. Marcus first declined it, then approved it after seeing that case. |
| 2026-12-24 | Unit 2.3 fixes the Go emitter bugs as well as the parser bugs. Performance work waits until after the rewrite (see "After the rewrite"). |
| 2026-12-24 | `-v` keeps printing `3.6.1` until unit 2.4, so the port stays identical to Go through the differential run. |
| 2026-12-25 | From unit 2.4 `-v` prints `4.0.0`; `main.go` keeps `3.6.1`. Comparisons with Go differ there. |
| 2026-12-25 | Only the C++ workflow publishes releases, from unit 2.4; `go-dev.yml` keeps building and testing Go but no longer runs on tags. Confirmed by Marcus. |
| 2026-12-25 | The Linux release is a static binary (glibc), because a dynamic one does not start on distros older than the build machine. |
| 2026-12-25 | The macOS release is universal (Apple silicon and Intel), for macOS 11 or later. |
| 2026-12-25 | The Windows release needs Windows 10 or later, because it uses the C runtime that is part of Windows 10. The Go one ran on Windows 7. |
| 2026-12-25 | The six Go `refactor` bugs found in unit 3.1 are not fixed during the rewrite; they are listed under "After the rewrite". |
| 2026-12-25 | The playground (phase 4) is worked on in `~/poryscript-playground`. |
| 2026-12-26 | The playground embeds a copy of `font_config.json` in its `main.cpp`, as the shipped Go `main.wasm` did; it is updated by hand. |
| 2026-12-26 | The playground writes error text with `textContent`, closing a script-injection hole the Go page had. |
| 2026-12-26 | The playground's build outputs (`poryscript.js`, `poryscript.wasm`) are not committed. The Go files were deleted after committing their last state. |
| 2026-12-26 | Go standard-library helpers that only pls needs go in poryscript's `src/goutil`, tested with the others; each addition is a poryscript commit and a submodule pointer move in pls. |
| 2026-12-26 | In phase 5 the LSP structs (5.2) are ported before `parse/` (5.3), which imports them. |
| 2026-12-26 | The C++ language server accepts numeric diagnostic codes and numeric progress tokens, which the Go one rejects; the 1.1.0 release notes must say so. |
| 2026-12-26 | pls: every fixed Go regex in `parse/` is a hand-written scan; only user-written `symbolIncludes` expressions use `std::regex`, and lines over 1,000 bytes are skipped for them. A rejected expression is logged to stderr (unit 5.5). |
| 2026-12-26 | pls: the Windows build links with an 8 MB stack. |
| 2026-12-26 | pls: CRLF files yield the same assembly constants and movement actions as LF files, which Go gets wrong; the other two `parse/` bugs wait until after the rewrite. |
| 2026-12-26 | pls: Go-identical behaviour is required for well-formed input only; malformed input just has to be handled sanely (no crash, hang or unbounded memory). |
| 2026-12-26 | pls: at startup `onInitialized` handles queued messages between file reads (`Conn::handleRequests()`), so the editor stays responsive; all symbols are known later than in Go. Revisit in unit 6.1 if it feels slow with the real extension. |
| 2026-12-26 | pls: a trimmed set of session tests (fake client, fixture project, four sessions with Go transcripts, about 105 KB) lives in `tests/session/`; the full set and the harness stay in scratch. |
| 2026-12-26 | pls: a parser failure that is not a `ParseError` (such as a `textReplacements` pattern that does not compile) is published as an error diagnostic on line 1, where Go publishes nothing or crashes. Decided by Marcus. |
| 2026-12-26 | pls 1.1.0 is published after poryscript 4.0.0, with the submodule on that tag, and after a trial in VS Code through the custom server path; the extension update (unit 6.1) comes last. Decided by Marcus. |
| 2026-12-26 | pls's Go sources are removed after the 1.1.0 tag, not before, so the session transcripts can still be recorded again. Decided by Marcus. |
| 2026-12-26 | Neither release workflow replaces a file of a published release. pls: the job fails and changes nothing. poryscript: a published release (made on GitHub's release page) only gains zips it lacks; a re-run fails at the upload. A repaired build is a new version. Decided by Marcus. |
| 2026-12-26 | The VS Code extension gets no changes for this rewrite; the released 3.2.0 downloads the C++ server as it is. This replaces "the extension update (unit 6.1) comes last" in the entry above: there is no extension release step. Its known issues (arm64 VS Code, in-place overwrite on update) stay as they are. Decided by Marcus. |
| 2026-12-26 | pls: `onInitialized` gets one more `handleRequests()` call, before the `poryscript/getPoryscriptFiles` request, so a first `didOpen` and completion don't wait for the file list. Decided by Marcus. |
| 2026-12-26 | The `symbolIncludes` expression rules are not added to the pls README; the 1.1.0 release notes carry them. The setting is not new (in pls since 2022, documented by example in the extension's README), and no document ever said which regex syntax it uses. Decided by Marcus. |
| 2026-12-27 | The rewrite stays on the `cpp-rewrite` branches for the time being; nothing is merged or released until the owner has seen whether the community takes it up. The open decisions of unit 7.1 wait for that. |
| 2026-12-27 | After the port, the C++ gets a cleanup of what only exists because it was ported from Go ("Warts"). First: drop the Unicode tables and make the lexer work on bytes (W1, W7). |
| 2026-12-27 | W1: any non-ASCII character is an identifier letter, except a short fixed list of invisible ones (the non-ASCII spaces, U+200B to U+200D, U+2060, U+FEFF), which stay ILLEGAL tokens as in Go, and so compile errors except in command arguments, because in a name nobody would see them. Decided by the owner. |
| 2026-12-27 | W2: Go standard-library helpers that only pls uses go in pls's own `src/plsutil`, with their tests. This replaces the 2026-12-26 decision to keep them in poryscript's `src/goutil`. |
| 2026-12-27 | W3: won't do. The flag parser, a clone of Go's `flag` package in goutil, stays the same in both tools. Decided by the owner. |
| 2026-12-27 | W4: exceptions are the one error style in poryscript, except where every caller handles the error on the spot (`strconvParseInt`, the flag parser, the JSON checks). pls's own functions keep returning their error. |
| 2026-12-27 | W5: `fmtSprintf` stays, as a small type-safe template, so that messages keep their format strings. A mismatch throws, and a test counts the arguments of every call. |
| 2026-12-28 | W6 (AST casts and `shared_ptr`) and W9 (Go naming and layout) are left alone; they aren't worth doing. W8 is next. |
| 2026-12-28 | W8: only the loop that copied Go's `FindAllStringSubmatchIndex` is replaced, with `std::sregex_iterator`. The change for patterns that can match empty text is accepted, but a replacement is never inserted inside a UTF-8 character. The `$1` templates and the Go-style error text are left alone: the owner chose to do only this part. |
