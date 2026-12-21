#pragma once

// Coordinates are pixels on the full, unscrolled background. The same
// distance field places the snow in the private build and shades each foot.
namespace IceSurface
{
    constexpr int nearest(int a, int b) { return a < b ? a : b; }
    constexpr int magnitude(int a) { return a < 0 ? -a : a; }

    // Octagonal approximation in map pixels. Negative inside the drift.
    constexpr int mound(int x, int y, int radius)
    {
        x = magnitude(x);
        y = magnitude(y);
        return x + y - (nearest(x, y) * 5 >> 3) - radius;
    }

    constexpr int snow(int map, int x, int y)
    {
        if (map == 133) {
            int v = (y - 148) * 3 / 2;
            // Follow the northwest edge so the drift stays on this floe.
            int bank = nearest(mound(x - 418, v + 9, 53),
                               nearest(mound(x - 448, v + 7, 30), mound(x - 393, v - 24, 32)));
            return bank > 529 - x - y ? bank : 529 - x - y;
        }
        int bank = nearest(mound(x - 194, y - 87, 57),
                           nearest(mound(x - 226, y - 80, 37), mound(x - 156, y - 119, 37)));
        return bank > 249 - x - y ? bank : 249 - x - y;
    }

    constexpr bool fishing(int id) { return id == 6 || id == 8; }

    constexpr bool supported(int id)
    {
        return fishing(id) || id == 5 || id == 11 || id == 12 || id == 92 || id == 94 || (id >= 97 && id <= 104) ||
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
    int coverage(int map, int x, int y);
} // namespace IceSurface
