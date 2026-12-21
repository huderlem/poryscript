package emitter

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"github.com/huderlem/poryscript/lexer"
	"github.com/huderlem/poryscript/parser"
)

// The emitter test cases live in tests/fixtures/emitter, one directory per
// case, so that the Go and C++ implementations are checked against the same
// files. See tests/fixtures/README.md for the layout.
const fixturesDir = "../tests/fixtures/emitter"

// Font config paths in options.txt are relative to the repository root.
const repoRoot = ".."

func TestEmitFixtures(t *testing.T) {
	entries, err := os.ReadDir(fixturesDir)
	if err != nil {
		t.Fatal(err)
	}
	if len(entries) == 0 {
		t.Fatalf("no test cases found in %s", fixturesDir)
	}
	for _, entry := range entries {
		if !entry.IsDir() {
			t.Errorf("unexpected file %s in %s; every case must be a directory", entry.Name(), fixturesDir)
			continue
		}
		t.Run(entry.Name(), func(t *testing.T) {
			runEmitFixture(t, filepath.Join(fixturesDir, entry.Name()))
		})
	}
}

// fixtureFiles are the only files a case directory may contain.
var fixtureFiles = map[string]bool{
	"input.pory":             true,
	"expected.inc":           true,
	"expected_optimized.inc": true,
	"options.txt":            true,
	"command_config.json":    true,
}

// runEmitFixture compiles a case's input.pory and compares the result with
// expected.inc (unoptimized) and expected_optimized.inc (optimized).
func runEmitFixture(t *testing.T, dir string) {
	entries, err := os.ReadDir(dir)
	if err != nil {
		t.Fatal(err)
	}
	files := map[string]bool{}
	for _, entry := range entries {
		if !fixtureFiles[entry.Name()] {
			t.Fatalf("unexpected file %s in case directory", entry.Name())
		}
		files[entry.Name()] = true
	}
	if !files["input.pory"] {
		t.Fatal("case has no input.pory")
	}
	if !files["expected.inc"] && !files["expected_optimized.inc"] {
		t.Fatal("case has neither expected.inc nor expected_optimized.inc")
	}

	commandConfig := parser.CommandConfig{}
	if files["command_config.json"] {
		if err := json.Unmarshal([]byte(readFixture(t, dir, "command_config.json")), &commandConfig); err != nil {
			t.Fatalf("command_config.json: %s", err)
		}
	}
	var opts fixtureOptions
	if files["options.txt"] {
		opts = parseFixtureOptions(t, readFixture(t, dir, "options.txt"))
	}

	l := lexer.New(readFixture(t, dir, "input.pory"))
	p := parser.New(l, commandConfig, opts.fontConfigFilepath, "", 0, opts.switches)
	program, err := p.ParseProgram()
	if err != nil {
		t.Fatal(err)
	}
	if files["expected.inc"] {
		result, err := New(program, false, opts.enableLineMarkers, opts.inputFilepath).Emit()
		if err != nil {
			t.Fatal(err)
		}
		compareOutput(t, "expected.inc", readFixture(t, dir, "expected.inc"), result)
	}
	if files["expected_optimized.inc"] {
		result, err := New(program, true, opts.enableLineMarkers, opts.inputFilepath).Emit()
		if err != nil {
			t.Fatal(err)
		}
		compareOutput(t, "expected_optimized.inc", readFixture(t, dir, "expected_optimized.inc"), result)
	}
}

// fixtureOptions holds the compiler options set by a case's options.txt.
type fixtureOptions struct {
	fontConfigFilepath string
	enableLineMarkers  bool
	inputFilepath      string
	switches           map[string]string
}

// parseFixtureOptions reads options.txt, which has one key=value per line.
// It is strict, so that a typo fails the case instead of being ignored.
func parseFixtureOptions(t *testing.T, text string) fixtureOptions {
	if strings.Contains(text, "\r") {
		t.Fatal("options.txt contains a carriage return; use LF line endings")
	}
	var opts fixtureOptions
	seen := map[string]bool{}
	for _, line := range strings.Split(text, "\n") {
		if line == "" {
			continue
		}
		key, value, found := strings.Cut(line, "=")
		if !found || value == "" {
			t.Fatalf("options.txt: expected key=value, got '%s'", line)
		}
		if key != "switch" {
			if seen[key] {
				t.Fatalf("options.txt: repeated option '%s'", line)
			}
			seen[key] = true
		}
		switch key {
		case "font_config":
			opts.fontConfigFilepath = filepath.Join(repoRoot, value)
		case "line_markers":
			if value != "on" {
				t.Fatalf("options.txt: line_markers must be 'on', got '%s'", line)
			}
			opts.enableLineMarkers = true
		case "input_file":
			opts.inputFilepath = value
		case "switch":
			name, switchValue, found := strings.Cut(value, "=")
			if !found || name == "" {
				t.Fatalf("options.txt: expected switch=NAME=VALUE, got '%s'", line)
			}
			if opts.switches == nil {
				opts.switches = map[string]string{}
			}
			if _, ok := opts.switches[name]; ok {
				t.Fatalf("options.txt: repeated switch '%s'", line)
			}
			opts.switches[name] = switchValue
		default:
			t.Fatalf("options.txt: unknown option '%s'", line)
		}
	}
	return opts
}

