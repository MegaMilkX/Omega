#pragma once

#include <memory>
#include <unordered_map>
#include <vector>
#include <stdarg.h>
#include "common.hpp"
#include "lex/lexer.hpp"
#include "includer.hpp"


namespace ppp {

    
enum class log_t {
    msg, warn, err
};

struct pp_config {
    typedef void(*log_callback_t)(log_t, const std::string& msg);

    ppp::includer* includer = nullptr;
    log_callback_t log_cb;
};

struct file_entry {
    file_id         id;
    std::string     name;
    cp_pos          included_at = 0;
    include_data*   incl = nullptr;
    std::unique_ptr<char_provider>  cp;
    std::unique_ptr<lexer>          lex;
    bool            pragma_once = false;
};

struct file_frame {
    file_id file;
    cp_pos  included_at = 0;
};

struct pp_state {
    pp_config config;
    std::vector<file_entry> file_entries;
    std::unordered_map<std::string, file_id> file_map;
    std::vector<file_frame> file_stack;
    std::vector<char> synth_blob;

    std::vector<token> make_tokens(const char* text, size_t len) {
        std::vector<token> out;
        char_provider cp(text, len);
        while (true) {
            token tok{};
            if (!lex_token(cp, tok)) {
                break;
            }
            tok.begin += synth_blob.size();
            tok.end += synth_blob.size();
            tok.prev_end += synth_blob.size();
            tok.flags |= TF_SYNTH;
            out.push_back(tok);
        }
        synth_blob.insert(synth_blob.end(), cp.get_cache(), cp.get_cache() + cp.cache_len());
        return out;
    }
    std::vector<token> make_tokens(const std::string& text) {
        return make_tokens(text.data(), text.size());
    }

    file_entry& get_file(file_id i) {
        return file_entries[i];
    }
    file_id register_file(const char* name, const char* text, size_t len) {
        file_id fid = file_entries.size();
        file_entry& e = file_entries.emplace_back();
        e.id = fid;
        e.name = name;
        e.incl = nullptr;
        e.cp.reset(new char_provider(text, len));
        e.lex.reset(new lexer(e.cp.get()));
        file_map[name] = fid;
        return fid;
    }
    file_id register_file(include_data* incl) {
        file_id fid = file_entries.size();
        file_entry& e = file_entries.emplace_back();
        e.id = fid;
        e.name = incl->header_name;
        e.incl = incl;
        e.cp.reset(new char_provider(incl->data, incl->size));
        e.lex.reset(new lexer(e.cp.get()));
        file_map[incl->header_name] = fid;
        return fid;
    }
    void init(const pp_config& conf, const char* name, const char* text, size_t len) {
        config = conf;
        auto f = register_file(name, text, len);
        file_stack.push_back(file_frame{
            f, 0
        });
    }
    void include(include_data* incl, cp_pos included_at) {
        auto it = file_map.find(incl->header_name);
        file_id fid = 0;
        if (it == file_map.end()) {
            fid = register_file(incl);
        } else {
            fid = it->second;
        }

        auto& file = get_file(fid);
        if (incl != file.incl) {
            // TODO: throw exception("different include_data object for the same file name");
        }
        if (file.pragma_once) {
            return;
        }
        file.lex->rewind(0);
        file_stack.push_back(file_frame{
            fid, included_at
        });
    }

    file_frame& get_cur_file() {
        return file_stack.back();
    }
    file_entry& get_cur_file_entry() {
        auto fid = file_stack.back().file;
        return file_entries[fid];
    }
    void pop_file() {
        file_stack.pop_back();
    }
    lexer& get_lexer() {
        lexer* lx = get_file(file_stack.back().file).lex.get();
        return *lx;
    }

    std::string_view spell(token tok) const {
        if (tok.flags & TF_SYNTH) {
            return std::string_view(
                synth_blob.data() + tok.begin,
                tok.end - tok.begin
            );
        }
        auto& e = file_entries[tok.file];
        return e.lex->spell(tok);
    }

    where_t where(token tok) const {
        if (tok.flags & TF_SYNTH) {
            return { "SYNTHETIC", 0, 0 };
        }
        auto& e = file_entries[tok.file];
        auto lc = e.lex->get_provider()->loc_at(tok.begin);
        return {
            e.name, lc.line, lc.col
        };
    }

    void logf(log_t t, const char* fmt, ...) {
        if(!config.log_cb) return;

        char buf[4096];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);

        config.log_cb(t, buf);
    }
};


}

