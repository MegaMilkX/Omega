#pragma once

#include "../char_provider.hpp"
#include "token.hpp"


namespace ppp {


bool lex_token(char_provider& cp, token& tok);
bool lex_header_name_token(char_provider& cp, token& tok);


}