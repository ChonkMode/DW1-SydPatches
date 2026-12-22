#include "TerrainShadow.hpp"

#include "Helper.hpp"
#include "IceSurface.hpp"
#include "Math.hpp"

namespace TerrainShadow
{
    namespace
    {
        bool open(int x, int z) { return !(getTile(x, z) & 0x80); }

        bool column(int x, int top, int bottom)
        {
            for (int z = top; z <= bottom; ++z)
                if (!open(x, z)) return false;
            return true;
        }

        bool row(int z, int left, int right)
        {
            for (int x = left; x <= right; ++x)
                if (!open(x, z)) return false;
            return true;
        }

        // Scan the projected boundary at pixel centers. A convex quadrilateral
        // has at most two crossings per line. Preserve half-open X intervals.
        void edge(Floor* floor, int top, MapPos a, MapPos b)
        {
            if (a.screenY > b.screenY) {
                auto tmp = a;
                a = b;
                b = tmp;
            }
            int first = max(0, a.screenY - top);
            int end = min(2 * half, b.screenY - top);
            if (first >= end) return;
            int step = ((b.screenX - a.screenX) * 256) / (b.screenY - a.screenY);
            int u = a.screenX * 256 + (top + first - a.screenY) * step + step / 2;
            for (int i = first; i < end; ++i, u += step) {
                int x = (u + 128) >> 8;
                floor[i].left = min(floor[i].left, x);
                floor[i].right = max(floor[i].right, x);
            }
        }
    }

    void clipFloor(Floor* floor, const Vector& loc, int top, int anchor, const Silhouette& shadow)
    {
        // Where the grid and the visible bridge disagree, intersect only
        // with the continuous interval nearest the current set of feet.
        if (IceSurface::interior() == IceSurface::Material::Dry) {
            int dx = MAP_WIDTH * 64;
            // Include every intervening row back to the feet, even when
            // the visible cast lies entirely on one side of the anchor.
            int first = min(half, shadow.begin >> 1);
            int end = max(half + 1, shadow.end >> 1);
            int y = top + MAP_HEIGHT * 64;
            for (int i = first; i < end; ++i) {
                auto band = IceSurface::span(anchor + dx, y + i, 0, dx * 2);
                floor[i].left = band.left - dx;
                floor[i].right = band.right - dx;
            }
            return;
        }

        // Grow only through complete walkable strips. This may trim at a
        // corner, but can never reach a disconnected ledge across a gap.
        int cx = getTileX(loc.x), cz = getTileZ(loc.z);
        if (!open(cx, cz)) return;
        int l = cx, r = cx, t = cz, b = cz;
        for (int i = 1; i <= 4; ++i) {
            if (l == cx - i + 1 && column(l - 1, t, b)) --l;
            if (r == cx + i - 1 && column(r + 1, t, b)) ++r;
            if (t == cz - i + 1 && row(t - 1, l, r)) --t;
            if (b == cz + i - 1 && row(b + 1, l, r)) ++b;
        }
        int x0 = convertTileToPosX(l) - 50, x1 = convertTileToPosX(r) + 50;
        int z0 = convertTileToPosZ(t) + 50, z1 = convertTileToPosZ(b) - 50;
        auto a = getMapPosition(x0, loc.y, z0);
        auto c = getMapPosition(x1, loc.y, z1);
        auto p = getMapPosition(x0, loc.y, z1);
        auto q = getMapPosition(x1, loc.y, z0);
        edge(floor, top, a, p);
        edge(floor, top, p, c);
        edge(floor, top, c, q);
        edge(floor, top, q, a);
    }
}
