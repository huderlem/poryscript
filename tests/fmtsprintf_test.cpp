#include <filesystem>
#include <string>

#include "doctest.h"

#include "goutil.h"

namespace poryscript {

// The compiler can't check the arguments of fmtSprintf, and most calls are only
// reached by an error, so this counts the arguments of every call in src/. pls builds
// this file too, and its tests then check pls's own src/.
TEST_CASE("fmtSprintf calls")
{
    int calls = 0;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator("src")) {
        if (entry.path().extension() != ".cpp") {
            continue;
        }
        CAPTURE(entry.path().string());
        std::string source = ioutilReadFile(entry.path().string());
        const std::string name = "fmtSprintf(";
        for (size_t start = source.find(name); start != std::string::npos; start = source.find(name, start + 1)) {
            CAPTURE(source.substr(start, source.find('\n', start) - start));
            size_t i = start + name.size();
            // The format must be a literal on the same line, or it can't be checked.
            REQUIRE(source.at(i) == '"');
            int verbs = 0;
            int commas = 0;
            int depth = 1;
            char quote = 0;
            while (depth > 0) {
                char ch = source.at(i);
                if (ch == '\\') {
                    i++;
                } else if (quote != 0 && ch == '%' && commas == 0) {
                    i++;
                    verbs += source.at(i) != '%';
                } else if (quote != 0) {
                    quote = ch == quote ? 0 : quote;
                } else if (ch == '"' || ch == '\'') {
                    quote = ch;
                } else if (ch == '(' || ch == '{') {
                    depth++;
                } else if (ch == ')' || ch == '}') {
                    depth--;
                } else if (ch == ',' && depth == 1) {
                    commas++;
                }
                i++;
            }
            CHECK(commas == verbs);
            calls++;
        }
    }
    CHECK(calls > 0);
}

}  // namespace poryscript
