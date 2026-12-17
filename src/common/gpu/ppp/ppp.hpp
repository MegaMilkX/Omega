#pragma once

#include "pp_state.hpp"
#include "result.hpp"


namespace ppp {


bool preprocess(const pp_config& conf, const char* name, const char* text, size_t len, pp_result& snip);


}