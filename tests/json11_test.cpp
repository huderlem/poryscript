// These tests record the json11 behavior that the port relies on, noting where
// Go's encoding/json differs.

#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

namespace poryscript {

static json11::Json parseJson(const std::string& input);
static json11::Json parseJsonFile(const std::string& filepath);

static json11::Json parseJson(const std::string& input)
{
    std::string err;
    json11::Json json = json11::Json::parse(input, err);
    REQUIRE(err == "");
    return json;
}

static json11::Json parseJsonFile(const std::string& filepath)
{
    CAPTURE(filepath);
    std::ifstream file(filepath, std::ios::binary);
    REQUIRE(file.is_open());
    return parseJson(std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()));
}

TEST_CASE("TestJson11CommandConfigFile")
{
    json11::Json config = parseJsonFile("command_config.json");
    REQUIRE(config["autovar_commands"].is_object());
    REQUIRE(!config["autovar_commands"].object_items().empty());
    for (const std::pair<const std::string, json11::Json>& command : config["autovar_commands"].object_items()) {
        CAPTURE(command.first);
        CHECK(command.second.is_object());
    }
}

TEST_CASE("TestJson11FontConfigFile")
{
    json11::Json config = parseJsonFile("font_config.json");
    CHECK(config["defaultFontId"].is_string());
    CHECK(config["textReplacements"].is_array());
    REQUIRE(config["fonts"].is_object());
    REQUIRE(!config["fonts"].object_items().empty());
    for (const std::pair<const std::string, json11::Json>& font : config["fonts"].object_items()) {
        CAPTURE(font.first);
        CHECK(font.second["widths"].is_object());
    }
}

TEST_CASE("TestJson11Values")
{
    json11::Json json = parseJson(R"PORY({
        "number": 208,
        "bool": true,
        "nested": {"É": 6, " ": 3},
        "list": [{"pattern": "\\\\h(\\d+)"}, {"pattern": "\u00e9"}]
    })PORY");
    CHECK(json["number"].int_value() == 208);
    CHECK(json["bool"].bool_value());
    CHECK(json["nested"]["É"].int_value() == 6);
    CHECK(json["nested"][" "].int_value() == 3);
    REQUIRE(json["list"].array_items().size() == 2);
    CHECK(json["list"][0]["pattern"].string_value() == R"(\\h(\d+))");
    CHECK(json["list"][1]["pattern"].string_value() == "é");
}

// Go returns an error for each of these when the field is an int.
TEST_CASE("TestJson11IntValue")
{
    json11::Json json = parseJson(R"({"fraction": 2.9, "negative": -2.9, "string": "5", "bool": true})");
    CHECK(json["fraction"].int_value() == 2);
    CHECK(json["fraction"].number_value() == 2.9);
    CHECK(json["negative"].int_value() == -2);
    CHECK(json["string"].int_value() == 0);
    CHECK(json["string"].is_string());
    CHECK(json["bool"].int_value() == 0);
}

// Go returns an error for these too, but json11 can't tell them from integers.
TEST_CASE("TestJson11WholeNumbers")
{
    json11::Json json = parseJson(R"({"decimal": 1.0, "exponent": 1e2})");
    CHECK(json["decimal"].int_value() == 1);
    CHECK(json["decimal"] == json11::Json(1));
    CHECK(json["exponent"].int_value() == 100);
    CHECK(json["exponent"] == json11::Json(100));
}

// Calling int_value() on a number that doesn't fit in an int is undefined
// behavior, so the range of number_value() has to be checked first.
TEST_CASE("TestJson11LargeNumber")
{
    json11::Json json = parseJson(R"({"large": 3000000000})");
    CHECK(json["large"].number_value() == 3000000000.0);
}

TEST_CASE("TestJson11MissingKey")
{
    json11::Json json = parseJson(R"({"present": 1, "null": null})");
    CHECK(json["missing"].is_null());
    CHECK(json["missing"].int_value() == 0);
    CHECK(json["missing"].string_value() == "");
    CHECK(json["missing"]["nested"].is_null());
    CHECK(json["present"]["nested"].is_null());
    // Only object_items() can tell a missing key from an explicit null.
    CHECK(json["null"].is_null());
    CHECK(json.object_items().count("null") == 1);
    CHECK(json.object_items().count("missing") == 0);
}

TEST_CASE("TestJson11DuplicateKey")
{
    json11::Json json = parseJson(R"({"a": {"x": 1}, "a": {"y": 2}})");
    CHECK(json["a"]["x"].is_null());
    CHECK(json["a"]["y"].int_value() == 2);
}

// Go matches struct field names case-insensitively.
TEST_CASE("TestJson11KeysAreCaseSensitive")
{
    json11::Json json = parseJson(R"({"numLines": 2})");
    CHECK(json["numLines"].int_value() == 2);
    CHECK(json["numlines"].is_null());
}

TEST_CASE("TestJson11KeyOrder")
{
    json11::Json json = parseJson(R"({"b": 1, "é": 2, "a": 3, "B": 4, "10": 5, "9": 6})");
    std::string keys;
    for (const auto& [key, value] : json.object_items()) {
        keys += key + " ";
    }
    CHECK(keys == "10 9 B a b é ");
}

TEST_CASE("TestJson11Errors")
{
    struct errorTest {
        std::string input;
        std::string expectedError;
    };
    std::vector<errorTest> tests = {
        {"", "unexpected end of input"},
        {R"({"a": 1)", "unexpected end of input"},
        {R"({"a": 1,})", "expected '\"' in object, got '}' (125)"},
        {R"({"a" 1})", "expected ':' in object, got '1' (49)"},
        {R"({"a": 1 "b": 2})", "expected ',' in object, got '\"' (34)"},
        {R"({"a": tru})", "parse error: expected true, got tru}"},
        {R"({"a": 01})", "leading 0s not permitted in numbers"},
        {R"({} x)", "unexpected trailing 'x' (120)"},
    };
    for (const errorTest& tt : tests) {
        CAPTURE(tt.input);
        std::string err;
        json11::Json json = json11::Json::parse(tt.input, err);
        CHECK(err == tt.expectedError);
        CHECK(json.is_null());
    }
}

}  // namespace poryscript
