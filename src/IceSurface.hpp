#pragma once

namespace IceSurface
{
    // Armips imports the field and frame objects separately and cannot merge weak definitions.
    [[gnu::always_inline]]
    constexpr bool fishing(int id) { return id == 6 || id == 8; }

    [[gnu::always_inline]]
    constexpr bool floorOnly(int id) { return id == 36 || id == 39 || id == 127 || id == 129; }

    constexpr bool supported(int id)
    {
        return floorOnly(id) || fishing(id) || id == 5 || id == 11 || id == 12 || id == 92 || id == 94 || (id >= 97 && id <= 104) ||
               (id >= 132 && id <= 137) || (id >= 158 && id <= 162) || id == 235;
    }

    constexpr bool inBackground(int id)
    {
        return id == 5 || id == 12 || (id >= 97 && id <= 104) || id == 136 || id >= 158;
    }

    constexpr int capacity = 1344;
    void load(int id, const unsigned char* data, bool background);
    bool active();

    struct Region
    {
        int left, top, right, bottom;
    };

    int bands(const Region& box, Region* out);
    struct Span { int left, right, endY; };
    Span span(int x, int y, int left, int right);
    // Input coordinates are relative to the center of the map background.
    bool reflective(int x, int y);
} // namespace IceSurface
