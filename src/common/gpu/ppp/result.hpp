#pragma once

#include <string>
#include <map>
#include <vector>
#include "lex/token.hpp"


namespace ppp {

    
struct permute_slot {
    std::string name;
    int bit = 0;
    int bitlen = 0;
    std::map<std::string, int> enumerators;
};

struct pp_result {
    uint32_t version = 0;
    std::string text;

    int permute_bitlen = 0; // total
    std::map<std::string, permute_slot> permute_slots;
};


}

