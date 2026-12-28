# Changelog
All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]
### Changed
- Poryscript is now written in C++ instead of Go. The language and the command-line options are the same as before, and so is the output, except for the bug fixes below.
    - Building Poryscript from source, or using it as a Git submodule, no longer requires Go. It only takes `make` and a C++17 compiler, such as `g++` or `clang++`.
- The macOS release now runs on both Apple silicon and Intel. It requires macOS 11 or later.
- The Windows release now requires Windows 10 or later. File names and `-s` values with non-ASCII characters require Windows 10 version 1903 or later.
- Regular expressions in the `textReplacements` of `font_config.json` now use the ECMAScript syntax of C++'s `std::regex` instead of Go's syntax. The default configuration works as before, but check your own patterns if they have `"regex": true`.
    - Inline flags like `(?i)` and named groups like `(?P<name>...)` are not supported, and literal `{`, `}`, `[`, and `]` must be escaped, such as `\{` and `\}`.
    - `\A`, `\z`, `\pL`, and `\Q...\E` are not supported, but may not be reported as an error.
    - Patterns match bytes instead of characters. So, `.` and `[éè]` only match a part of a character like `é`.
    - A pattern that can match empty text can now match in more places, so its replacement may be inserted more often, or replace more text. For example, replacing ` *$` with `{PAUSE_UNTIL_PRESS}` now inserts it twice if the text ends with a space. Use a pattern that can't match empty text instead, such as `([^ ]) *$` with `$1{PAUSE_UNTIL_PRESS}`.
- An invalid regular expression in `textReplacements` is now an error. Previously, there was at most a warning, and the affected texts could be corrupted.
- Invalid UTF-8 in a script now results in a regular error message instead of a crash.
- Non-ASCII characters that aren't letters, such as `♀` and emoji, are now allowed in names. Previously, each one was a separate token, so an argument like `A♀B` was written to the output as `A ♀ B`.
    - In the body of a `script`, `movement`, or `mart`, such a character used to be an error. Now, `lock♀` is written to the output as it is.
    - A name with such a character attached is a different name: with `const A = 5`, `A♀` is no longer replaced with `5 ♀`.
    - Such a character directly before a string is now the string's type, like `ascii` in `ascii"Hi"`. Previously, it was ignored in `msgbox(♀"Hi")`.
    - Invisible characters are still never part of a name: non-ASCII spaces, such as the no-break space, zero-width characters, and the byte-order mark.
- Only ASCII digits are now numbers, and only ASCII whitespace is now trimmed from the end of a `raw` block.
- In the `replacement` of a `textReplacements` entry with `"regex": true`, `$1` can now be directly followed by a non-ASCII letter, as in `$1é`. Previously, both were dropped.
- A negative `var_name_arg_position` in `command_config.json` now results in an error instead of a crash.
- The details in the error messages for invalid JSON config files are worded differently. On Windows, so are the ones for files that can't be opened.
- On Windows, non-ASCII characters in messages are garbled in a console that doesn't use the UTF-8 code page.
- Scripts with an extreme amount of nesting, such as more than a thousand `if` statements inside each other, can now crash Poryscript.

### Removed
- Remove the Go packages. Go programs that import them can keep using version 3.6.1.

