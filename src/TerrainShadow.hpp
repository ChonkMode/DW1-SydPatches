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
        int8_t opacity = 0; // 1..60 when active, negated during traversal
        uint8_t edgeLimit = 5;
        int score() const { return (right - left) * opacity; }
    };
    static_assert(sizeof(Span) == 6);
    struct Joint
    {
        int16_t x, y;
        uint8_t w, h, opacity;
        bool linked;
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
        void connectLimbs();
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
    void clipFloor(Floor* floor, const Vector& loc, int top, int anchor, const Silhouette& shadow);
    void beginFrame();
    // center.pad packs the unlinked radius in bits 0–8 and the reduction
    // for a swept partner part in bits 9–15.
    void measurePart(const TMD_STRUCT& mesh, SVector& center, bool partner);
    void measure(int instanceId, Entity& entity);
    bool draw(Entity& entity, const POLY_FT4& anchor, bool mirror);
}
