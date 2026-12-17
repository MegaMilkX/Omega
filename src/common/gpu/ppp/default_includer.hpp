#pragma once

#include <filesystem>


namespace ppp {


class default_includer : public includer {
    struct Item {
        include_data incl_data;
        std::string content;
    };
    std::map<std::string, std::unique_ptr<Item>> map;

    include_data* get_canonical(const std::string& canon) {
        auto it = map.find(canon);
        if (it != map.end()) {
            return &it->second->incl_data;
        }

        std::ifstream file(canon, std::ios::binary);
        if (!file) {
            // TODO: find a way to report the specific error
            return nullptr;
        }

        Item* pitem = new Item();
        std::ostringstream ss;
        ss << file.rdbuf();
        pitem->content = ss.str();
        pitem->incl_data.data = pitem->content.data();
        pitem->incl_data.size = pitem->content.size();
        pitem->incl_data.header_name = canon;
        pitem->incl_data.err_msg = "";
        map.insert(std::make_pair(canon, std::unique_ptr<Item>(pitem)));
        return &pitem->incl_data;
    }

    include_data* include_from_dirs(const char* name, const char* from, size_t depth) {   
        std::error_code ec;
        std::filesystem::path path;     
        for (const auto& d : include_dirs) {
            path = std::filesystem::canonical(d + "/" + name, ec);
            if (!ec) {
                break;
            }
        }
        if (ec) {
            std::string msg = ec.message();
            printf("ERR: %s\n", msg.c_str());
            return nullptr;
        }

        std::string s = path.string();
        return get_canonical(s);
    }
public:
    std::vector<std::string> include_dirs;

    include_data* include_local(const char* name, const char* from, size_t depth) override {
        std::error_code ec;
        std::filesystem::path path;

        std::filesystem::path dir = from;
        dir.remove_filename();
        path = std::filesystem::canonical(dir / name, ec);
        if (!ec) {
            std::string s = path.string();
            return get_canonical(s);
        }

        return include_from_dirs(name, from, depth);
    }
    include_data* include_system(const char* name, const char* from, size_t depth) override {
        return include_from_dirs(name, from, depth);
    }
    void release(ppp::include_data* included) override {
        // TODO: not called currently, maybe unnecessary?
    }
};


}