### Fixed
- Fix bug where positions at the very end of a file that ends with a newline reported a UTF-8 character position of `1` instead of `0` (affects positions reported to the language server).
- Fix bug where the list of valid fontIDs in the "unknown fontID" error message was printed in random order.
- Fix bug where the end position of a raw string (`` `...` ``) included the character after the closing backtick (affects positions reported to the language server).
- Fix bug where the end position of a number starting with `0`, such as `0x1F`, was one character short when the number was at the very end of a file (affects positions reported to the language server).
- Fix bug where `||` was given higher precedence than `&&` in conditions like `a && b && c || d` and `a && (b) || c` (changes the output of existing scripts that use such conditions).
- Fix bug where the body of a `switch` statement's `default` case was dropped when only empty cases came after it (changes the output of existing scripts).
- Fix bug where empty cases at the end of a `switch` statement ran the `default` case instead of doing nothing (changes the output of existing scripts).
- Fix bug where control flow and labels were emitted twice when the `default` case of a `switch` statement shared the body of a later case (changes the output of existing scripts, but not what they do).
- Fix bug where labels after a `break` statement, or after a `continue` statement inside a `poryswitch`, were missing from the output (changes the output of existing scripts that have such labels).
- Fix bug where `continue` in a `do...while` loop jumped to the start of the loop's body without checking the condition (changes the output of existing scripts that do this).
- Fix bug where line markers were wrong or missing for AutoVar commands used in conditions and `switch` statements (changes the line markers in the output of existing scripts).
- Fix bug where the string type, such as `ascii`, was lost when a `poryswitch` inside a `text` statement used the `_` case (changes the output of existing scripts that do this).
- Fix bug where cases with curly braces couldn't be used in a `poryswitch` inside `moves()`.
- Fix bug where any token was accepted in place of an operator or the closing `)` of a condition or `switch` value (such scripts used to compile and are now an error that names the unexpected token).
- Fix bug where `format()` didn't report a duplicate `fontId` or `maxLineLength` when the first one was its second unnamed parameter (such scripts used to compile and are now an error).
- Fix bug where some duplicate labels weren't reported: a label that is defined twice in the same script, or that clashes with one of that script's auto-generated movement labels, such as `MyScript_Movement_0` (such scripts used to compile and are now an error; most of them already failed in the assembler, but a label after a `break` statement used to be dropped and can now be a duplicate).
- Fix bug where the error for an unknown default font in `format()` was reported at line 0.
- Fix typos in error messages: "mulplier" is now "multiplier" in the errors for repeated movement commands, "separate by" is now "separated by" in the error for an invalid `-s` option, and the quotes around the unexpected token now match in the "missing '(' after var operator" error.

## [3.6.1] - 2026-05-31
### Fixed
- Fix bug where comments inside multiline strings weren't properly stripped.

## [3.6.0] - 2026-02-15
### Added
- Add multi-line string support.
    - Inspired by HexManiacAdvance
- Add text-replacement support to `font_config.json`.

## [3.5.2] - 2025-02-16
### Fixed
- Fix bug where invalid `mapscripts` syntax wasn't raising an error.

## [3.5.1] - 2024-11-24
### Fixed
- Fix bug where `\N` didn't respect `numLines` when using `format()`.

## [3.5.0] - 2024-11-10
### Added
- Movement can now be inlined within commands using a special `moves()` operator, similar to text. For example:
  ```
  applymovement(OBJ_EVENT_ID_PLAYER, moves(
      walk_left * 4
      face_down
  ))
  ```
- Print a warning message when `numLines` is missing from a font's config. Defaults to `numLines=2` in that case, rather than `0`.
- Added `msgbox` to the default `command_config.json`, since `msgbox(.., MSGBOX_YESNO)` would be a very common use case.

### Changed
- Multi-line string literals will now remove newline characters, and separate each line by a space character instead.
    - This should rarely, if ever, be used. But the previous behavior resulted in invalid compiled scripts.

## [3.4.0] - 2024-08-15
- Add support for AutoVar commands.
    - AutoVar commands can be used in place of the `var` operator to streamline comparisons.
    - AutoVar commands are defined in a new config file `command_config.json`.
- Fix missing semicon character in FireRed/LeafGreen font config

## [3.3.0] - 2024-01-15
- Add ability to configure number of lines used by `format()`. For example, this is useful if the text is intended to render in, a 3-line textbox (instead of the usual 2).
    - Additionally, `format()` now accepts named parameters, and `numLines` has been included in `font_config.json`.

