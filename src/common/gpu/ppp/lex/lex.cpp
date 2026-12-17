#include "lex.hpp"

#include "common.hpp"
#include "../exception.hpp"


namespace ppp {


int lex_whitespace(char_provider& cp, bool& nl) {
    auto begin = cp.tell();
    while (auto ch = cp.peek(0)) {
        if (ch == '\n') {
            nl = true;
            cp.adv(1);
            continue;
        }
        if (is_space(ch)) {
            cp.adv(1);
            continue;
        }
        break;
    }
    auto end = cp.tell();
    return end - begin;
}
int lex_comment(char_provider& cp) {    
    auto begin = cp.tell();
    if (!cp.accept('/')) {
        return 0;
    }
    if (cp.accept('/')) {
        // One line comment
        char ch = cp.peek();
        while (ch != '\n' && !cp.is_eof()) {
            cp.adv();
            ch = cp.peek();
        }
        auto end = cp.tell();
        return end - begin;
    } else if (cp.accept('*')) {
        // multiline
        while (true) {
            if (cp.is_eof()) {
                throw lex_exception("end of file in a multiline comment", cp);
            }
            char ch = cp.peek();
            if (ch == '*' && cp.peek(1) == '/') {
                cp.adv(2);
                break;
            }

            cp.adv();
            ch = cp.peek();
        }
        return cp.tell() - begin;
    }
    cp.rewind(begin);
    return 0;
}

int lex_any(char_provider& cp, token& tok) {
    auto ch = cp.peek(0);
    if (!ch) {
        tok.begin = cp.tell();
        tok.end = cp.tell();
        tok.type = tt_eof;
        return 0;
    }
    if (isspace(ch)) {
        return 0;
    }
    cp.adv(1);
    tok.begin = cp.tell() - 1;
    tok.end = cp.tell();
    tok.type = tt_any;
    return 1;
}

int lex_identifier(char_provider& cp, token& tok) {
    auto begin = cp.tell();
    char ch = cp.peek();
    if (!isalpha(ch) && ch != '_') {
        return 0;
    }
    cp.adv();
    while ((ch = cp.peek()) && (isalnum(ch) || ch == '_')) {
        cp.adv();
    }
    auto end = cp.tell();
    tok.begin = begin;
    tok.end = end;
    tok.type = tt_identifier;
    return end - begin;
}

int lex_op_or_punc(char_provider& cp, token& tok) {
    auto begin = cp.tell();
    for (const punct_entry& e : punctuator_table) {
        bool fits = true;
        for (size_t i = 0; i < e.spelling.size(); ++i) {
            if (cp.peek(i) != e.spelling[i]) {
                fits = false;
                break;
            }
        }
        if (!fits) {
            continue;
        }
        cp.adv(e.spelling.size());
        auto end = cp.tell();
        tok.begin = begin;
        tok.end = end;
        tok.type = tt_op_or_punc;
        tok.punc = e.id;
        return end - begin;
    }
    return 0;
}

bool lex_number(char_provider& cp, token& tok) {
    auto begin = cp.tell();
    while (is_digit(cp.peek())) {
        cp.adv();
    }

    int len = cp.tell() - begin;
    if (len) {
        tok.begin = begin;
        tok.end = begin + len;
        tok.type = tt_number;
        return true;
    }
    return false;
}

bool is_h_char(char c) {
    if (c == '\0' || c == '\n' || c == '>') {
        return false;
    }
    return true;
}
bool is_q_char(char c) {
    if (c == '\0' || c == '\n' || c == '\"') {
        return false;
    }
    return true;
}

int lex_h_char_seq(char_provider& cp) {
    auto begin = cp.tell();
    while (is_h_char(cp.peek())) {
        cp.adv();
    }
    return cp.tell() - begin;
}
int lex_q_char_seq(char_provider& cp) {
    auto begin = cp.tell();
    while (is_q_char(cp.peek())) {
        cp.adv();
    }
    return cp.tell() - begin;
}

bool lex_header_name(char_provider& cp, token& tok) {
    auto begin = cp.tell();
    if (cp.accept('<')) {
        if (!lex_h_char_seq(cp)) {
            throw lex_exception("expected an h-char-sequence", cp);
        }
        if (!cp.accept('>')) {
            throw lex_exception("expected a closing angle bracket", cp);
        }
        tok.begin = begin;
        tok.end = cp.tell();
        tok.type = tt_header_name;
        return true;
    } else if (cp.accept('\"')) {
        if (!lex_q_char_seq(cp)) {
            throw lex_exception("expected a q-char-sequence", cp);
        }
        if (!cp.accept('\"')) {
            throw lex_exception("expected a closing quotation mark", cp);
        }
        tok.begin = begin;
        tok.end = cp.tell();
        tok.type = tt_header_name;
        return true;
    }
    return false;
}

bool lex_token(char_provider& cp, token& tok) {
    bool newline = cp.tell() == 0;
    bool whitespace = false;
    while (lex_whitespace(cp, newline) || lex_comment(cp)) {
        whitespace = true;
    }

    if (lex_identifier(cp, tok)
        || lex_number(cp, tok)
        || lex_op_or_punc(cp, tok)
        || lex_any(cp, tok)
    ) {
        tok.flags |= newline ? TF_BOL : 0;
        tok.flags |= whitespace ? TF_LEAD_SPACE : 0;
        return true;
    }
    return false;
}

bool lex_header_name_token(char_provider& cp, token& tok) {
    bool newline = cp.tell() == 0;
    bool whitespace = false;
    while (lex_whitespace(cp, newline) || lex_comment(cp)) {
        whitespace = true;
    }

    if (lex_header_name(cp, tok)) {
        tok.flags |= newline ? TF_BOL : 0;
        tok.flags |= whitespace ? TF_LEAD_SPACE : 0;
        return true;
    }

    return lex_token(cp, tok);
}


}