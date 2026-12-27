#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "json11.hpp"

#include "ast.h"
#include "emitter.h"
#include "goutil.h"
#include "lexer.h"
#include "parser.h"

namespace poryscript {

static const std::string version = "4.0.0";

struct mapOption {
    std::map<std::string, std::string> opt;

    std::string Set(const std::string& value);
};

struct options {
    std::string inputFilepath;
    std::string outputFilepath;
    std::string commandConfigFilepath;
    std::string fontConfigFilepath;
    std::string defaultFontID;
    int maxLineLength = 0;
    bool optimize = false;
    bool enableLineMarkers = false;
    std::map<std::string, std::string> compileSwitches;
};

static options parseOptions(const std::vector<std::string>& args);
static std::string getInput(const std::string& filepath);
static void writeOutput(const std::string& output, const std::string& filepath);
static CommandConfig readCommandConfig(const std::string& filepath);

std::string mapOption::Set(const std::string& value)
{
    std::vector<std::string> result = stringsSplitN(value, "=", 2);
    if (result.size() != 2) {
        return fmtSprintf("expected key-value option to be separated by '=', but got '%s' instead", value.c_str());
    }
    opt[result[0]] = result[1];
    return "";
}

static options parseOptions(const std::vector<std::string>& args)
{
    flagFlagSet flag(args.at(0));
    std::shared_ptr<bool> helpPtr = flag.Bool("h", false, "show poryscript help information");
    std::shared_ptr<bool> versionPtr = flag.Bool("v", false, "show version of poryscript");
    std::shared_ptr<std::string> inputPtr = flag.String("i", "", "input poryscript file (leave empty to read from standard input)");
    std::shared_ptr<std::string> outputPtr = flag.String("o", "", "output script file (leave empty to write to standard output)");
    std::shared_ptr<std::string> commandConfigPtr = flag.String("cc", "command_config.json", "command config JSON file");
    std::shared_ptr<std::string> fontsPtr = flag.String("fc", "font_config.json", "font config JSON file");
    std::shared_ptr<std::string> fontIDPtr = flag.String("f", "", "set default font id (leave empty to use default defined in font config file)");
    std::shared_ptr<int> lengthPtr = flag.Int("l", 0, "set default line length in pixels for formatted text (uses font config file for default)");
    std::shared_ptr<bool> optimizePtr = flag.Bool("optimize", true, "optimize compiled script size (To disable, use '-optimize=false')");
    std::shared_ptr<bool> enableLineMarkersPtr = flag.Bool("lm", true, "include line markers in output (enables more helpful error messages when compiling the ROM). (To disable, use '-lm=false')");
    mapOption compileSwitches;
    flag.Func("s", "set a compile-time switch. Multiple -s options can be set. Example: -s VERSION=RUBY -s LANGUAGE=GERMAN", [&](const std::string& value) { return compileSwitches.Set(value); });
    std::string err = flag.Parse(std::vector<std::string>(args.begin() + 1, args.end()));
    if (err == flagErrHelp) {
        std::cerr << flag.Usage();
        std::exit(0);
    }
    if (!err.empty()) {
        std::cerr << err << "\n" << flag.Usage();
        std::exit(2);
    }

    if (*helpPtr) {
        std::cerr << flag.Usage();
        std::exit(0);
    }

    if (*versionPtr) {
        std::cout << version << "\n";
        std::exit(0);
    }

    options newOptions;
    newOptions.inputFilepath = *inputPtr;
    newOptions.outputFilepath = *outputPtr;
    newOptions.commandConfigFilepath = *commandConfigPtr;
    newOptions.fontConfigFilepath = *fontsPtr;
    newOptions.defaultFontID = *fontIDPtr;
    newOptions.maxLineLength = *lengthPtr;
    newOptions.optimize = *optimizePtr;
    newOptions.enableLineMarkers = *enableLineMarkersPtr;
    newOptions.compileSwitches = compileSwitches.opt;
    return newOptions;
}

static std::string getInput(const std::string& filepath)
{
    std::string bytes;
    std::string err;
    if (filepath.empty()) {
        std::tie(bytes, err) = ioutilReadAll(stdin, "/dev/stdin");
    } else {
        std::tie(bytes, err) = ioutilReadFile(filepath);
    }
    if (!err.empty()) {
        throw std::runtime_error(err);
    }

    return bytes;
}

static void writeOutput(const std::string& output, const std::string& filepath)
{
    if (filepath.empty()) {
        std::cout << output;
    } else {
        std::FILE* f = std::fopen(filepath.c_str(), "w+b");
        if (f == nullptr) {
            throw std::runtime_error(osPathError("open", filepath));
        }

        if (std::fwrite(output.data(), 1, output.size(), f) != output.size() || std::fflush(f) != 0) {
            throw std::runtime_error(osPathError("write", filepath));
        }
        std::fclose(f);
    }
}

static CommandConfig readCommandConfig(const std::string& filepath)
{
    CommandConfig config;
    if (filepath.empty()) {
        return config;
    }
    auto [bytes, err] = ioutilReadFile(filepath);
    if (!err.empty()) {
        throw std::runtime_error(fmtSprintf("Failed to read command config file: %s", err.c_str()));
    }

    json11::Json json = json11::Json::parse(bytes, err);
    if (err.empty()) {
        std::tie(config, err) = CommandConfigFromJson(json);
    }
    if (!err.empty()) {
        throw std::runtime_error(fmtSprintf("Failed to load command config file: %s", err.c_str()));
    }

    return config;
}

}  // namespace poryscript

int main(int argc, char* argv[])
{
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
#endif
    try {
        poryscript::options opts = poryscript::parseOptions(std::vector<std::string>(argv, argv + argc));
        std::string input = poryscript::getInput(opts.inputFilepath);

        poryscript::CommandConfig commandConfig = poryscript::readCommandConfig(opts.commandConfigFilepath);
        poryscript::Parser parser(poryscript::Lexer(input), commandConfig, opts.fontConfigFilepath, opts.defaultFontID, opts.maxLineLength, opts.compileSwitches);
        std::unique_ptr<poryscript::Program> program = parser.ParseProgram();

        poryscript::Emitter emitter(program.get(), opts.optimize, opts.enableLineMarkers, opts.inputFilepath);
        std::string result = emitter.Emit();
        poryscript::writeOutput(result, opts.outputFilepath);
    } catch (const std::exception& e) {
        std::cerr << poryscript::fmtSprintf("PORYSCRIPT ERROR: %s\n", e.what());
        return 1;
    }
    return 0;
}
