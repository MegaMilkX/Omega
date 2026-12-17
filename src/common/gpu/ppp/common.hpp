#pragma once

#include <string_view>


namespace ppp {



struct where_t {
    std::string_view name;
    unsigned line, col;
};


}

