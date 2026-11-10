#pragma once

#include <stdint.h>
#include "platform/gl/glextutil.h"


enum class GPU_Topology : uint8_t {
    Points,
    LineStrip,
    LineLoop,
    Lines,
    LineStripAdjacency,
    LinesAdjacency,
    TriangleStrip,
    TriangleFan,
    Triangles,
    TriangleStripAdjacency,
    TrianglesAdjacency,
    Patches
};
inline GLenum GPU_TopologyToGL(GPU_Topology t) {
    switch (t) {
    case GPU_Topology::Points: return GL_POINTS;
    case GPU_Topology::LineStrip: return GL_LINE_STRIP;
    case GPU_Topology::LineLoop: return GL_LINE_LOOP;
    case GPU_Topology::Lines: return GL_LINES;
    case GPU_Topology::LineStripAdjacency: return GL_LINE_STRIP_ADJACENCY;
    case GPU_Topology::LinesAdjacency: return GL_LINES_ADJACENCY;
    case GPU_Topology::TriangleStrip: return GL_TRIANGLE_STRIP;
    case GPU_Topology::TriangleFan: return GL_TRIANGLE_FAN;
    case GPU_Topology::Triangles: return GL_TRIANGLES;
    case GPU_Topology::TriangleStripAdjacency: return GL_TRIANGLE_STRIP_ADJACENCY;
    case GPU_Topology::TrianglesAdjacency: return GL_TRIANGLES_ADJACENCY;
    case GPU_Topology::Patches: return GL_PATCHES;
    }
    return GL_FALSE;
}

