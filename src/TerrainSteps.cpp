#include "TerrainShadow.hpp"

#include "IceSurface.hpp"
#include "Math.hpp"

namespace TerrainShadow
{
    bool crowd(const POLY_FT4& anchor, void* bucket, uint32_t* base, int opacity, bool tamer)
    {
        if (IceSurface::floorLoaded != CURRENT_SCREEN) return false;
        int x = (anchor.x0 + anchor.x3) >> 1;
        int y = (anchor.y0 + anchor.y3) >> 1;
        auto c = footprint(anchor);
        int dx = tamer ? max(-6, min(6, 2 * c.dx)) : 0;
        // Rounded anchor coordinates can alternate by a pixel while
        // walking. Keep a consistent rise and tone for each direction.
        int dy = tamer ? (c.dy < 0 ? -6 : c.dy > 0 ? 6 : 0) : 5;
        int center = y + (tamer ? dy : c.dy);
        int h = tamer ? 4 + abs(dy) : 7;
        int mid = center + MAP_HEIGHT * 64;
        int origin = MAP_WIDTH * 64;
        if (mid >= h && mid + h <= MAP_HEIGHT * 128) {
            auto band = IceSurface::commonFloor(x + origin, mid - h, mid + h);
            int l = band.left - origin, r = band.right - origin;
            if (band.endY == mid + h && r - l >= 8) {
                // Anchor the tamer's first strip at the feet. Limit the
                // remaining steps to this platform, with at least two
                // shared pixels between consecutive strips.
                dx = max(-((x - l) >> 1), min((r - 1 - x) >> 1, dx));
                int midX = x + (tamer ? dx : c.dx);
                int radius = tamer ? max(8, min(9, c.w >> 1)) : min(18, c.w);
                Steps{midX, center, dx, dy, radius, l, r, tamer}.emit(bucket, base, opacity);
                return true;
            }
        }
        // Retain the original, smaller contact at tight edges.
        return GroundBand{x, y + (c.dy >> 1), c.dx, c.w}.emit(bucket, base, opacity);
    }
}
