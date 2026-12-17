#include "ppp.hpp"

#include <algorithm>
#include "pp_state.hpp"
#include "exception.hpp"
#include "lex/common.hpp"


namespace ppp {


bool parse_number(const char_provider& cp, const token& tok, uintmax_t& out) {
    if (tok.type != tt_number) {
        return false;
    }
    auto s = cp.view(tok.begin, tok.end);
    out = 0;
    int i = 0;
    while (i < s.size()) {
        if (!is_digit(s[i])) {
            // TODO: should be an error
            break;
        }
        out = out * 10 + (s[i] - '0');
        ++i;
    }
}

inline bool is_eol(const token& t) {
    return t.type == tt_eof || (t.flags & TF_BOL);
}

void skip_to_eol(lexer& lex) {
    for (token t = lex.peek(); !is_eol(t); t = lex.peek()) {
        lex.adv();
    }
}

bool do_version(pp_state& pps, ppp::lexer& lex, pp_result& snip) {
    auto tok = lex.peek();
    if (tok.type != tt_number) {
        throw pp_exception("#version must be an integer", pps.where(tok));
    }

    uintmax_t num = 0;
    parse_number(*lex.get_provider(), tok, num);
    snip.version = std::max(snip.version, uint32_t(num));

    // TODO: garbage after directive?
    skip_to_eol(lex);
    return true;
}

bool do_pragma(pp_state& pps, ppp::lexer& lex, pp_result& snip) {
    auto tok = lex.peek();
    if (tok.type != tt_identifier) {
        return false;
    }
    std::string prag(lex.spell(tok));

    if (prag == "once") {
        auto& e= pps.get_cur_file_entry();
        e.pragma_once = true;
        lex.adv();
        skip_to_eol(lex);
        return true;
    }
    return false;
}

static int bit_length(uint64_t x) {
    int n = 0;
    while (x > 0) { x >>= 1; ++n; }
    return n;
}

bool do_permute(pp_state& pps, ppp::lexer& lex, pp_result& snip) {
    auto tok = lex.peek();
    if (tok.is_bol() || tok.type != tt_identifier) {
        throw pp_exception("#permute must be followed by an identifier", pps.where(tok));
    }

    std::string ident(lex.spell(tok));
    if (snip.permute_slots.find(ident) != snip.permute_slots.end()) {
        throw pp_exception("permutation slot redefinition", pps.where(tok));
    }
    lex.adv();
    
    bool explicit_bitlen = false;
    int bitlen = 1;
    tok = lex.peek();
    if (tok.type == tt_number) {
        uintmax_t num = 0;
        parse_number(*lex.get_provider(), tok, num);
        if (num >= 64) {
            throw pp_exception("#permute bit length cannot exceed 64", pps.where(tok));
        }
        explicit_bitlen = true;
        bitlen = int(num);
        lex.adv();
        tok = lex.peek();
    }

    std::map<std::string, int> enumerators;
    int enumerator_count = 0;
    if (tok.punc == punct::lbrace) {
        lex.adv();
        tok = lex.peek();
        while (tok.type == tt_identifier) {
            std::string spl(lex.spell(tok));
            if (enumerators.find(spl) != enumerators.end()) {
                throw pp_exception("permute enumerator redeclaration", pps.where(tok));
            }
            enumerators.insert(std::make_pair(spl, enumerator_count++));

            lex.adv();
            tok = lex.peek();
            if (tok.punc == punct::comma) {
                lex.adv();
                tok = lex.peek();
                continue;
            }
            break;
        }
        if (tok.punc != punct::rbrace) {
            throw pp_exception("expected a closing brace", pps.where(tok));
        }

        int enum_bitlen = bit_length(std::max(0, enumerator_count - 1));
        if (explicit_bitlen) {
            if(bitlen < enum_bitlen) {
                throw pp_exception("permute enumerators exceed declared bit length", pps.where(tok));
            }
        } else {
            bitlen = enum_bitlen;
        }

        lex.adv();
        tok = lex.peek();
    }

    if (!tok.is_bol()) {
        throw pp_exception("garbage tokens at end of #permute directive", pps.where(tok));
    }

    permute_slot slot;
    slot.bit = snip.permute_bitlen;
    slot.bitlen = bitlen;
    slot.name = ident;
    slot.enumerators = std::move(enumerators);
    snip.permute_slots.insert(
        std::make_pair(ident, slot)
    );
    snip.permute_bitlen += bitlen;
    /*
    logf(log_type::message, "permute %s, bit %i, len %i", ident.c_str(), slot.bit, slot.bitlen);
    for (auto& e : slot.enumerators) {
        logf(log_type::message, "\t%s = %i", e.first.c_str(), e.second);
    }*/

    return true;
}

bool do_include(pp_state& pps, ppp::lexer& lex, pp_result& snip) {
    token tok = lex.peek_header_name();
    if (tok.type != tt_header_name) {
        throw pp_exception("expected a header name", pps.where(tok));
    }
    cp_pos included_at = lex.get_provider()->tell(); // somewhere before the new line, column doesn't matter
    skip_to_eol(lex);

    if (pps.config.includer) {
        include_data* incl = nullptr;
        auto spl = lex.spell(tok);
        std::string fname(spl.begin() + 1, spl.begin() + spl.size() - 1);
        auto& fe = pps.get_cur_file_entry();
        if (spl[0] == '<') {
            incl = pps.config.includer->include_system(
                fname.c_str(), fe.name.c_str(),
                pps.file_stack.size()
            );
        } else if (spl[0] == '\"') {
            incl = pps.config.includer->include_local(
                fname.c_str(), fe.name.c_str(), 
                pps.file_stack.size()
            );
        }
        if (!incl) {
            throw pp_exception("include_data is null", pps.where(tok));
        }
        pps.include(incl, included_at);
    }

    return true;
}

bool handle_hash_directive(pp_state& pps, ppp::lexer& lex, pp_result& snip) {    
    auto begin = lex.tell();

    auto tok = lex.peek();
    if (tok.punc != punct::hash) {
        return false;
    }
    if (!tok.is_bol()) {
        return false;
    }
    lex.adv();

    tok = lex.peek();
    if (tok.is_bol() || tok.type != tt_identifier) {
        lex.rewind(begin);
        return false;
    }

    lex.adv();

    auto spl = lex.spell(tok);
    if (spl == "permute") return do_permute(pps, lex, snip);
    if (spl == "include") return do_include(pps, lex, snip);
    if (spl == "pragma") {
        if (!do_pragma(pps, lex, snip)) {
            // leaving unsupported pragmas unconsumed
            lex.rewind(begin);
            return false;
        }
        return true;
    }
    if (spl == "version") return do_version(pps, lex, snip);
    
    lex.rewind(begin);
    return false;
}

bool handle_directive(pp_state& pps, ppp::lexer& lex, pp_result& snip) {
    if (handle_hash_directive(pps, lex, snip)) {
        return true;
    }

    return false;
}

bool preprocess(const pp_config& conf, const char* name, const char* text, size_t len, pp_result& snip) {
    pp_state pps;
    pps.init(conf, name, text, len);

    std::vector<token> tokens;
    try {
        while (true) {
            // pop files until not eof
            {
                bool finished = false;
                while (true) {
                    auto& lx = pps.get_lexer();
                    if (!lx.is_eof()) {
                        break;
                    }
                    auto eof_tok = lx.peek();
                    cp_pos included_at = pps.get_cur_file().included_at;
                    pps.pop_file();
                    if (pps.file_stack.empty()) {
                        tokens.push_back(eof_tok);
                        finished = true;
                        break;
                    }

                    auto& fe = pps.get_cur_file_entry();
                    auto lc = fe.cp->loc_at(included_at);
                    auto ln_tokens = pps.make_tokens(std::format("\n#line {} {}", lc.line + 1, fe.id));
                    tokens.insert(tokens.end(), ln_tokens.begin(), ln_tokens.end());
                }
                if (finished) {
                    break;
                }
            }

            auto& lex = pps.get_lexer();            
            auto tok = lex.peek();
            if(tok.prev_end != tok.begin) {
                token ws_tok{
                    .file = pps.get_cur_file().file,
                    .begin = tok.prev_end,
                    .end = tok.begin,
                    .type = tt_whitespace,
                    .punc = punct::none,
                    .flags = 0
                };
                tokens.push_back(ws_tok);
            }

            if (handle_directive(pps, lex, snip)) {
                lex.rewind(lex.tell() - 1);
                lex.adv();
                continue;
            }

            tok.file = pps.get_cur_file().file;
            tokens.push_back(tok);

            lex.adv();
        }
    } catch (const lex_exception& ex) {
        pps.logf(
            log_t::err, "'%s' (%i, %i): lex error: %s",
            pps.get_cur_file_entry().name.c_str(), ex.line, ex.col, ex.what()
        );
    } catch (const pp_exception& ex) {
        pps.logf(log_t::err, ex.what());
        return false;
    }

    size_t result_len = 0;
    for (auto& t : tokens) {
        if (t.begin > t.end) {
            pps.logf(log_t::err, "malformed token encountered (begin > end), skipping");
            return false;
        }
        result_len += t.end - t.begin;
    }

    std::string result;
    result.reserve(result_len);
    for (auto& t : tokens) {
        if (t.flags & TF_SYNTH) {
            if (t.flags & TF_BOL) {
                result += "\n";
            } else if (t.flags & TF_LEAD_SPACE) {
                result += " ";
            }
        }
        result += pps.spell(t);
    }
    snip.text = std::move(result);

    return true;
}

}