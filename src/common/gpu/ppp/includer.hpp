#pragma once

#include <string>


namespace ppp {

struct include_data {
    std::string header_name;
    const char* data = nullptr;
    size_t size = 0;
    std::string err_msg;
};

class includer {
public:
    virtual ~includer() {}

    virtual include_data*   include_local(const char* header_name, const char* from, size_t depth) = 0;
    virtual include_data*   include_system(const char* header_name, const char* from, size_t depth) = 0;
    virtual void        release(include_data*) = 0;
};


}

