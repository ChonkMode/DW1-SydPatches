#pragma once

#include "extern/dw1.hpp"
#include "extern/libgpu.hpp"

namespace TerrainShadow
{
    // Classify the game's map and species IDs at compile time. Emit
    // one bit per ID instead of a chain of comparisons in the field.
    struct IdSet
    {
        unsigned char bits[32]{};
        constexpr explicit IdSet(bool (*include)(int))
        {
            for (int id = 0; id < 256; ++id)
                if (include(id)) bits[id >> 3] |= 1u << (id & 7);
        }
        constexpr bool contains(unsigned id) const
        {
            return id < 256 && (bits[id >> 3] & (1u << (id & 7)));
        }
    };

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
        void contact(const POLY_FT4& anchor, int x, int opacity, bool companion);
        void sweep(const Joint& a, const Joint& b);
        void keepBody();
        void connectLimbs();
    };
    struct Floor
    {
        int16_t left = 1024;
        int16_t right = -1024;
    };
    Floor contactBand(int x, int center, int height);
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
    extern Entity* fadingNpc;
    int partnerHeight(int height, int reach, int weight, int& opacity, int radius);
    bool simple(DigimonType type);
    struct Contact
    {
        int dx, dy, w, h;
    };
    Contact footprint(const POLY_FT4& anchor);
    int groundPitch();
    struct GroundBand
    {
        int x, y, offset, radius;
        bool emit(void* bucket, uint32_t* base, int opacity) const;
    };
    struct Steps
    {
        int midX, center, dx, dy, radius, l, r;
        bool tamer;
        void emit(void* bucket, uint32_t* base, int opacity) const;
    };
    bool crowd(const POLY_FT4& anchor, void* bucket, uint32_t* base, int opacity, bool tamer);
    bool prepareChest(const Vector& location, int width, int height);
    void clipFloor(Floor* floor, int top, int anchor, const Silhouette& shadow);
    void beginFrame();
    // center.pad packs the unlinked radius in bits 0–8 and the reduction
    // for a swept partner part in bits 9–15.
    void measurePart(const TMD_STRUCT& mesh, SVector& center, bool partner);
    void measure(int instanceId, Entity& entity);
    bool draw(Entity& entity, const POLY_FT4& anchor, bool mirror);
}
