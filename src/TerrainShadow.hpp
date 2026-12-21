#pragma once

#include "extern/dw1.hpp"
#include "extern/libgpu.hpp"

namespace TerrainShadow
{
    constexpr int half = 40;
    struct Span
    {
        int16_t left = 1024;
        int16_t right = -1024;
        int16_t opacity = 0;
        int score() const { return (right - left) * opacity; }
    };
    struct Joint
    {
        int16_t x, y;
        uint8_t w, h, opacity;
    };
    struct Silhouette
    {
        // Two spans per row. The range is in span indices, always even.
        Span spans[4 * half];
        int begin = 4 * half;
        int end = 0;

        void cover(int x, int y, int w, int h, int opacity);
        void sweep(const Joint& a, const Joint& b);
        void keepBody();
    };
    struct Floor
    {
        int16_t left = 1024;
        int16_t right = -1024;
    };
    struct Strip
    {
        int core, rim, edge;
    };
    void shadeFloor(Strip& strip, int l, int r, int y);

    struct Light
    {
        int x, z, strength, detail, npcDetail, visible, age;
    };
    extern Light light;
    void clipFloor(Floor* floor, const Vector& loc, int top, int anchor);
    void beginFrame();
    // center.pad packs the radius in bits 0–8, the local axis in bits 9–10
    // and the offset in four-unit steps in bits 11–15.
    void measurePart(const TMD_STRUCT& mesh, SVector& center, bool articulated);
    void measure(int instanceId, Entity& entity);
    bool draw(Entity& entity, const POLY_FT4& anchor, bool mirror);
}
