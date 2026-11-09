#include "vao_pool.hpp"


static GLuint makeVao(const gpuVAO_Desc& desc) {
    GLuint vao = 0;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    int divisors[GPU_MAX_VERTEX_ATTRIBS] = { 0 };
    for (int i = 0; i < GPU_MAX_VERTEX_ATTRIBS; ++i) {
        const auto& a = desc.attribs[i];
        if (!a.enabled()) {
            continue;
        }
        divisors[a.binding_index()] = a.divisor();
        glEnableVertexAttribArray(i);
        glVertexAttribBinding(i, a.binding_index());
        glVertexAttribFormat(i, a.count(), GPU_AttribTypeToGL(a.type()), a.normalized(), a.relative_offset);
    }
    for (int i = 0; i < GPU_MAX_VERTEX_ATTRIBS; ++i) {
        if (divisors[i] == 0) {
            continue;
        }
        glVertexBindingDivisor(i, divisors[i]);
    }

    glBindVertexArray(0);
    return vao;
}


GLuint gpuVAO_Pool::acquire(const gpuVAO_Desc& desc) {
    auto it = vao_map.find(desc);
    if (it != vao_map.end()) {
        LOG_DBG("### VAO FOUND: " << desc.hash() << " ###");
        return it->second;
    }
    GLuint gl_vao = makeVao(desc);
    it = vao_map.insert(std::make_pair(desc, gl_vao)).first;
    LOG_DBG("### VAO CREATED: " << desc.hash() << " ###");
    desc.dbgLog();
    return it->second;
}