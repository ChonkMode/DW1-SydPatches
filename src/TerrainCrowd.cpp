#include "TerrainShadow.hpp"

#include "IceSurface.hpp"
#include "Math.hpp"

namespace TerrainShadow
{
    // Reflections and field entry can leave under 1 ms for both shadows.
    // Clip to a common strip across all rows before touching the GPU list.
    // Where that would lose a foot, fall back to the usual scanline path.
    bool GroundBand::emit(void* bucket, uint32_t* base, int opacity) const
    {
        if (IceSurface::floorLoaded != CURRENT_SCREEN) return false;
        int dx = MAP_WIDTH * 64;
        int l = x + offset - radius + dx, r = l + radius * 2;
        auto& atlas = IceSurface::FLOOR_ATLAS;
        // At most 11 rows (-6 through +4) for a four-pixel half-height.
        constexpr int rows = 11;
        int bottom = y + MAP_HEIGHT * 64 + 5;
        if (bottom > MAP_HEIGHT * 128 || bottom < rows) return false;
        auto common = IceSurface::commonFloor(x + dx, bottom - rows, bottom);
        l = max(l, common.left);
        r = min(r, common.right);
        for (int row = common.endY; row < bottom; ++row) {
            auto run = atlas.data + atlas.index[row >> 2];
            auto band = IceSurface::drySpan(run, x + dx, row, 0, dx * 2);
            l = max(l, band.left);
            r = min(r, band.right);
        }
        if (l > x + dx || r <= x + dx || r - l < 8) return false;

        // Keep the widest band at the feet. Stagger the two narrower
        // bands to cover three more rows without adding GPU commands.
        auto* out = base + 1;
        *out++ = 0xE1000040;
        int width = r - l;
        int inset = width >> 3;
        for (int i = 0; i < 3; ++i) {
            int h = 2 + i;
            // One extra five-bit step on the widest strip keeps the
            // grounded part visible as the bands spread out.
            int tone = max(1, (opacity + 11) / 24) + (i == 0);
            *out++ = 0x62000000 | tone * 0x080808;
            int shift = i == 0 ? 0 : i == 1 ? 2 : -2;
            *out++ = static_cast<uint16_t>(l - dx) | (static_cast<uint32_t>(y + shift - h) << 16);
            *out++ = width | (h << 17);
            l += inset;
            width -= 2 * inset;
        }
        *out++ = 0xE10000DD;
        *base = 11u << 24;
        libgpu_AddPrim(bucket, base);
        libgs_GsSetWorkBase(out);
        return true;
    }
}