// readFixture returns the exact bytes of a fixture file.
func readFixture(t *testing.T, dir, name string) string {
	bytes, err := os.ReadFile(filepath.Join(dir, name))
	if err != nil {
		t.Fatal(err)
	}
	return string(bytes)
}

// compareOutput reports the first line where the emitted output differs from
// the expected file. The comparison is byte-for-byte.
func compareOutput(t *testing.T, name, expected, result string) {
	if result == expected {
		return
	}
	expectedLines := strings.Split(expected, "\n")
	resultLines := strings.Split(result, "\n")
	for i := 0; i < len(expectedLines) && i < len(resultLines); i++ {
		if expectedLines[i] != resultLines[i] {
			t.Errorf("%s differs at line %d\nexpected: %q\n     got: %q", name, i+1, expectedLines[i], resultLines[i])
			return
		}
	}
	// One is a prefix of the other, so only the line count differs.
	t.Errorf("%s differs in length: expected %d lines, got %d", name, len(expectedLines), len(resultLines))
}

// Helper benchmark var to prevent compiler/runtime optimizations.
// https://dave.cheney.net/2013/06/30/how-to-write-benchmarks-in-go
var benchResult string

func BenchmarkEmit1(b *testing.B) {
	input := `
script Route29_EventScript_WaitingMan {
	lock
	faceplayer
	# Display message based on time of day.
	gettime
	if (var(VAR_0x8002) == TIME_NIGHT) {
		msgbox("I'm waiting for POKéMON that appear\n"
				"only in the morning.")
	} else {
		msgbox("I'm waiting for POKéMON that appear\n"
				"only at night.")
	}
	# Wait for morning.
	while (var(VAR_0x8002) == TIME_NIGHT) {
		advancetime(5)
		gettime
	}
	release
}

script Route29_EventScript_Dude {
	lock
	faceplayer
	if (flag(FLAG_LEARNED_TO_CATCH_POKEMON) == true) {
		msgbox(Route29_Text_PokemonInTheGrass)
	} elif (flag(FLAG_GAVE_MYSTERY_EGG_TO_ELM) == false) {
		msgbox(Route29_Text_PokemonInTheGrass)
	} else {
		msgbox("Huh? You want me to show you how\nto catch POKéMON?$", MSGBOX_YESNO)
		if (var(VAR_RESULT) == 0) {
			msgbox(Route29_Text_Dude_CatchingTutRejected)
		} else {
			# Teach the player how to catch.
			closemessage
			special(StartDudeTutorialBattle)
			waitstate
			lock
			msgbox("That's how you do it.\p"
					"If you weaken them first, POKéMON\n"
					"are easier to catch.$")
			setflag(FLAG_LEARNED_TO_CATCH_POKEMON)
		}
	}
	release
}

raw ` + "`" + `
Route29_Text_PokemonInTheGrass:
	.string "POKéMON hide in the grass.\n"
	.string "Who knows when they'll pop out…$"
` + "`" + `

raw ` + "`" + `
Route29_Text_Dude_CatchingTutRejected:
	.string "Oh.\n"
	.string "Fine, then.\p"
	.string "Anyway, if you want to catch\n"
	.string "POKéMON, you have to walk a lot.$"
` + "`"

	// According to my benchmarks, Unoptimized and Optimized have seemingly-identical performance.
	// I would expect Optimized to be consistently a little bit slower,
	// but I guess the optimizations in the emitter are so computationally light, that they
	// doesn't incur a performance hit.
	var result string
	b.Run("unoptimized", func(b *testing.B) {
		for i := 0; i < b.N; i++ {
			l := lexer.New(input)
			p := parser.New(l, parser.CommandConfig{}, "", "", 0, nil)
			program, _ := p.ParseProgram()
			e := New(program, false, false, "")
			result, _ = e.Emit()
		}
	})
	benchResult = result

	b.Run("optimized", func(b *testing.B) {
		for i := 0; i < b.N; i++ {
			l := lexer.New(input)
			p := parser.New(l, parser.CommandConfig{}, "", "", 0, nil)
			program, _ := p.ParseProgram()
			e := New(program, true, false, "")
			result, _ = e.Emit()
		}
	})
	benchResult = result
}
