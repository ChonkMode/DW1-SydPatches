#include "TerrainShadow.hpp"

#include "IceSurface.hpp"
#include "Math.hpp"

namespace TerrainShadow
{
    void clipFloor(Floor* floor, int top, int anchor, const Silhouette& shadow)
    {
        if (IceSurface::floorLoaded != CURRENT_SCREEN) return;
        // Include every intervening row back to the feet, even when
        // the visible cast lies entirely on one side of the anchor.
        int dx = MAP_WIDTH * 64;
        int y = top + MAP_HEIGHT * 64;
        int first = max(-y, min(half, shadow.begin >> 1));
        int end = min(MAP_HEIGHT * 128 - y, max(half + 1, shadow.end >> 1));
        const auto& atlas = IceSurface::FLOOR_ATLAS;
        for (int i = first; i < end; ++i) {
            auto* run = atlas.data + atlas.index[(y + i) >> 2];
            auto band = IceSurface::drySpan(run, anchor + dx, y + i, 0, dx * 2);
            floor[i].left = band.left - dx;
            floor[i].right = band.right - dx;
        }
    }
}
