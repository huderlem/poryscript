# Test fixtures

Input and expected-output files for the tests of the emitter and the parser. To
add a test case, add a directory; no code changes are needed.

## `emitter/`

Each subdirectory is one test case. Directory names are the snake_case names
of the Go tests they came from (`emit_do_while` was `TestEmitDoWhile`); the
five `emit_poryswitch_statements_*` cases came from one table-driven test.
`control_flow_edges` was added later, for paths the other cases don't reach.

### Files

| File | Required | Meaning |
|---|---|---|
| `input.pory` | yes | The Poryscript source to compile. |
| `expected.inc` | at least one of these two | Output with optimization off. |
| `expected_optimized.inc` | at least one of these two | Output with optimization on. |
| `options.txt` | no | Compiler options; see below. |
| `command_config.json` | no | Command config, in the same format as the `-cc` file. Without it, the command config is empty. |

### Rules

- `emitter/` must contain at least one case, and nothing but directories.
- A case directory must contain nothing but the files above.
- `input.pory` is parsed once. A parse error fails the case.
- Each expected file that exists is compared with the emitter's output for
  that mode, emitted from the same parsed program, unoptimized first. An error
  from emitting fails the case.
- The comparison is byte for byte: a missing or extra trailing newline, or a
  `\r`, is a difference.
- Without `options.txt`, a case compiles with no font config, no compile
  switches and line markers off.

### `options.txt`

- Must not contain `\r` anywhere.
- Blank lines are ignored. Every other line is `key=value`: it splits at the
  first `=`, the value is everything after it, taken literally (no quoting or
  escapes), and the value must not be empty.
- Any key not listed below is an error.
- `font_config`, `line_markers` and `input_file` may each appear at most once.

| Key | Meaning |
|---|---|
| `font_config` | Font config file, relative to the repository root, e.g. `font_config=font_config.json`. |
| `line_markers` | Must be `on`. Turns line markers on. |
| `input_file` | The input file path printed in line markers, e.g. `input_file=.\test.pory`. Without it the path is empty, and line markers that are on must emit nothing, as when the CLI reads stdin. |
| `switch` | One compile switch, `switch=NAME=VALUE`, split at the first `=` of the value; the `=` is required and NAME must not be empty. Repeat the key for more switches; a NAME may appear only once. |

### Editing fixtures

- `.gitattributes` gives every text file LF line endings in every checkout, so
  a fixture can't contain CRLF; test that with `\r\n` in a C++ test. Files are UTF-8.
- Editors that add a final newline or strip trailing whitespace change what a
  case tests.
- The runner cannot notice a deleted expected file, as long as the other one
  remains. Check `git status` and `git diff` after editing a case.

## `parse_errors/`

Each subdirectory is one test case: an input that must fail to parse, and the
error it must fail with. The error's message and positions are what the
language server shows users, so they are compared exactly.

Directory names are `NNN_slug`, a convention the runner does not check. `NNN`
is a zero-padded three-digit number, and `slug` is the first six words of the
expected message, lowercased, where a word is a run of the characters `a`-`z`
and `0`-`9`, joined with `_`. Cases 001-111 came from the Go `TestErrors`
table, and `NNN` is the 1-based row number in that table as of commit 1df7790.
Case 082 was added later in that row's place, once the font IDs in its message
were sorted. Cases 112 and up were added later; name a new case with the next
unused number.

### Files

| File | Required | Meaning |
|---|---|---|
| `input.pory` | yes | The Poryscript source to parse. |
| `expected_error.txt` | yes | The expected error; see below. |

### Rules

- `parse_errors/` must contain at least one case, and nothing but directories.
- A case directory must contain these two files and nothing else.
- Files are read as raw bytes, and `input.pory` is passed to the parser
  unchanged. A runner must not translate line endings.
- Every case is parsed the same way, as a normal compile (not the language
  server's lint mode, which suppresses font config errors):
  - The command config is `{"autovar_commands": {"specialvar":
    {"var_name_arg_position": 2}}}`, in the format of `command_config.json`.
  - The font config is `font_config.json` at the repository root. Only case
    082 depends on its contents: its message lists the keys of `fonts`,
    sorted, so adding, removing or renaming a font changes that case's
    `expected_error.txt`.
  - No default font ID, no max line length (so each font's own applies), and
    no compile switches.
- Parsing must fail. Parsing successfully fails the case.
- The error must be a `ParseError` itself, not wrapped in another error.
- Its message and all six positions must equal `expected_error.txt` exactly,
  and its text (`what()`) must equal `line <line_start>: <message>`.

### `expected_error.txt`

- Must not contain `\r` anywhere.
- Blank lines are ignored, and the last line may lack a final newline. Every
  other line is `key=value`: it splits at the first `=`, the value is
  everything after it, taken literally (no quoting, escapes or trimming), and
  the value must not be empty.
- Every key below must appear exactly once, in any order. Any other key is an
  error.
- Positions are decimal digits only (no sign; leading zeros are allowed), and
  must fit in a signed 32-bit integer.

| Key | Meaning |
|---|---|
| `message` | The error's message, without the `line N: ` prefix. It is one line, so a message containing a newline cannot be tested here. |
| `line_start` | 1-based line where the error starts. |
| `line_end` | 1-based line where the error ends. |
| `char_start` | 0-based byte column where the error starts. |
| `char_end` | 0-based byte column where the error ends (exclusive). |
| `utf8_char_start` | `char_start`, counted in Unicode code points instead of bytes. |
| `utf8_char_end` | `char_end`, counted in Unicode code points instead of bytes. |

Cases 112 and 113 put a 2-byte and a 4-byte character before the error, so
the byte and code point columns differ.

The values are what the parser reports, quirks included. An error that
ends at end of input after a trailing newline ends on the line after that
newline, at column 0 in both columns (case 010).

### Editing fixtures

- `.gitattributes` gives every text file LF line endings in every checkout, so
  a fixture can't contain CRLF; test that with `\r\n` in a C++ test. Files are UTF-8,
  and some `input.pory` files have no final newline.
- Editors that add a final newline or strip trailing whitespace change what a
  case tests.
