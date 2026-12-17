#pragma once

#include <string>
#include <vector>


namespace ppp {


constexpr static char CH_EOF = 0;

using cp_pos = size_t;

struct cp_loc {
    unsigned line;
    unsigned col;
};

class char_provider {
    const char* data = nullptr;
    size_t size = 0;
    size_t at_raw = 0;
    size_t at = 0;
    size_t cache_end = 0;
    std::string cache;  // translated characters, but utf8 left encoded
    std::vector<size_t> line_table;

    // DOES NOT mutate cache
    char load_p1() {
        if (at_raw >= size) {
            if (cache.empty() || cache.back() != '\n') {
                return '\n';
            }
            return CH_EOF;
        }
        
        char ch = data[at_raw];
        if (ch == '\r') {
            if (at_raw + 1 < size && data[at_raw + 1] == '\n') {
                at_raw += 2;
            } else {
                at_raw += 1;
            }
            return '\n';
        }
        at_raw += 1;
        return ch;
    }

    // Updates cache
    char load_next() {
        const size_t i = cache.size();
        while (true) {
            char ch = load_p1();
            size_t rw = at_raw; // rewind point
            if (ch == '\\') {
                ch = load_p1();
                if (ch == '\n') {
                    line_table.push_back(i);
                    continue;
                }
                at_raw = rw;
                cache.push_back('\\');
                return '\\';
            }
            cache.push_back(ch);
            if (ch == '\n') {
                line_table.push_back(i + 1);
            }
            return ch;
        }
    }
public:
    char_provider() {}
    char_provider(const char* data, size_t size) {
        init(data, size);
    }

    void init(const char* data, size_t size) {
        this->data = data;
        this->size = size;
        cache.reserve(size + 1); // +1 for extra \n when input doesn't end with it naturally
        line_table.push_back(0);
        // TODO:
        // Skip BOM
        load_next();
    }

    bool is_eof() const {
        return cache[at] == '\0';
    }

    // Returns character at cursor + offs
    char peek(size_t offs = 0) {
        while (
            offs &&
            at + offs >= cache.size() &&
            load_next()
        );

        const size_t i = at + offs;
        return i < cache.size() ? cache[i] : CH_EOF;
    }
    // Advances cursor, obviously
    void adv(size_t offs = 1) {
        while (offs--) {
            ++at;
            if (at == cache.size()) {
                if(!load_next()) {
                    break;
                }
            }
        }
    }
    // Returns character at cursor and advances by 1
    char eat() {
        char ch = peek(0);
        adv(1);
        return ch;
    }
    bool accept(char ch) {
        if (peek(0) != ch) {
            return false;
        }
        adv(1);
        return true;
    }

    cp_pos tell() const { return at; }
    void rewind(cp_pos p) { at = p; }

    std::string text(cp_pos begin, cp_pos end) const {
        return std::string(cache.data() + begin, cache.data() + end);
    }
    std::string_view view(cp_pos begin, cp_pos end) const {
        return std::string_view(cache.data() + begin, end - begin);
    }

    cp_loc loc_at(cp_pos p) const {
        auto it = std::upper_bound(line_table.begin(), line_table.end(), p);
        size_t ls = *(it - 1);
        unsigned col = 1;
        for (size_t i = ls; i < p; ++i) {
            col += (cache[i] & 0xC0) != 0x80;
        }
        return { unsigned(it - line_table.begin()), col };
    }
    cp_loc loc() const { return loc_at(tell()); }

    const char* get_cache() const {
        return cache.data();
    }
    size_t cache_len() const {
        return cache.size();
    }
};

}

