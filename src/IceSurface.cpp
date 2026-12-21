#include "IceSurface.hpp"

namespace IceSurface
{
    // Project onto the rug's two oblique axes. The shorter fade here
    // keeps the neighboring ice reflective right up to the indoor floor.
    static int rug(int x, int y, int width, int depth)
    {
        int u = magnitude(7 * x - 4 * y) - width * 8;
        int v = magnitude(4 * x + 7 * y) - depth * 8;
        return (u > v ? u : v) >> 1;
    }

    int coverage(int map, int x, int y)
    {
        int edge = snow(map, x, y);
        if (map == 133) {
            edge = nearest(edge, rug(x - 442, y - 360, 32, 39));
            edge = nearest(edge, rug(x - 750, y - 361, 40, 29));
        }
        int amount = 32 + (edge * 5 >> 2);
        return amount < 0 ? 0 : amount > 64 ? 64 : amount;
    }
} // namespace IceSurface
