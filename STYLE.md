# C++ Style Guide

This is how the C++ port of Poryscript is written. The port should read like the Go code it came from: a reviewer should be able to open `parser/parser.go` and `src/parser.cpp` side by side and follow along line by line. The Go code was removed in unit 7.1; read it with `git show 254a3d4:parser/parser.go`. When this guide doesn't cover something, do what keeps the C++ closest to the Go, and add the rule here in the same change.

## Toolchain

- C++17 and the standard library only, plus `vendor/json11.hpp`/`vendor/json11.cpp` and `vendor/doctest.h`. Never include `<windows.h>`; it defines `TRUE`, `FALSE`, `CONST` and `TEXT` as macros, and those are token type names here. `doctest.h` includes it on Windows, but only in `tests/main.cpp`, so that file never includes a project header.
- The code must build with plain `make` using g++ or clang++ from MSYS2, Ubuntu LTS (WSL) and macOS.

| Build | Flags | Why |
|---|---|---|
| Default `make` (what decomp users run) | `-std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter` | No `-Werror`, so a newer compiler's new warnings never break someone's ROM build. |
| `make STRICT=1`, `make check STRICT=1` and CI | the above, plus `-Werror -Wpedantic -Wold-style-cast -Wnon-virtual-dtor -D_GLIBCXX_ASSERTIONS -g -O1` | Warnings are errors for us, not for users. The switch is not called `DEBUG`, because pokeemerald-expansion passes `DEBUG=1` down to tool Makefiles. |
| `make check STRICT=1 SANITIZE=1`: CI on Linux and macOS | the above, plus `-fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer -Wno-maybe-uninitialized -Wno-unknown-warning-option` | Catches dangling pointers and out-of-range indexing, which Go caught for us. Without `-fno-sanitize-recover=all` a UBSan report doesn't fail the run. `float-cast-overflow` is not part of `undefined`, and json11's `int_value()` on a large number needs it. MinGW has no ASan. With the sanitizers on, g++ 15 reports a false `-Wmaybe-uninitialized` inside libstdc++'s `<regex>`; GCC's manual warns that sanitizers cause these. `STRICT=1` alone keeps that warning. clang++ doesn't know the option and rejects it under `-Werror` unless `-Wno-unknown-warning-option` is there too, which g++ in turn ignores. |

- `-Wno-unused-parameter`: Go interface implementations often ignore parameters (`jump.renderBranchConditions` ignores `enableLineMarkers`).
- Not `-Wshadow`: it fires on the type-switch chain below, which shadows `stmt` the way Go's `if stmt, ok := ...; ok` chains do.
- Vendored code is included with `-isystem vendor` and compiled with `-w`, so it never warns. The files in `vendor/` are byte-identical to upstream; never edit them.

## Files

