#include "TerrainShadow.hpp"

#include "IceSurface.hpp"
#include "Math.hpp"

namespace TerrainShadow
{
    bool simple(DigimonType type)
    {
        using enum DigimonType;
        return type == BOTAMON || type == KOROMON || type == PUNIMON || type == TSUNOMON ||
               type == POYOMON || type == TOKOMON || type == YURAMON || type == TANEMON ||
               type == NUMEMON || type == NPC_NUMEMON || type == GEREMON ||
               type == BAKEMON || type == NPC_BAKEMON || type == SOULMON || type == DEMIMERAMON;
    }

    // The two sides of the ground quad already project a diameter along
    // world X and Z. Reuse them for both camera foreshortening and skew.
    static int extent(int a, int b)
    {
        a = abs(a);
        b = abs(b);
        return (max(a, b) * 2 + min(a, b)) * 7 >> 5;
    }

    int groundPitch()
    {
        auto& view = libgs_REFERENCE_MATRIX;
        int x = abs(view.m10), z = abs(view.m12);
        return max(x, z) + (min(x, z) >> 1);
    }

    Contact footprint(const POLY_FT4& anchor)
    {
        int xx = anchor.x1 - anchor.x0, xz = anchor.x2 - anchor.x0;
        int yx = anchor.y1 - anchor.y0, yz = anchor.y2 - anchor.y0;
        int w = max(5, min(18, extent(xx, xz)));
        // Spread compact contacts laterally to approximate the lost limbs.
        // Keep the intermediate pose's footprint close to that size.
        bool compact = light.detail < 3;
        if (compact) w += 3;
        int cap = compact ? 4 : light.detail < 5 ? 6 : 10;
        int h = max(3, min(cap, extent(yx, yz)));
        // Never move the center more than half a radius from the feet.
        int dx = (xx * light.x + xz * light.z + 512) >> 10;
        int dy = (yx * light.x + yz * light.z + 512) >> 10;
        return {max(-w / 2, min(w / 2, dx)), max(-h / 2, min(h / 2, dy)), w, h};
    }

    void Silhouette::contact(const POLY_FT4& anchor, int x, int opacity)
    {
        auto c = footprint(anchor);
        cover(x + c.dx, half + c.dy, c.w, c.h, opacity);
    }

    bool crowd(const POLY_FT4& anchor, void* bucket, uint32_t* base, int opacity)
    {
        auto c = footprint(anchor);
        int x = (anchor.x0 + anchor.x3) >> 1;
        // Keep the widest band across the foot row.
        int y = ((anchor.y0 + anchor.y3) >> 1) + (c.dy >> 1);
        return GroundBand{x, y, c.dx, c.w}.emit(bucket, base, opacity);
    }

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
