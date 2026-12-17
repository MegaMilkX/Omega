#pragma once

#include <exception>
#include <format>
#include <string>
#include "char_provider.hpp"
#include "lex/token.hpp"
#include "common.hpp"


namespace ppp {


class exception : public std::exception {
protected:
    std::string message;
public:
    const char* what() const noexcept {
        return message.c_str();
    }    
};

struct lex_exception : public exception {
    int line = 0;
    int col = 0;

    lex_exception(std::string_view msg, const char_provider& cp, const token& tok) {
        auto at = cp.loc_at(tok.begin);
        line = at.line;
        col = at.col;
        message = msg;
    }
    lex_exception(std::string_view msg, const char_provider& cp) {
        auto at = cp.loc();
        line = at.line;
        col = at.col;
        message = msg;
    }
};

class pp_exception : public exception {
public:
    pp_exception(std::string_view msg, where_t w) {
        message = std::format("'{}' ({}, {}): error: {}", w.name, w.line, w.col, msg);
    }
};


}