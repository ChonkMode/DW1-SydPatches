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
    // Relative to the foot. Mesh centers lie within 80 px, caps extend
    // by at most 24 and corner joins by one more. Store one word per span.
    struct alignas(4) Span
    {
        int8_t left = 127;
        int8_t right = -127;
        int8_t opacity = 0; // 1..60 when active, negated during traversal
        uint8_t edgeLimit = 5;
        int score() const { return (right - left) * opacity; }
    };
    static_assert(sizeof(Span) == 4);
    struct alignas(4) Joint
    {
        int16_t x, y;
        uint8_t w, h, opacity;
        // First five bits name a preceding parent, plus one. Retain
        // mesh presence and sweep eligibility in the exact pose key.
        uint8_t link;
        static constexpr int pivot = 64, isolated = 128;
    };
    static_assert(sizeof(Joint) == 8);
    struct Pose
    {
        unsigned hits, misses, contacts;
        int count;
        bool changed(Joint* saved, const Joint* next, int size);
    };
    // At most four links between two successive rows with two spans
    // each. A link is a pair of byte indices into the span array.
    constexpr int maxLinkBytes = (2 * half - 1) * 4 * 2;
    static_assert(half * 4 <= 256);
    struct Silhouette
    {
        // Two spans per row. The range is in span indices, always even.
        Span spans[4 * half];
        int begin = 4 * half;
        int end = 0;

        void cover(int x, int y, int w, int h, int opacity);
        void contact(const POLY_FT4& anchor, int opacity);
        void sweep(const Joint& a, const Joint& b);
        void rasterize(const Joint* joints, int count, uint8_t* partnerLinks);
        void keepBody();
        void connectLimbs(uint8_t* links);
        void smooth(const uint8_t* first, const uint8_t* last);
    };
    struct Floor
    {
        int16_t left, right;
    };
    struct Strip
    {
        int core, rim, edge;
    };
    void shadeFloor(Strip& strip, int l, int r, int y);

    enum class Sweep : uint8_t
    {
        FullTurn, // 360 degrees over one day
        HalfTurn, // 180 degrees in daylight, retraced at night
    };
    extern Sweep sweep;

    // Field encounters, results and setup all use the current map.
    // VS combat has its own scene and keeps the original shadows.
    inline bool usesMapLighting()
    {
        return GAME_STATE <= 3;
    }

    struct Light
    {
        int x, z, strength, detail, npcDetail, visible, age;
        int moon;
    };
    extern Light light;
    void updateDetail();
    void skyCycle();
    void moonEdge(Strip& strip, int width);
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
    bool crowd(const POLY_FT4& anchor, void* bucket, uint32_t* base, int opacity);
    bool prepareChest(const Vector& location, int width, int height);
    bool clipFloor(Floor* floor, int top, int anchor, const Silhouette& shadow);
    void beginFrame();
    // center.pad packs the unlinked radius in bits 0–8 and the reduction
    // for a swept partner part in bits 9–15.
    struct alignas(4) Part
    {
        SVector center;
    };
    constexpr int limit = 32;
    constexpr int playerBones = 17;
    void measureModel(Part* parts, Entity& entity, bool partner, int count);
    void measurePart(const TMD_STRUCT& mesh, SVector& center, bool partner);
    void measure(int instanceId, Entity& entity);
    bool draw(Entity& entity, const POLY_FT4& anchor, bool mirror);
}