## [3.2.0] - 2023-12-02
### Added
- Add `-lm` option for [C Preprocessor line markers](https://gcc.gnu.org/onlinedocs/gcc-3.0.2/cpp_9.html) to improve error messages.
    - `-lm` is enabled by default. You can specify `-lm=false` to disable line markers in the compiled output.

## [3.1.0] - 2023-11-11
### Added
- Add support for configuration of the textbox's cursor width to improve `format()`'s ability to fit text on a line.
    - This is achieved with a new `cursorOverlapWidth` field in `font_config.json`
    - Note, this change also changed the `maxLineLength` of the `1_latin_frlg` font, so existing uses of `format()` could be affected--especially when used in combination with explicit line breaks inside the `format()` text content.
- Add automatic line break (`\N`) support to `format()`

## [3.0.3] - 2023-09-04
### Fixed
- Fix bug where specifying a non-default font id with `format()` would apply the wrong maximum line width configuration.

## [3.0.2] - 2023-05-20
### Fixed
- Fix bug where a `switch` statement with all empty `case` bodies would produce invalid output.

## [3.0.1] - 2023-01-08
### Fixed
- Fix bug where `end` and `return` commands could cause labels to not render.

## [3.0.0] - 2022-11-19
### Changed
- Font configuration file is now called `font_config.json`, and each font in that file contains a `maxLineLength` used by `format()`. The command-line option `-fw` has been renamed to `-fc` to reflect the new name of the font configuration file.

## [2.14.0] - 2022-06-27
### Added
- Add the ability to define sub-labels inside `script` statements. This is useful in some cases where it's more ergonomic to directly jump to a desired location inside a script, similar to C's goto labels.

## [2.13.0] - 2022-06-16
### Added
- Add `mart` statement, which is a convenient way to define a list of items used with the decomp's `pokemart` script command. Prior to this addition, the mart data had to be encoded using Poryscript's `raw` statement.

## [2.12.0] - 2021-12-27
### Added
- Add `value()` operator, which can be used on the right-hand side of a `var()` comparison. It will force a `compare_var_to_value` command to be output. This makes it possible to compare values that occupy the same range as vars (`0x4000 <= x <= 0x40FF` and `0x8000 <= x <= 0x8015`).
- Add ability to author inifinite loops using the `while` statement without any boolean expression.

## [2.11.0] - 2021-10-23
### Added
- Add -l command-line option to define default line length for formatted text.
- Add -f command-line option to define default font id from `font_widths.json` for formatted text.

## [2.10.0] - 2021-04-03
### Added
- Add ability to specify custom directives for text. (e.g. `ascii"My ASCII text"` will result in `.ascii "My ASCII text\0"`)

## [2.9.0] - 2020-09-07
### Added
- Add optional maximum line length parameter to `format()` operator.

## [2.8.1] - 2020-05-06
### Fixed
- Fix bug where `switch` statement `default` case didn't work properly when combined with other cases.

## [2.8.0] - 2020-03-25
### Added
- Add ability to use the NOT (`!`) operator in front of nested boolean expressions. Example: `if (flag(A) && !(flag(B) || flag(C)))`

## [2.7.2] - 2019-11-16
### Fixed
- Fix bug where implicit text labels weren't properly inserted into command arguments.

## [2.7.1] - 2019-11-13
### Fixed
- Fix bug where control codes with spaces in them (e.g. `{COLOR BLUE}`) were not handled properly in `format()`.

## [2.7.0] - 2019-11-05
### Added
- Add support for compile-time switches using the `poryswitch` statement. This helps with language differences or game-version differences, for example.
- Add support for user-defined constants with `const` keyword. This helps with things like defining event object ids to refer to throughout the script.

## [2.6.0] - 2019-10-26
### Added
- Add support for scope modifiers `global` and `local` for `script`, `text`, `movement`, and `mapscripts` statements. This will force labels for be generated with `::` (global) or `:` (local) in the compiled output script.

## [2.5.0] - 2019-10-16
### Added
- Comments can now be used with `//`, in addition to the existing '#' style. This is to support users who want to process Poryscript with the C preprocessor.
- Add `movement` statement, which is used to define movement data. Use `*` as a shortcut for repeating a movement command many times. `step_end` terminator is automatically added to the end of the data.
- Add `mapscripts` statement, which is used to define map scripts. Scripts can be inlined, or simply specified with a label.

### Fixed
- Fix harmless bug where `format()` could result in empty `.string ""` lines in the compiled out.
- Fix bug where `end` command was incorrectly being replaced with a `return`.
- Fix bug where negative numbers were not parsed correctly.

## [2.4.0] - 2019-10-13
### Added
- Add support for text auto-formatting with the `format()` operator. Font widths are loaded from a config JSON file. Specify config file with `-fw <config filepath>`. If `-fw` is omitted, Poryscript will try to load `font_widths.json` by default.

### Changed
- Text is now automatically terminated with a `$` character, so the user doesn't have to manually type it for all pieces of text. Of course, this does not apply to text within `raw` statements.

## [2.3.0] - 2019-10-12
## Added
- Add `defeated()` operator, which is used to check if a trainer has been defeated. Without this new `defeated()` operator, it was impossible to write scripts that checked trainer flags without using `raw`.
- Add `text` statements.

## [2.2.0] - 2019-10-07
### Changed
- Identical implicit texts are now combined into a single text output.

### Fixed
- Fix some potential infinite loops when parsing certain invalid scripts.

## [2.1.1] - 2019-09-14
### Fixed
- Fix bug where hexadecimal numbers were not tokenized correctly, resulting in a space after the `0x` prefix.

## [2.1.0] - 2019-09-11
### Added
- Add implicit truthiness checks for `var()` and `flag()` operators.
- Add NOT (`!`) prefix operator for `var()` and `flag()` operators.

### Changed
- Errors are now prefixed with `PORYSCRIPT`, and they are written to `stderr`, instead of `stdout`.
- The program will no longer panic when handled errors occur.

### Fixed
- Fix parser errors that were not showing the line number of the error.

## [2.0.0] - 2019-09-02
### Added
- Add single-line comments with the `#` character.
- Add `go.mod` file so the project can be built outside of the Go workspace.
- Add `while` loops.
- Add `do...while` loops.
- Add `break` and `continue` statements.
- Add compound boolean expressions.
- Add output optimization which significantly simplifies and shrinks the resulting compiled scripts. Turn off optimization by specifying `-optimize=false`.
- Add `switch` statements.

### Changed
- `raw` no longer takes a label name.
- Removed `raw_global`, since there is no longer a concept of being global or local for `raw`.

### Fixed
- Inline texts are now generated with labels that are prefixed to their parent script's name. Otherwise, they would easily clash with external scripts because they were all simply named `Text_<num>`.

## [1.0.0] - 2019-08-27
Initial Release

[Unreleased]: https://github.com/huderlem/poryscript/compare/3.6.1...HEAD
[3.6.1]: https://github.com/huderlem/poryscript/compare/3.6.0...3.6.1
[3.6.0]: https://github.com/huderlem/poryscript/compare/3.5.2...3.6.0
[3.5.2]: https://github.com/huderlem/poryscript/compare/3.5.1...3.5.2
[3.5.1]: https://github.com/huderlem/poryscript/compare/3.5.0...3.5.1
[3.5.0]: https://github.com/huderlem/poryscript/compare/3.4.0...3.5.0
[3.4.0]: https://github.com/huderlem/poryscript/compare/3.3.0...3.4.0
[3.3.0]: https://github.com/huderlem/poryscript/compare/3.2.0...3.3.0
[3.2.0]: https://github.com/huderlem/poryscript/compare/3.1.0...3.2.0
[3.1.0]: https://github.com/huderlem/poryscript/compare/3.0.3...3.1.0
[3.0.3]: https://github.com/huderlem/poryscript/compare/3.0.2...3.0.3
[3.0.2]: https://github.com/huderlem/poryscript/compare/3.0.1...3.0.2
[3.0.1]: https://github.com/huderlem/poryscript/compare/3.0.0...3.0.1
[3.0.0]: https://github.com/huderlem/poryscript/compare/2.14.0...3.0.0
[2.14.0]: https://github.com/huderlem/poryscript/compare/2.13.0...2.14.0
[2.13.0]: https://github.com/huderlem/poryscript/compare/2.12.0...2.13.0
[2.12.0]: https://github.com/huderlem/poryscript/compare/2.11.0...2.12.0
[2.11.0]: https://github.com/huderlem/poryscript/compare/2.10.0...2.11.0
[2.10.0]: https://github.com/huderlem/poryscript/compare/2.9.0...2.10.0
[2.9.0]: https://github.com/huderlem/poryscript/compare/2.8.1...2.9.0
[2.8.1]: https://github.com/huderlem/poryscript/compare/2.8.0...2.8.1
[2.8.0]: https://github.com/huderlem/poryscript/compare/2.7.2...2.8.0
[2.7.2]: https://github.com/huderlem/poryscript/compare/2.7.1...2.7.2
[2.7.1]: https://github.com/huderlem/poryscript/compare/2.7.0...2.7.1
[2.7.0]: https://github.com/huderlem/poryscript/compare/2.6.0...2.7.0
[2.6.0]: https://github.com/huderlem/poryscript/compare/2.5.0...2.6.0
[2.5.0]: https://github.com/huderlem/poryscript/compare/2.4.0...2.5.0
[2.4.0]: https://github.com/huderlem/poryscript/compare/2.3.0...2.4.0
[2.3.0]: https://github.com/huderlem/poryscript/compare/2.2.0...2.3.0
[2.2.0]: https://github.com/huderlem/poryscript/compare/2.1.1...2.2.0
[2.1.1]: https://github.com/huderlem/poryscript/compare/2.1.0...2.1.1
[2.1.0]: https://github.com/huderlem/poryscript/compare/2.0.0...2.1.0
[2.0.0]: https://github.com/huderlem/poryscript/compare/1.0.0...2.0.0
[1.0.0]: https://github.com/huderlem/poryscript/tree/1.0.0
