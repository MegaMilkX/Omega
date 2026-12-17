#pragma once

#include "lex.hpp"


namespace ppp {


using lex_pos = size_t;

class lexer {
    char_provider* cp = nullptr;
    std::vector<token> cache;
    size_t at = 0;
    bool expect_header_name = false;

    void lex_one() {
        token t;
        lex_token(*cp, t);
        if (cache.size() > 0) {
            t.prev_end = cache.back().end;
        }
        cache.push_back(t);
    }
    void lex_one_header_name() {
        token t;
        lex_header_name_token(*cp, t);
        if (cache.size() > 0) {
            t.prev_end = cache.back().end;
        }
        cache.push_back(t);
    }
public:
    lexer() : cp(nullptr) {}
    lexer(char_provider* cp) {
        init(cp);
    }

    void init(char_provider* cp) {
        this->cp = cp;
        cache.clear();
        at = 0;
        lex_one();
        cache[0].flags |= TF_BOL;
    }

    bool is_eof() const {
        return cache[at].type == tt_eof;
    }

    token peek(size_t offs = 0) {
        while (at + offs >= cache.size() && cache.back().type != tt_eof) {
            lex_one();
        }
        return cache[std::min(at + offs, cache.size() - 1)];
    }
    token peek_header_name(size_t offs = 0) {
        if (at + offs < cache.size()) {
            cp->rewind(cache[at + offs].begin);
            cache.resize(at + offs);
        }
        while (at + offs >= cache.size() && cache.back().type != tt_eof) {
            if (cache.size() == at + offs) {
                lex_one_header_name();
            } else {
                lex_one();
            }
        }
        return cache[std::min(at + offs, cache.size() - 1)];
    }
    void adv(size_t offs = 1) {
        while (offs--) {
            if (cache[at].type == tt_eof) {
                return;
            }
            if (++at == cache.size()) {
                lex_one();
            }
        }
    }
    token eat() {
        token t = peek(0);
        adv(1);
        return t;
    }
    token eat_header_name() {
        token t = peek_header_name(0);
        adv(1);
        return t;
    }

    lex_pos tell() const { return at; }
    void rewind(lex_pos p) { at = p; }

    std::string_view spell(token& t) {
        return cp->view(t.begin, t.end);
    }

    char_provider* get_provider() {
        return cp;
    }
};


}

