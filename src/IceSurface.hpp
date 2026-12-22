#pragma once

namespace IceSurface
{
    // Armips imports the field and frame objects separately and cannot merge weak definitions.
    [[gnu::always_inline]]
    constexpr bool fishing(int id) { return id == 6 || id == 8; }

    // Every map has floor vectors. Some add an authored outline and
    // finish, others have a separate reflective ice or water mask.
    enum class Material : unsigned char { Ordinary, Dry, Ice, Water };

    constexpr bool mansion(int id)
    {
        return (id >= 51 && id <= 60) || (id >= 62 && id <= 64) || id == 224 || id == 232;
    }

    constexpr bool emissive(int id)
    {
        return id == 166 || id == 167 || id == 210 || id == 212 || id == 219 || id == 222 ||
               id == 225 || (id >= 229 && id <= 231) || (id >= 247 && id <= 249) ||
               id == 253 || id == 254;
    }

    constexpr bool hasCarpet(int id)
    {
        return id == 52 || id == 53 || id == 55 || id == 59 || id == 62 || id == 63;
    }

    constexpr Material maskMaterial(int id)
    {
        if (fishing(id) || id == 5 || id == 11 || id == 12) return Material::Water;
        if (id == 92 || id == 94 || (id >= 97 && id <= 104) || (id >= 132 && id <= 137) ||
            (id >= 158 && id <= 162) || id == 235) return Material::Ice;
        if (id == 9 || id == 10 || id == 36 || id == 39 || id == 127 || id == 129 ||
            mansion(id) || emissive(id))
            return Material::Dry;
        return Material::Ordinary;
    }

    constexpr bool fieldMap(int id)
    {
        return id >= 0 && id < 255 && id != 50 && id != 61 && id != 65 &&
               !(id >= 239 && id <= 246) && !(id >= 250 && id <= 252);
    }

    constexpr int floorCapacity = 1664;
    struct alignas(4) FloorAtlas
    {
        unsigned char data[floorCapacity];
        unsigned short index[256];
    };
    static_assert(sizeof(FloorAtlas) == 2176);
    extern "C" FloorAtlas FLOOR_ATLAS;
    extern int floorLoaded;

    constexpr bool inBackground(int id)
    {
        return id == 5 || (id >= 97 && id <= 104) || id == 136 || id >= 158;
    }

    constexpr int capacity = 1344;
    // Optional paired X bounds (four-pixel units) per four background rows.
    extern const unsigned char* carpetRows;
    void load(int id, const unsigned char* data, bool background);
    Material interior();
    bool active();

    struct Region
    {
        int left, top, right, bottom;
    };

    int bands(const Region& box, Region* out);
    struct Span { int left, right, endY; };
    bool indexDry(const unsigned char* data, int length, unsigned short* index);
    Span drySpan(const unsigned char* run, int x, int y, int left, int right);
    Span commonFloor(int x, int top, int bottom);
    // A complete strip in map-centered coordinates, or an empty span.
    Span contactBand(int x, int center, int height);
    Span span(int x, int y, int left, int right);
    // Input coordinates are relative to the center of the map background.
    bool reflective(int x, int y);
} // namespace IceSurface
