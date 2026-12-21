# Test fixtures

Input and expected-output files shared by the Go and C++ test suites. To add a
test case, add a directory; no code changes are needed.

## `emitter/`

Each subdirectory is one test case. Directory names are the snake_case names
of the Go tests they came from (`emit_do_while` was `TestEmitDoWhile`); the
five `emit_poryswitch_statements_*` cases came from one table-driven test.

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

- `.gitattributes` marks everything here `-text`, so git never changes the
  bytes in either direction. Existing files are UTF-8 with LF line endings.
- Editors that add a final newline or strip trailing whitespace change what a
  case tests.
- The runner cannot notice a deleted expected file, as long as the other one
  remains. Check `git status` and `git diff` after editing a case.
