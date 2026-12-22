#include "TerrainShadow.hpp"

#include "IceSurface.hpp"
#include "Math.hpp"

namespace IceSurface
{
    // A dry record stores first Y, height, payload size and paired
    // fixed-point left/right edges. Index every fourth row so the
    // 256 slots cover up to 1024 pixel rows.
    bool indexDry(const uint8_t* data, int length, uint16_t* index)
    {
        if (data[2] != 1 || data[3] || (length & 3)) return false;
        int y = 0;
        for (int p = 4; p < length; p += 4 + data[p+3]) {
            int end = y + data[p+2];
            uint16_t start;
            __builtin_memcpy(&start, __builtin_assume_aligned(data + p, 4), sizeof(start));
            if (start != y || end <= y || end > 1024 ||
                (data[p+3] & 7) || p+4+data[p+3] > length)
                return false;
            for (int row = (y+3) >> 2; 4*row < end; ++row) index[row] = p;
            y = end;
        }
        return y == 128 * MAP_HEIGHT;
    }
}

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