- Each Go file becomes one header and one source in `src/`, with the same base name: `token`, `lexer`, `ast`, `parse_error`, `parser`, `formattext`, `emitter`, `chunk`, `branch`, `refactor`, `main` (no header). Go standard-library helpers live in `src/goutil.h`/`.cpp`, except those that only pls uses, which are in its own `src/plsutil.h`/`.cpp`.
- `src/poryscript.manifest`, embedded in the Windows tool through `src/poryscript.rc`, makes Windows pass arguments and file names as UTF-8, so the code never converts them. The test runner doesn't embed it. Windows versions before 10 1903 ignore it.
- A header holds struct definitions, function declarations and constants. Every function body goes in the `.cpp`, even one-liners like `TokenLiteral()`. The only exceptions are `virtual ~Statement() = default;` and the other `= default` virtual destructors, and the templates (`fmtSprintf` and its `fmtArg` in `goutil.h`, and a few JSON ones in pls's `plsutil.h`), which the compiler needs to see.
- Header structs follow Go's order, except that a type used by value, or as a smart pointer's or container's element, moves up above its first user (`BlockStatement` and `Identifier` above `ScriptStatement`). So does a `using` alias for a function type that a declaration in the header uses; if the alias needs a type defined below it, forward-declare that type just above it (`struct Parser;` above `poryswitchListValueParser`). Types that move above the same user keep Go's order among themselves.
- Definitions in a `.cpp` follow the Go file's order, so diffs line up. After the includes, each `.cpp` declares all of its `static` functions, in definition order.
- An unexported (camelCase) Go function is `static` in its `.cpp`. If another file or a test calls it, it is declared instead at the bottom of the header, under `// Internal to the <package> package.`
- Use `#pragma once`. Include what you use; use a forward declaration only to break a header cycle, or for a function-type alias as above.
- Include order, each group alphabetical and separated by a blank line: the file's own header; C++ standard headers (`<map>`); vendored headers (`"json11.hpp"`); project headers (`"lexer.h"`).
- Everything is inside `namespace poryscript {` ... `}  // namespace poryscript`, not indented. Never write `using namespace`; always write `std::`. The one exception is `main()`, which C++ requires at global scope: it comes after the closing brace and writes `poryscript::`.

## Names

- Keep every Go type, function, method, field, parameter and local name verbatim, including capitalisation and misspellings (`ScopeStatment`). Go's `New` functions become constructors. Other constructor-like functions (`NewLintParser`, `NewParseError`) keep their names and return by value.
- Rename only when C++ forces it, and use exactly these renames:
  - `token.EOF` becomes `EOF_TOKEN`, because `<cstdio>` defines an `EOF` macro. Its value stays `"EOF"`.
  - `char` becomes `ch` and `operator` becomes `op`, because they are C++ keywords. In goutil, the `new` parameter of `strings.ReplaceAll` becomes `replacement` and the `template` parameter of `regexp.ExpandString` becomes `tmpl`, for the same reason.
  - Locals named after a type would hide it: `impData` becomes `resultImpData` (Go already uses that name in `parseSwitchStatement`), `chunk` becomes `curChunk`, `jump` becomes `branchJump`, and `options` becomes `opts`. A Go local named after a package (`parser`, `emitter`) keeps its name.
- When a field has the same name as its type (`Token Token`, `Type Type`, `Fonts Fonts`), spell the type `poryscript::Token`, inside that struct too. Unqualified, g++ rejects it: "changes meaning of 'Token'". This applies to every use of the type in that struct, including members before the one with the clashing name: `poryscript::Type Operator;` above `poryscript::Type Type;`, and `std::vector<poryscript::Token>` in a struct with a `Token` field. clang++ accepts the unqualified earlier use, so only g++ catches it.
- Go's receiver (`p.`, `c.`) is dropped; fields are accessed without `this->`. The exception is a function that also has a local or parameter with the same name as a field. There, write `this->` on that one field, at every one of its uses in that function; the other fields stay bare. Known cases: `chunk::splitChunkForBranch` (`returnID`) and `Parser::parseFormatStringOperator` (`maxLineLength`). Neither the compiler nor `-Wall` catches the mistake; `returnID = returnID;` compiles cleanly.

```go
returnID = newChunk.id
c.returnID = newChunk.id
```
```cpp
returnID = newChunk->id;
this->returnID = newChunk->id;
```

## Comments

- Carry over every Go comment verbatim, and add none. Most Go functions have no doc comment, and inventing them is how a port turns into slop.
- A Go doc comment goes on the header declaration. For a `static` function, it goes on the definition in the `.cpp`. An override carries the comment Go has on that method, or none.
- The only added comments are the ones this guide prescribes: the internal-section marker, `FromJson` doc lines, notes about recorded divergences, the doc comments in `goutil.h`/`.cpp` and pls's `plsutil.h`/`.cpp`, which name the Go function matched and any limit, the comments of pls's `jsonrpc2` (see "poryscript-pls"), and test comments that record where expected values came from (such as the Go version) or why a case exists.
- A bug that Go 3.6 (or the Go poryscript-pls) has and the C++ fixes (unit 2.3 and later) gets one comment line at each fix site, starting with `Go` and saying what Go does there: `// Go accepts any token here.` Change the ported code as little as possible around it. A function or type the fix needs that Go doesn't have sits just above its first user and has one doc comment, as a Go function would; the reasons behind its code go in that comment, not inside it. A corrected typo in a message gets no comment.

## Formatting

- 4 spaces, no tabs. No line-length limit: break lines where the Go breaks them.
- Function definition braces go on their own line; that is the convention of pokeemerald's C/C++ tools, where this code lives. All other braces (`if`, `for`, `struct`, `namespace`, lambdas) stay on the same line, and `} else {` is cuddled, as in Go.
- Always use braces on `if`/`for`/`while` bodies, even one-liners, as Go requires.
- `T* x` and `const T& x`: the `*`/`&` attaches to the type. One declaration per line.

## Types and values

- Go `int` is `int`, `int64` is `int64_t`, `uint` and `uint64` are `uint64_t` (a negative `int` converted to `uint` wraps to 64 bits), `rune` is `char32_t` (except in the lexer, see "The lexer"), and `byte` is `char` (cast to `unsigned char` before comparing with values above 0x7F). Go's `int` is 64-bit and C++'s is 32-bit. User input larger than 32 bits (huge `format()` widths, for example) is a recorded divergence; don't thread `int64_t` through to avoid it.
- Indices and counts are `int`, never `size_t`. Convert at the point of use with the functional cast, mirroring Go's `int(x)`: `i == int(curChunk->statements.size()) - 1`. `-Wold-style-cast` doesn't flag that form. Never subtract from an unconverted `size()`, because an empty container underflows.
- Initialise every scalar, both struct fields (`int LineNumber = 0;`) and locals, because Go zero-initialises and C++ doesn't.
- Every Go type becomes a `struct` with no `public:`/`private:` sections. Go's capitalisation already marks what is internal, and Go tests reach unexported fields.
- Go string types become an alias plus constants: `using Type = std::string;` and, in the header, `static const Type SCRIPT = "SCRIPT";`. Unexported string constants are `static const std::string` in the `.cpp`, and integer constants are `constexpr int`. `iota` enums become an unscoped `enum breakType { breakNewline, breakScroll, breakPage };`. An enum that Go code converts from an unchecked `int` (pls does, for `StringStyle`) gets a fixed type, `enum StringStyle : int`, because converting an out-of-range value is undefined behavior without one.
- A method of a Go type that becomes an enum is a function that takes the value, and is `static` if only its file calls it: `k.getDetail()` is `getDetail(k)`.
- Never use `inline` for a non-`constexpr` constant in a header. MSYS2's clang++ initialises `inline` variables out of order across files, which left the `keywords` table in `token.cpp` full of empty strings. With `static const`, each file has its own copies, initialised before any table below the `#include`. The order between files is still undefined, so a namespace-scope initialiser must never call a function from another `.cpp` that reads a table or string constant (`GetIdentType`, `IsStringLikeToken`).
- Go composite literals:
  - Built straight into a field or a fresh local: assign the fields in place, one per line, in Go's order.
  - Passed to `append`, a call or `return`: first build it in a local named `new` plus the type name (`newSourceLinePosition`, `newWarning`), then pass that. If the name is taken in that scope, wrap the build in its own `{ }` block.
  - `&T{...}` of a type held by `std::shared_ptr` (`*chunk`, `*jump`) follows the same two rules, starting from `auto x = std::make_shared<T>();`.
- An embedded Go field becomes an ordinary field named after its type, which is how Go code refers to it: `poryscript::ComparisonValueType ComparisonValueType = NormalComparison;`.
- Constructors set fields in a member-initialiser list, in declaration order (`-Wreorder` checks this), never by assignment in the body. Leave out the fields Go sets to an empty slice, map or struct, because that is their default. A by-value parameter the object keeps is moved in (`l(std::move(l))`). Statements Go runs after its composite literal go in the body:

```go
l := &Lexer{input: input, lineNumber: 1}
l.readChar()
```
```cpp
Lexer::Lexer(const std::string& input)
    : input(input), lineNumber(1)
{
    readChar();
}
```

- Mark a member function `const` when it doesn't modify the object. One-argument constructors are `explicit`, except those of `jsonrpc2::error` in pls. Overrides say `override`.
- `auto` is required for `std::make_unique`/`std::make_shared` initialisers. `auto*` is required for `dynamic_cast` results, and `auto` for iterators and structured bindings. Spell the type everywhere else.

## Control flow

- Go `switch` on a string becomes an `if`/`else if` chain in Go's case order: `case a, b:` becomes `x == a || x == b`, and `default:` becomes the final `else`. A tagless `switch` also becomes an `if` chain.
- Go `switch` on an integer, rune or enum becomes a C++ `switch`. Every case ends in `break;` or `return`, and `case a, b:` becomes stacked labels.
- `for {` becomes `while (true) {`, and `for cond {` becomes `while (cond) {`.
- Go's `range` over a string yields runes, not bytes. Decode with a structured binding, and advance at the end of the body:

```cpp
int i = 0;
while (i < int(s.size())) {
    auto [ch, size] = utf8DecodeRuneInString(s, i);
    ...
    i += size;
}
```

If the body has a `continue`, advance before it can run: loop on `next`, start the body with `int i = next;`, and put `next += size;` right after the decoding (`splitOnLineBreakEscapes`).

## Containers and strings

| Go | C++ | Notes |
|---|---|---|
| `var xs = []struct{...}{...}` at package level | `static const struct { ... } xs[] = {...};` | Keeps the struct unnamed, as in Go. |
| `[]T` | `std::vector<T>` | `append(xs, ys...)` is `xs.insert(xs.end(), ys.begin(), ys.end())`. For move-only elements, use a `for` loop with `std::move`. If `ys` is a call, store its result in a local first (`bodyChildren`), because both iterators must come from the same vector. `append([]T{x}, ys...)` starts from a local built as `std::vector<T> xs = {x};`. |
| `xs[a:b]` | `std::vector<T>(xs.begin() + a, xs.begin() + b)` | A copy. None of the Go code writes through a slice alias. |
| `map[K]V` | `std::map<K, V>` | Ordered and deterministic. Iteration is in byte order, the same order as Go's `sort.Strings`, so where Go collects and sorts map keys (the valid fontIDs list in `FormatText`) a plain loop over the map gives the same result. |
| `map[K]struct{}` | `std::set<K>` | |
| `map[ast.Statement]int` | `std::map<const Statement*, int>` | Keyed by node identity, as in Go. Never iterate one: the order would be that of memory addresses. |
| struct map key (`textKey`) | a `std::pair` alias, commented with the field names | Keys need `operator<`, and we don't overload operators. |
| `v, ok := m[k]` | `if (auto it = m.find(k); it != m.end())` | For existence only, use `m.count(k) > 0`. A key known to be present is read with `m.at(k)`. |
| `m[k]` as a read | `m[k]`, but only where an inserted zero can't be observed | Allowed only when the map is never iterated, sized or membership-tested (`caseValues`, `jumpChunks`, `inlineTextCounts`). Read `FontConfig.Fonts` with `find` and an explicit zero fallback; an inserted entry would suppress the "unknown fontID" error. Where `parser.go` reads `p.fonts.Fonts[fontID].X`, copy the font into a local once per function, after `fontID` is final, and read the fields from it: `Fonts font;`, then `if (auto it = fonts->Fonts.find(fontID); it != fonts->Fonts.end()) { font = it->second; }`, then `maxWidth = font.MaxLineLength;`. |
| `v, ok := m[k]`, then `if !ok { v, ok = m["_"]; if !ok && ... }` | `auto it = m.find(k); if (it == m.end()) { it = m.find("_"); ... }` | Then, `if (it != m.end()) { v = it->second; }` into a `v` that starts out zero. For a map of move-only values, that is `std::move(it->second)`. If one function does this twice, the iterators are named after their value (`statementsIt`, `impDataIt`). |
| `xs[i]`, where `i` comes from user input that Go doesn't check | `xs.at(i)` | Go panics when `i` is out of range; `[]` would be undefined behavior. These are `var_name_arg_position`, which can be negative, and in `refactor`, the token index of `IsFormatStringToken` and the line number of a token passed to `ComputeConversionIndent`. |
| `strings.Builder` | `std::string sb;` with `sb += ...` | `Len()` is `size()`, `Reset()` is `clear()`, `String()` is `sb`. A `*strings.Builder` parameter is `std::string& sb`. |
| `s[a:b]` on a string | `s.substr(a, b - a)` | `substr` takes a length, not an end. |
| `s[a:b]` on a string, where Go panics for some callers' `a` and `b` | goutil's `stringSlice(s, a, b)` | It throws where Go panics. `substr` doesn't: it accepts a negative length. Used in `ExtractTokenSourceText`. |
| `a, b, found := strings.Cut(s, sep)` | `int i = stringsIndex(s, sep);`, then `s.substr(0, i)` and `s.substr(i + 1)` | `found` is `i != -1`. Only the fixture runners use it, with a one-character `sep`. |
| `len(s) > 0` | `!s.empty()` | |

## Pointers and ownership

Every pointer-typed Go field is listed here. A new one goes in this table first.

| Go | C++ |
|---|---|
| `Name *Identifier` (every statement) | `Identifier` by value; nothing checks it for nil |
| `Program.TopLevelStatements`, `BlockStatement.Statements` | `std::vector<std::unique_ptr<Statement>>` |
| `ScriptStatement.Body`, `ConditionExpression.Body`, `IfStatement.ElseConsequence` | `std::unique_ptr<BlockStatement>` |
| `IfStatement`/`WhileStatement`/`DoWhileStatement.Consequence` | `std::unique_ptr<ConditionExpression>` |
| `IfStatement.ElifConsequences`, `SwitchStatement.Cases` | `std::vector<std::unique_ptr<...>>` |
| `SwitchStatement.DefaultCase` | `std::unique_ptr<SwitchCase>` |
| `SwitchCase.Body` | `std::shared_ptr<BlockStatement>`: the default body is stored in `Cases` and in `DefaultCase`. `parseSwitchBlockStatement` returns a `std::shared_ptr<BlockStatement>` for the same reason |
| `MapScript.Script`, `TableMapScriptEntry.Script` | `std::unique_ptr<ScriptStatement>` |
| `BinaryExpression.Left`/`Right`, `ConditionExpression.Expression` | `std::unique_ptr<BooleanExpression>` |
| `OperatorExpression.PreambleStatement` | `std::unique_ptr<CommandStatement>` |
| `BreakStatement.ScopeStatment`, `ContinueStatement.LoopStatment`, `Parser.breakStack`/`continueStack` | `const Statement*` |
| `ParseProgram()` result | `std::unique_ptr<Program>` |
| `Parser.l` | `Lexer` by value; `main` has `Parser parser(Lexer(input), ...)` |
| `Parser.fonts`, `AutoVarCommand.VarNameArgPosition`, `autoVarOperand` | `std::optional<T>` |
| `Parser.inlineMovements` | `std::vector<std::unique_ptr<MovementStatement>>`, moved into the program |
| `Parser.textStatements` | `std::vector<const TextStatement*>` |
| `impText.command`, `impMovement.command` | `CommandStatement*`; the parser writes through them |
| `*impData` | `impData` by value; nil and empty mean the same |
| `Emitter.program` | `const Program*` |
| `*chunk` (in `remainingChunks`, `finalChunks` and results), `chunk.branchBehavior`, `*jump` and other `brancher` results | `std::shared_ptr`: Go keeps using them after handing them to a container, and `unique_ptr` would force reordering |
| `chunk.statements` | `std::vector<const Statement*>`, filled by the emitter-local `statementPointers(statements)`, which has no Go counterpart and sits just above its first user |
| `conditionDestination.operatorExpression`, `leafExpressionBranch.preambleStatement` | `const T*` |
| `leafExpressionBranch.truthyDest` | `conditionDestination` by value |
| `switchBranch.cases`, `switchBranch.defaultCase` | `std::vector<switchCaseBranch>`, `std::optional<switchCaseBranch>` |
| `chunkBodies map[int]*strings.Builder` | `std::map<int, std::string>`, with `std::string& sb = chunkBodies[chunkID];` |
| `compiledTextReplacement.regex` | `std::optional<std::regex>` |
| `poryscriptServer.connection` (pls) | `std::unique_ptr<jsonrpc2::Conn>`; functions that Go passes it to take a `jsonrpc2::Conn&` |

- A Go local that copies a struct which is move-only in C++ (`frame := ms.TableMapScripts[0].Entries[0]`) becomes a `const T&`.
- A parameter that doesn't take ownership is `T*` or `const T*`, even when the caller holds a smart pointer; pass `.get()`.
- A parameter that takes ownership (`parseRightSideExpression`'s `left`) is a `std::unique_ptr<T>` by value, passed with `std::move`.
- Compare with `nullptr` explicitly, and use `has_value()` on optionals. Never write `new` or `delete`.

## AST and type switches

Go interfaces become abstract structs with an `= default` virtual destructor and pure virtual methods. A Go type derives from an interface exactly when it implements it: `Node`, `Statement : Node`, `BooleanExpression`, and the emitter's `brancher`. Go's marker methods (`statementNode()`, `booleanExpressionNode()`, `expressionNode()`) are dropped. `ParseError` is the only other use of inheritance. `AllChildren()` returns `std::vector<const Statement*>`.

A type assertion or type switch becomes a chain of `dynamic_cast` tests, in Go's order. I rejected the alternatives: a visitor adds two methods per node and hides the control flow, a `Kind` enum is a redesign, and `std::variant` needs templates at every call site.

```go
mapScriptsStmt, ok := stmt.(*ast.MapScriptsStatement)
if ok {
	output, err := e.emitMapScriptStatement(mapScriptsStmt, textLabels)
	if err != nil {
		return "", err
	}
	sb.WriteString(output)
	i++
	continue
}
```
```cpp
if (auto* mapScriptsStmt = dynamic_cast<const MapScriptsStatement*>(stmt.get())) {
    std::string output = emitMapScriptStatement(mapScriptsStmt, textLabels);
    sb += output;
    i++;
    continue;
}
```

A test-only assertion, `_, ok := stmt.(*ast.TextStatement)`, becomes `dynamic_cast<const TextStatement*>(stmt.get()) != nullptr`.

## Functions

- Pass `std::string`, structs and containers as `const T&`. Pass `int`, `bool`, `char32_t` and enums by value. Not `std::string_view`: it dangles when the source string is a temporary, and C++17's `std::map<std::string, V>::find` doesn't accept it.
- Never return a reference into an argument; return by value (`jsonField`). GCC 13 and later warn (`-Wdangling-reference`) when a caller binds such a result to a `const T&` and another argument is a temporary, such as a string literal passed as `const std::string&`.
- If the Go function reassigns a parameter (`text = strings.ReplaceAll(text, ...)`), take that parameter by value. A slice that Go takes, appends to and returns (`remainingChunks`) is a non-const reference instead, and not a result.
- A Go pointer parameter used to write back a scalar or a builder (`chunkCounter *int`, `sb *strings.Builder`) becomes a non-const reference.
- Two results are returned as `std::tuple`, with `return {a, b};` and `std::move(x)` for move-only values, and the caller unpacks them with a structured binding, `auto [value, offsets] = ...;`.
  - A result that isn't needed is still named, and not used. Don't declare variables first to `std::tie` them, and never use `std::get<N>`. If the results have to go into variables that exist, bind new names and assign.
  - Three or more results of which some have the same type are a small struct with named fields (`lineWidth`, `doWhileChunks`), because a tuple's could be swapped unnoticed. So are two that are passed on together (`textValue`). Three of different types can stay a tuple (`parseSwitchStatement`).
  - Tests may use `std::tie` to call a function repeatedly.
- Go named results become locals, declared and initialised at the top and returned explicitly. If Go never assigns to them (`literalSourcePosition`), leave them out.
- Go closures become lambdas capturing `[&]`; none of them outlive their scope. A `func(...)` parameter or type is a `std::function`, behind a `using` alias if Go names the type (`poryswitchListValueParser`).
- Package-level `var` tables are `static const` in the `.cpp`. One that another file reads (`KeywordCommands`) is `extern const` in the header instead. Never construct a `std::regex` at namespace scope: a throw there calls `std::terminate` before `main`.

## Errors

The rule: a function that fails throws, and returns only its value. An error with a source position is a `ParseError`, and any other is a `std::runtime_error` with Go's message. This replaces Go's `(value, err)`. pls's own functions still return `std::tuple<T, std::string>` or `std::tuple<T, jsonrpc2::error>`; see "poryscript-pls".

- `ParseError` derives from `std::runtime_error`, as Go's implements `error`. It is the one struct whose constructor takes its fields:
  - The constructor fills the start fields from `tok1` and the end fields from `tok2`, matching `parse_error.go`.
  - `NewParseError(tok, m)` returns `ParseError(tok, tok, m)`, and `NewRangeParseError(t1, t2, m)` returns `ParseError(t1, t2, m)`.
  - The fields are never modified after construction. Never override `what()`; returning the `c_str()` of a string built inside it would dangle.
  - There is no `Error()` member, because `what()` already holds that text. Go's `err.Error()` becomes `e.what()`.
  - `ParseError` has no default constructor. The test helper `parseExpectedError`, which fills a zero `ParseError` through a table of field pointers, fills two local `Token`s through the same table instead (`&tok1.LineNumber`, `&tok2.EndLineNumber`, ...) and returns `NewRangeParseError(tok1, tok2, message)`.

```cpp
ParseError::ParseError(const Token& tok1, const Token& tok2, const std::string& message)
    : std::runtime_error(fmtSprintf("line %d: %s", tok1.LineNumber, message)),
      LineNumberStart(tok1.LineNumber), LineNumberEnd(tok2.EndLineNumber),
      CharStart(tok1.StartCharIndex), Utf8CharStart(tok1.StartUtf8CharIndex),
      CharEnd(tok2.EndCharIndex), Utf8CharEnd(tok2.EndUtf8CharIndex), Message(message)
{
}
```

- The parser, and the emitter's duplicate-label check in `chunk.renderStatements`, `throw NewParseError(...)` wherever Go returns one. The emitter's `checkScriptLabels`, which Go doesn't have, throws one too. The `error` result disappears from the signature.
- Position-less errors that Go passes up to `main` throw a `std::runtime_error` with Go's message: the emitter's "could not emit ..." errors, and the lexer's invalid UTF-8 `panic`. The latter is a recorded change: Go panicked and exited 2; C++ prints `PORYSCRIPT ERROR: ...` and returns 1.
- `main` catches `const std::exception& e` once, around everything but the `_WIN32` calls that set binary mode, prints `PORYSCRIPT ERROR: ` + `e.what()`, and returns 1. pls catches `const ParseError&` to read the position fields, then `const std::exception&` for the errors without a position.
- The errors that `main.go` handles with `log.Fatalf("PORYSCRIPT ERROR: ...")` are thrown too, as a `std::runtime_error` with the text after that prefix. So the functions in `main.cpp` return no errors, and only `main` prints them.
- `os.Exit(n)` is `std::exit(n)`. Only `parseOptions` calls it.
- A caller that adds to an error or carries on without the value catches `const std::runtime_error&` around just that call:
  - `readCommandConfig` adds "Failed to read command config file: ", or "Failed to load ...".
  - `parseFormatStringOperator` turns `FormatText`'s error into a `ParseError`, or ignores it when linting.
  - `Parser::loadFonts`, the only caller of `LoadFontConfig`, ignores the error, or prints it as a warning for a `format()`.
- `LoadFontConfig` and `FontConfigFromJson` fill in a `FontConfig&` instead of returning one, because `format()` goes on with the valid part of an invalid file, as in Go.
- A `textReplacements` regex that fails to compile throws a `std::runtime_error` from `compileReplacements`, with Go's message. It is always an error, even where every other problem with the font config is ignored, so `loadFonts` calls `compileReplacements` outside its `try`. This is a recorded change: Go returned it through `LoadFontConfig`.
- These still return an error or `ok`, because their callers handle it on the spot and exceptions would only add a `try` to each:
  - `strconvParseInt`, which returns `std::tuple<int64_t, std::string>`. `format()` ignores its error, `* N` in a movement puts it in a message, and the flag parser needs the value and the error.
  - The flag parser: `flagFlagSet::Parse` and `flagFlag::Set` return the error text, which is empty if there is none.
  - The JSON checks `jsonCheckType` and `jsonInt`, and the static `FromJson` functions that use them, record the first error in a `std::string& err` and go on to the next field. The function that starts with an empty `err` throws it at the end.
  - `(value, ok)` stays `std::tuple<..., bool>` (`FindStringTokenAtPosition`).
- Most of `expectPeek`'s callers replace its error, so it returns `std::optional<ParseError>` instead of throwing:

```go
if err := p.expectPeek(token.IDENT); err != nil {
	return nil, nil, NewRangeParseError(p.curToken, p.peekToken, "missing name for script")
}
```
```cpp
if (std::optional<ParseError> err = expectPeek(IDENT)) {
    throw NewRangeParseError(curToken, peekToken, "missing name for script");
}
```

At the two call sites that return `err` itself, write `throw *err;`.

The only places that catch an exception are `main`, the callers listed above, pls's handlers, tests, the two `catch (const std::regex_error& e)` around compiling a regex (`compileReplacements` rethrows it as a `std::runtime_error`, and `ParseMiscTokens` in pls logs it and returns no tokens), and in pls, the one around `ParseMiscTokens` in `getAndCacheMiscTokensInFile` and those around poryscript's functions (see "Calling poryscript in pls"). No other exception types, except what `at()`, `stringSlice` and `std::string(n, ' ')` throw where Go panics (see "Containers and strings"), and the `std::logic_error` of a wrong `fmtSprintf` call.

## The lexer

The lexer no longer follows Go's: it works on bytes, not runes. The constructor checks once that the whole input is valid UTF-8, so nothing after it decodes characters.

- Digits and whitespace are ASCII only, and any non-ASCII character is a letter of an identifier. There are no Unicode tables.
- The exception is the short fixed list in `invisibleCharSize`: non-ASCII spaces, zero-width characters and the byte-order mark. Outside strings, comments and raw blocks, each is an ILLEGAL token of its own, because in a name nobody would see it.
- Byte columns count bytes, and UTF-8 columns count characters: every byte except the continuation bytes (`(ch & 0xC0) == 0x80`).

## Go standard library

`src/goutil.h` holds the standard-library functions the Go code uses, named `<package><Function>` (`stringsSplit`, `utf8DecodeRuneInString`, `fmtSprintf`). Each is documented as matching its Go namesake, edge cases included, and is tested in `tests/goutil_test.cpp`. Add one only when there is no std one-liner and poryscript's own `src/` uses it; one that only pls needs goes in pls (see "Helpers in pls").

| Go | C++ |
|---|---|
| `fmt.Sprintf`, `fmt.Errorf` | `fmtSprintf(format, ...)`, which takes `std::string`, `const char*`, `char` and integers as they are, never as `.c_str()`. Its verbs are `%s`, `%d`, `%02x` and `%%`. Copy Go's format string verbatim, so user-visible messages can be grepped in both codebases. Only the typos listed in the CHANGELOG of 4.0.0 are corrected. Always write the format as a literal in the call. An argument of any other type doesn't compile, but nothing checks the arguments against the format until the call runs, when a wrong number or type throws a `std::logic_error`. The test in `tests/fmtsprintf_test.cpp` counts the arguments of every call in `src/`, in pls too, and fails if a call's format is not a literal on the line of the call. It can't check their types, so every message needs a test that produces it. The exceptions are the few that no input can produce, each marked with an `// Unreachable: ` comment that says why, and those in `main.cpp`, which the test runner leaves out: run the tool to see them. Go's `%v` on an int is `%d`. For `%s` on a slice, or `%q`, build the text Go would print. The only `%q`, in `chunk.renderStatements`, is written `\"%s\"` without escaping, because its argument is a token literal and the parser never produces a statement that reaches it. A string is cut off at its first NUL byte, which Go would print. |
| `strings.Split`, `SplitN`, `Join`, `Index`, `ReplaceAll`, `HasSuffix`, `ContainsAny`, `TrimLeft`, `TrimRight` | `stringsSplit` and so on. `stringsIndex` returns -1 on a miss, like Go. |
| `strings.Repeat(" ", n)`, `sort.Ints` | `std::string(n, ' ')`, `std::sort`. For a negative `n`, Go panics and `std::string` throws a `std::length_error`. |
| `utf8.DecodeRuneInString`, `RuneCountInString`, `RuneError`, `sb.WriteRune`, `string(r)` | `utf8DecodeRuneInString(s, offset)` returning `std::tuple<char32_t, int>`, `utf8RuneCountInString`, `utf8RuneError`, `utf8AppendRune(sb, r)`, `stringFromRune(r)` |
| `strconv.ParseInt(s, 0, 64)` | `strconvParseInt(s)` returning `std::tuple<int64_t, std::string>`, with Go's base prefixes and error text. The one difference is an unprintable non-ASCII character in `s`, which Go escapes in the error; an INT token can't contain one. Where Go discards the error, write `auto [num, err] = ...` and don't use `err`. |
| `regexp` | `controlCodeRegex` is ported as a hand-written scan in `processControlCodes`, because libstdc++'s recursive matcher overflows the stack on a few thousand characters. User-supplied patterns (font config `textReplacements`) are compiled with `std::regex` in its default ECMAScript grammar; this replaces Go's RE2 syntax and is a recorded change (see REWRITE.md). `regexp.Compile`'s error is a `std::regex_error`, which `compileReplacements` catches and rethrows as a `std::runtime_error` with Go's message; the detail at the end differs between standard libraries. Matching is on bytes. `FindAllStringSubmatchIndex(s, -1)` is a loop over `std::sregex_iterator`, which finds more empty matches than Go (see W8 in REWRITE.md). The loop skips an empty match that starts on a UTF-8 continuation byte, so that a replacement is never inserted inside a character. `ExpandString` is goutil's `regexpExpandString(tmpl, match)`, which keeps Go's rules for `$1` templates, except that a name in a template is ASCII only. |
| `json.Unmarshal` into a tagged struct | `json11::Json::parse`, then a hand-written `T <Type>FromJson(const json11::Json& json)` next to the struct, which throws. It is PascalCase and declared in the header if used outside its file (`CommandConfigFromJson`). One for a nested struct is static and has a second parameter, `std::string& err`. It looks up each tag name exactly, then ASCII case-insensitively (Go's rule) through goutil's `jsonField`. It is an error when a field has the wrong JSON type, or a number isn't an integer or doesn't fit in an `int`; check `number_value()` before calling `int_value()`, which silently truncates and is undefined for a value out of range. A `null` field is left at its zero value, as in Go. As Go does, it records the first error and still fills in the other fields; goutil's `jsonCheckType` and `jsonInt` do the type checks that way. Recorded divergences: json11 can't tell `1.0` or `1e2` from an integer (Go rejects them), and JSON error texts differ from Go's. `tests/json11_test.cpp` records the json11 behaviour this relies on. |
| `ioutil.ReadFile`, `ioutil.ReadAll`, `os.Create` | goutil's `ioutilReadFile(filename)` and `ioutilReadAll(f, name)`, which throw, and `std::fopen(filepath.c_str(), "w+b")`, which opens a file with the same flags as Go. Not `std::ifstream`/`std::ofstream`: they don't promise to set `errno`, and `bytes << file.rdbuf()` reads a directory as an empty file without reporting an error. Always open in binary mode. On `_WIN32`, `main` sets stdin, stdout and stderr to binary. |
| `err.Error()` of an `*os.PathError` | `osPathError(op, path)`, called before anything else can change `errno`. The text matches Go's on Linux for every error poryscript is likely to meet, but it comes from the C library, so a few differ (`ESTALE` is `stale NFS file handle` in Go and `stale file handle` in glibc). On Windows, most differ. |
| `flag` | goutil's `flagFlagSet`, declared as a local named `flag`, so that `flag.Bool("h", false, "...")` reads as in Go. The pointers it returns are `std::shared_ptr`. `flag.Var` with a `Set` method becomes `Func` with a lambda that calls it; the `String` method is dropped, because Go only uses it for the default value. `Parse` and `Usage` return text instead of printing it, and `parseOptions` prints it and exits, so that both can be tested. |
| `fmt.Print`, `log.Printf` | `std::cout << output`, `std::cerr << fmtSprintf(...)` |

## Tests

- One `tests/<name>_test.cpp` per Go test file, using doctest, plus tests for code with no Go counterpart (`json11_test.cpp`, `goutil_test.cpp`, `fmtsprintf_test.cpp`). `make check` builds and runs them all. Each Go `TestX` becomes `TEST_CASE("TestX")`, with the same name and order. A case with no Go counterpart goes after the ported ones, and its name has no `Test` prefix (`InvalidUtf8`). A test for a bug fixed after the port follows the same rule, and is named after the bug (`AndOrPrecedence`). In `goutil_test.cpp`, cases are named after the function they test. Test bodies are inside `namespace poryscript`. A row struct that a helper's declaration needs (`commandArgs`, `labelTest`) sits at the top of the file, above the `static` declarations.
- `tests/main.cpp` is just `#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN` followed by `#include "doctest.h"`. That is the one `#define` outside `vendor/`. The only `#ifdef`s are `_WIN32` in `main.cpp`: one for the headers and one for the calls that set binary mode. A test whose expected text depends on the platform puts just that check in `#ifndef _WIN32`, with a looser check in the `#else`.
- Tests run from the repo root, and fixture paths are rewritten relative to it (`"../font_config.json"` becomes `"font_config.json"`).
- Fixture directories are listed with `std::filesystem`, sorted by filename, as Go's `os.ReadDir` does. Only tests use it, so building poryscript never needs the extra library (`-lstdc++fs`, `-lc++fs`) that GCC 8 and libc++ 8 want for it.
- Each test file has its own `static` copy of a helper that Go defines once per package (`readDir`, `readFixture`). A struct in a test file can't be `static`, so its name must be unique across `tests/`.
- Go benchmarks (`BenchmarkX`) are not ported; doctest has none.
- Go backtick inputs become raw string literals: `R"(...)"`, or `R"PORY(...)PORY"` if the text contains `)"`. Keep `tests/` checked out with LF line endings; unlike Go, a C++ raw string keeps any `\r`.
- `if got != want { t.Fatalf(...) }` becomes `REQUIRE(got == want);`, and `t.Errorf` becomes `CHECK`. doctest prints both sides of strings, numbers, and containers of them, so drop Go's message there. Structs (also inside containers), `char32_t`, `std::optional` and smart pointers print `{?}`, and we don't overload `operator<<`, so keep Go's message with `INFO(fmtSprintf(...));`. `CHECK(a || b)` doesn't compile; write `CHECK((a || b))`. `if a != x || b != y { t.Errorf(...) }` becomes one `CHECK` per comparison.
- Where that message belongs to one check only, attach it with `CHECK_MESSAGE(cond, message)` or `REQUIRE_MESSAGE`, because an `INFO` is also printed by every later failure in its scope. Go's `t.Fatal` with no condition left to test (after a `ParseProgram()` that should have thrown) is `FAIL(message)`, or `FAIL_CHECK(message)` where it is the last statement of a fixture or table-row helper, so that the remaining rows still run.
- A Go helper that returns `false` after `t.Errorf` writes the condition twice, because `CHECK` returns nothing: `CHECK(a == b);`, then `if (a != b) { return false; }`.
- An unchecked type assertion, `x.(*ast.IfStatement)`, panics in Go, so in tests it becomes a local and `REQUIRE(ifStmt != nullptr);`. If the result goes straight to a helper, pass the `dynamic_cast` and let the helper start with the `REQUIRE`. For the same reason, a nil check with `t.Errorf` whose pointer is dereferenced right after is a `REQUIRE`.
- `if err != nil { t.Fatal(err) }` after a call that throws in C++ is just the call: doctest fails the test case and prints `what()`.
- Table-driven tests keep their shape: a local `struct` for the row, a `std::vector` of rows, and a range-`for`. When Go's message uses the row index, the loop is `for (int i = 0; i < int(tests.size()); i++)`, with `const test& tt = tests[i];` and `CAPTURE(i);`. `t.Run` inside the loop becomes `CAPTURE(tt.name);`, and a standalone `t.Run` becomes `SUBCASE("name")`.
- Never use a structured binding inside `CAPTURE`, `INFO` or a lambda: they capture by reference, which clang rejects for structured bindings in C++17 (g++ accepts it). Copy it to a named local first, or unpack with `std::tie`.
- Expected errors: `CHECK_THROWS_WITH_AS(p.ParseProgram(), "line 3: ...", ParseError);` checks the whole message, not a substring. To check position fields, catch `const ParseError& e`. If part of the message comes from the standard library, catch the exception and check the fixed prefix with `stringsIndex(err, "...") == 0`.
- doctest's macros are the only macros used in the codebase.

## poryscript-pls

The language server lives in its own repo, with this one as a submodule at `poryscript/`. Everything above applies there too, with these differences.

- Its Go files are spread over packages, so a C++ file is named `<package>_<file>`: `parse/token.go` becomes `src/parse_token.h`/`.cpp`, `lsp/structures.go` becomes `src/lsp_structures.h`, and `parse/token_test.go` becomes `tests/parse_token_test.cpp`. A file named after its package keeps one name: `config/config.go` becomes `src/config.h`, and `server/server.go` becomes `src/server.h`. `main.go` is still `src/main.cpp`.
- C++ files sit directly in `src/` and `tests/`, never in subdirectories, and none except `main.cpp` has the name of a file in poryscript's `src/` or `vendor/`. An `#include "token.h"` searches the including file's own directory first, so a second `token.h`, or a `src/parse/token.h`, could be picked up in place of poryscript's. The Makefile stops with an error if a file directly in `src/` or `tests/` has such a name, ignoring case. It doesn't look in subdirectories, and a `.cpp` there isn't built.
- `lsp/lspext/` is its own Go package, so the same rule makes `lsp/lspext/partial.go` `src/lspext_partial.h`, in `poryscript::lspext`. It is the only file of that package to port: `lsp/service.go` uses its `PartialResultParams`, in `DefinitionParams`, and nothing uses the rest.
- Each Go package gets its own namespace inside `poryscript`, because the packages reuse names (`lsp.Command` and `parse.Command`): `namespace poryscript::parse {` ... `}  // namespace poryscript::parse`. Go's `lsp.Position` is then `lsp::Position`, and poryscript's own names (`Token`, `Lexer`) need no prefix. `main.cpp` uses plain `namespace poryscript`. A test is in the namespace of the Go package it tests: `tests/parse_token_test.cpp` in `poryscript::parse`.
- In `lsp`, port a type, constant or function only if `server/`, `parse/`, `config/` or `main.go` uses it, or something ported needs it. A later unit that needs another one adds it, in Go's order. A type brings its whole constant block.
- A method that Go defines in another file than its type (most of `poryscriptServer`'s) is declared in the type's header, below the type's own methods and under `// Defined in server_cache.cpp.`, and defined in the `.cpp` named after its Go file. So `server/cache.go` has no header, and `server_diagnostics.h` and `server_codeaction.h` only hold what a test calls.
- `DocumentURI` is in `lsp_structures.h`, not `lsp_service.h`, because `lsp_structures.h` can't include the latter.
- Every pointer field in `lsp` is a `std::optional<T>`. An unnamed struct type stays unnamed (`struct { ... } WorkspaceEdit;`), but `std::optional` needs a name, which is the field's plus `Struct`: `std::optional<HoverStruct> Hover;`. Set one with `x.Hover = TextDocumentClientCapabilities::HoverStruct();`; clang++ rejects `emplace()` for a struct nested in another.
- A Go `/** */` comment that contains `/*` is written with `//`, because `-Wcomment` is an error under `STRICT=1`.
- Poryscript headers are included by their plain name (`"lexer.h"`), in the same group as pls's own.
- `tests/poryscript_test.cpp` has no Go counterpart, and is in `namespace poryscript`. It checks that the submodule is built and linked correctly. Poryscript's own tests are not run in pls, except `fmtsprintf_test.cpp`, which pls's Makefile adds to check the calls in pls's `src/`.
- `tests/session/` is the one subdirectory of `tests/`. It has no C++: scripts of client messages, and transcripts recorded from the Go server, never edited by hand. `.gitattributes` gives them LF line endings in every checkout. How to run and record them is in "Message loop (unit 5.4)" in REWRITE.md.

- `github.com/sourcegraph/jsonrpc2` is a library, not a file of pls. The part the server uses is `src/jsonrpc2.h`/`.cpp`, in `poryscript::jsonrpc2`, whichever Go file it comes from. Types, methods and log texts keep the library's names, and comments are carried over. Interfaces with one implementation, options and unused functions are left out, and so is `Close`, in `StdioRWC` too, because the server never calls it. Because this file replaces a library instead of porting a file, it also has comments of its own: a doc comment on whatever the library doesn't have or does differently, saying what and why. `lsp/jsonrpc2.go` is a different file: `src/lsp_jsonrpc2.h`.

### Calling the client in pls

`Conn::Call` and `Notify` drop Go's `ctx context.Context`, and so does every function in pls that takes one: leave out the parameter and the argument. `Call` has an overload for each type of `result`: `std::string`, `std::vector<std::string>` and, for everything else, `json11::Json`.

```go
var content string
if err := s.connection.Call(ctx, "poryscript/readfs", uri, &content); err != nil {
	return "", err
}
```
```cpp
std::string content;
if (jsonrpc2::error err = connection->Call("poryscript/readfs", uri, content)) {
    return {"", err};
}
```

- Such an `error` is a `jsonrpc2::error`, not a `std::string`, in every function it is passed through, up to `handle`, because the client gets its own error code back. A `std::string` error converts to one, and so does a literal: `return {nullptr, "..."};`. `err.text` is Go's `err.Error()`.
- `Call` can take long, but no other handler runs meanwhile. Leave out Go's mutexes: the fields, and every `Lock()` with its `Unlock()`.
- `Conn::handleRequests` does run other handlers, inside the current one. Its only permitted uses are in `onInitialized`: once before the `poryscript/getPoryscriptFiles` request, and in the loop over the files, before each file. The caller must hold no reference, pointer or iterator into the server's caches or settings across it, because those handlers change them.
- The server's `handle` catches `const std::exception&` around all of its handlers, and returns `e.what()` as the error. `Conn` catches nothing. Two functions catch more closely: `validatePoryscriptFile`, which publishes the parser's error as a diagnostic, and `getAndCacheMiscTokensInFile`, so that one bad `symbolIncludes` expression doesn't disable completion.
- Go's `nil` for `params` is `nullptr`.

### Calling poryscript in pls

poryscript's functions throw, and pls's return their error. `getAutovarCommands` turns the exception of `CommandConfigFromJson` into its `jsonrpc2::error`, because its caller ignores it, and `resolveConvertAll` skips a string that `ConvertString` can't convert. `resolveConvertSingle` catches nothing: `handle` sends the text of any exception to the client.

### The server in pls

- `server.New()` is the constructor of `poryscriptServer`, which `main` declares as a local. The object must not move, because its connection's handler keeps a pointer to it.
- `handle` decodes `params` with the type's `FromJson`, and returns the error if there is one. A handler takes the params as a `const T&` and returns `std::tuple<T, jsonrpc2::error>`, which `handle` returns as it is, because the result converts to JSON. For a notification it returns only the `jsonrpc2::error`, and `handle` returns `{nullptr, onTextDocumentDidOpen(params)}`. Where Go can return a nil slice, `T` is a `std::optional`, and `handle` passes it through `jsonNullable`.
- An empty first element needs its type, `return {std::map<std::string, parse::Symbol>(), err};`, because `{{}, err}` is ambiguous.
- Go loops over maps in a random order, and C++ in the order of the keys. Where several entries have the same name, so that the order decides which one the user gets, a comment says which one C++ takes.
- `getCommandsInFile` returns a pointer to the map in `cachedCommands`, where `nullptr` is Go's nil map, and the map from `getCommands` holds pointers to the commands in it. `getScriptWarnings` calls `getCommands` once for each command in a script, and a copy made it 2.5 times slower than Go. The pointers are valid until the caches are cleared or a file's commands are loaded again, so never hold them across another `getCommands`, or, like every reference into the caches, across `Conn::handleRequests`. `getCommands` itself loads all of the files before it takes any pointer. The other `get...InFile` functions return copies.

### Helpers in pls

`src/plsutil.h`/`.cpp` hold the Go standard-library helpers that only pls uses, and `tests/plsutil_test.cpp` tests them. The rules of "Go standard library" apply. Like goutil, they are in plain `namespace poryscript`, so every package calls them without a prefix. A helper that poryscript itself uses stays in goutil, and pls takes it from there. A file includes the header of each that it uses.

| Go | C++ |
|---|---|
| `strings.TrimSpace` | `stringsTrimSpace`. It only trims ASCII whitespace, unlike Go. |
| `uri, _ = url.QueryUnescape(uri)` | `uri = urlQueryUnescape(uri);`. It returns only the string, which is empty if there is an error, because pls always ignores the error. |
| `scanner := bufio.NewScanner(strings.NewReader(content))`, then `for scanner.Scan() {` with `scanner.Text()` | `for (const std::string& text : bufioScanLines(content)) {`, with `text`. It keeps Go's limit of 65,535 bytes for a line, after which Go stops reading. |

The regex and JSON helpers are described below.

### Regexes in pls

- A regex written in the Go code is ported as a hand-written scan, never as a `std::regex`. All of them can match text of any length from the user's project, which overflows the stack in libstdc++, and a crash takes the whole server down. The scans are short because none needs backtracking, apart from one fallback in `findMovementActions`, which tries the pattern again without its optional group.
- A scan is its own function, just above its first user, named `find<What>`. It returns what Go's `FindAllStringSubmatch` or `FindAllStringSubmatchIndex` does, up to the last group its caller uses (`findLabels` leaves out the scope), so the Go loop over the matches is ported unchanged. Its only comment is `// Go matches <pattern> here`, with the reason in the first one, and `See <that function>.` in the others that can refer to it. It goes where a doc comment would: in the header for `findDefinitions`, which two files use.
- `\w*` and `\s*` are plsutil's `regexpSkipWord` and `regexpSkipSpace`, and `\w` alone is `regexpIsWord`. They match ASCII only, as Go's do. `\b` before a word is a check that the character before it is not `regexpIsWord`.
- The one regex that comes from the user's settings, in `ParseMiscTokens`, is a `std::regex`, and lines over 1,000 bytes are skipped. That makes a stack overflow unlikely, not impossible; see "Parsing (unit 5.3)" in REWRITE.md. It loops over `std::sregex_iterator` and skips empty matches inside a character, as `textReplacements` does. Go panics if a group it needs is not part of a match, so `ParseMiscTokens` throws a `std::out_of_range` there.

### JSON in pls

Go's struct tags become two functions, each written only if the server or a ported Go test uses that direction: a member `json11::Json to_json() const`, the name that makes json11 convert the struct, and vectors and maps of it, by itself; and the free function `std::tuple<T, std::string> <Type>FromJson(const json11::Json& json)`. `FromJson` is declared in the header, just below the struct, only if another file or a test calls it, as a request handler does; otherwise it is `static` in the `.cpp`. They need no doc line. A type's `MarshalJSON` and `UnmarshalJSON` are ported as these two functions and keep their comments. A string type with a `MarshalJSON` has a `<Type>ToJson(v)` instead.

```go
type CompletionOptions struct {
	ResolveProvider   bool     `json:"resolveProvider,omitempty"`
	TriggerCharacters []string `json:"triggerCharacters,omitempty"`
}
```
```cpp
jsonSetOmitEmpty(object, "resolveProvider", ResolveProvider);
jsonSetOmitEmpty(object, "triggerCharacters", TriggerCharacters);
```

- Text becomes JSON through plsutil's `jsonParse` and `jsonMarshal`, never `json11::Json::parse` and `dump()`, which treat invalid UTF-8 and lone surrogates differently from Go.
- `FromJson` declares `std::string err;` and a `jsonStructDecoder d(json, "lsp.Range", err);`, then has one line for each field, in Go's order. Give the field's Go type where the C++ type doesn't show it: `d.String("uri", "lsp.DocumentURI")`. The editor sees the error text, so it is Go's.

| Go field | C++ field | Decode | Encode |
|---|---|---|---|
| `string`, `bool`, `int`, `uint`, or a type based on one | the same, `= 0` or `= false` | `d.String`, `d.Bool`, `d.Int`, `d.Uint`. `d.Uint` assumes Go's `uint`; for a `uint64` give the type: `d.Uint("count", "uint64")`. | `object["line"] = Line;`. A `uint64_t` has to be converted to a `double`. |
| the same, `omitempty` | the same | the same | `jsonSetOmitEmpty(object, "code", Code);` |
| `string`, `omitempty`, that the LSP specification declares as `integer \| string` (a fix, see REWRITE.md) | `json11::Json Code = "";` | `d.Struct("code", IntegerOrStringFromJson)` | `if (Code != "") { object["code"] = Code; }`. Not `jsonSetOmitEmpty`, which would drop a 0. |
| named struct; `omitempty` has no effect | `T` | `d.Struct("range", RangeFromJson)` | `object["range"] = Range;` |
| unnamed struct | see above | `jsonStructDecoder symbol = d.Anonymous("symbol");`, then `symbol.Bool(...)`. For a pointer, only if `!symbol.json.is_null()`. | not needed so far |
| embedded struct | a field named after the type | its fields are read from the outer `d`, straight into it | not needed so far |
| `*T`, `omitempty` | `std::optional<T>`; missing and `null` are both `nullopt` | `d.Pointer("edit", WorkspaceEditFromJson)` | `if (Edit.has_value()) { object["edit"] = *Edit; }`. Not `jsonSetOmitEmpty`, which would drop a pointer to an empty struct. |
| `interface{}` | `json11::Json`; nil is null | `d.Interface("data")` | `object["x"] = X;`. With `omitempty`, inside `if (!Data.is_null())`. |
| `json.RawMessage`, `omitempty` | `std::optional<json11::Json>`; a `null` is kept, only a missing key is `nullopt` | `d.RawMessage("data")` | as for `*T` |
| slice or map, `omitempty` | `std::vector<T>` or `std::map<K, V>`: nil and empty are both left out | `d.Slice("diagnostics", "[]lsp.Diagnostic", DiagnosticFromJson)`, `d.StringSlice`, `d.IntSlice` | `jsonSetOmitEmpty` |
| slice or map without `omitempty`, or inside another one, in a struct that the server encodes | `std::optional<std::vector<T>>`: `nullopt` is nil and written as `null`, an empty one as `[]` | assign it only if `!d.Interface("arguments").is_null()` | `object["signatures"] = jsonNullable(Signatures);` |
| the same, in a struct that the server only decodes | `std::vector<T>` | `d.Slice` | |

- A value that is not a struct is decoded with plsutil's `jsonUnmarshal` functions, which give Go's error texts. `Conn::Call` does it for strings and slices of strings. The reply to `workspace/configuration` (Go's `result := &[]PoryscriptSettings{}`) is a `json11::Json`, followed by `auto [settings, err] = jsonUnmarshalSlice(result, "[]config.PoryscriptSettings", PoryscriptSettingsFromJson);`.

  Go decodes the rest of a slice after an element with an error, and the caller's variable keeps all of it. `onInitialized` relies on that: it logs the error and still loops over the file names, with `""` for the bad one. So these functions, and `Call`, give the values along with the error, and a function that passes them on must not return an empty slice in their place. A caller that returns on an error in Go (`fetchFileSettings`) does so in C++ too.
- So where Go writes `Diagnostics: []lsp.Diagnostic{}`, C++ has to set the field too (`Diagnostics.emplace();`), and where Go leaves the field out, so does C++. A handler that returns a nil slice in Go has to return `null`.
- json11 sorts keys, puts a space after `:` and `,`, and doesn't escape `<`, `>` and `&`. A test therefore compares `json11::Json` values, or the text of `jsonMarshal` with the keys sorted.
