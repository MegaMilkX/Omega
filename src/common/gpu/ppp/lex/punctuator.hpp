#pragma once

#include <stdint.h>
#include <string_view>

namespace ppp {


#define GLSL_PUNCTUATORS(X) \
    X(hash, "#") X(lbrace, "{") X(rbrace, "}") X(comma, ",")

enum class punct : uint8_t {
    none,
#define X(id, str) id,
    GLSL_PUNCTUATORS(X)
#undef X
};

struct punct_entry {
    punct id;
    std::string_view spelling;
};

inline constexpr punct_entry punctuator_table[] = {
#define X(id, str) { punct::id, str },
    GLSL_PUNCTUATORS(X)
#undef X
};

constexpr bool punctuators_longest_first() {
    for (size_t i = 1; i < std::size(punctuator_table); ++i)
        if (punctuator_table[i].spelling.size() > punctuator_table[i - 1].spelling.size())
            return false;
    return true;
}
static_assert(punctuators_longest_first(), "punctuator list must be ordered longest first");

inline constexpr std::string_view punct_spelling(punct p) {
    // NOTE: -1 to account for 'none'
    return punctuator_table[size_t(p) - 1].spelling;
}


}

