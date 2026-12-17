#pragma once

#include "../char_provider.hpp"
#include "punctuator.hpp"


namespace ppp {
   

using file_id = uint32_t;

enum token_type : uint8_t {
    tt_eof,
    tt_whitespace,
    tt_identifier,
    tt_op_or_punc,
    tt_number,
    tt_header_name,
    tt_any,
};
inline const char* pp_token_type_to_string(token_type t) {
    switch (t) {
    case tt_eof: return "tt_eof";
    case tt_whitespace: return "tt_whitespace";
    case tt_identifier: return "tt_identifier";
    case tt_op_or_punc: return "tt_op_or_punc";
    case tt_number: return "tt_number";
    case tt_header_name: return "tt_header_name";
    case tt_any: return "tt_any";
    default: return "<unknown>";
    }
}

constexpr static uint8_t TF_BOL             = 0x01; // beginning of line
constexpr static uint8_t TF_LEAD_SPACE      = 0x02;
constexpr static uint8_t TF_SYNTH           = 0x04;

struct token {
    file_id     file        = 0;
    cp_pos      begin       = 0;
    cp_pos      end         = 0;
    cp_pos      prev_end    = 0;
    token_type  type        = tt_eof;
    punct       punc        = punct::none;
    uint8_t     flags       = 0;

    bool is_bol() const { return flags & TF_BOL; }
    bool has_leading_space() const { return flags & TF_LEAD_SPACE; }
};

constexpr static token PP_TOKEN_EOF = { 0, 0, 0, 0, tt_eof, punct::none, 0 };


}
