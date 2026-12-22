#pragma once

#include <cstdint>

namespace poryscript {

// Holds every Stride-th code point from Lo to Hi inclusive, like Go's
// unicode.Range32.
struct unicodeRange {
    uint32_t Lo = 0;
    uint32_t Hi = 0;
    uint32_t Stride = 0;
};

// Go's unicode.Letter, unicode.Digit and unicode.White_Space tables, sorted by
// code point.
extern const unicodeRange unicodeLetter[];
extern const int unicodeLetterLen;
extern const unicodeRange unicodeDigit[];
extern const int unicodeDigitLen;
extern const unicodeRange unicodeWhiteSpace[];
extern const int unicodeWhiteSpaceLen;

}  // namespace poryscript
