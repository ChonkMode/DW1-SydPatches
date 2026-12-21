#include "TerrainShadow.hpp"

#include "IceSurface.hpp"
#include "Math.hpp"

namespace TerrainShadow
{
    void shadeFloor(Strip& strip, int l, int r, int y)
    {
        int width = r - l;
        if (IceSurface::emissive(CURRENT_SCREEN)) {
            // Light from below softens the outline but leaves contact visible.
            strip.core = (strip.core * 3 + 2) >> 2;
            strip.rim = (strip.core * 3 + 4) >> 3;
            strip.edge += width >= 16;
            return;
        }
        if (!IceSurface::mansion(CURRENT_SCREEN)) return;

        // Blend by the fraction of this clipped scanline lying on fabric.
        // The same actor can straddle stone or wood and the edge of a rug.
        int fabric = 0;
        auto* rows = IceSurface::carpetRows;
        int row = y + MAP_HEIGHT * 64;
        if (rows && row >= 0 && row < MAP_HEIGHT * 128) {
            auto* band = rows + 2 * (row >> 2);
            int dx = MAP_WIDTH * 64;
            int overlap = min(r, band[1] * 4 - dx) - max(l, band[0] * 4 - dx);
            if (overlap > 0) fabric = overlap == width ? 16 : overlap * 16 / width;
        }
        strip.core = (strip.core * (56 - ((fabric * 5) >> 2)) + 32) >> 6;
        strip.rim = (strip.core * (40 - fabric) + 32) >> 6;
        strip.edge += (fabric >= 6 && width >= 16) + (fabric >= 12 && width >= 24);
    }
}
