#include "TerrainShadow.hpp"

#include "IceSurface.hpp"
#include "Math.hpp"

namespace TerrainShadow
{
    static constexpr bool compactSpecies(int id)
    {
        auto type = static_cast<DigimonType>(id);
        using enum DigimonType;
        return type == BOTAMON || type == KOROMON || type == PUNIMON || type == TSUNOMON ||
               type == POYOMON || type == TOKOMON || type == YURAMON || type == TANEMON ||
               type == NUMEMON || type == NPC_NUMEMON || type == GEREMON ||
               type == BAKEMON || type == NPC_BAKEMON || type == SOULMON || type == DEMIMERAMON;
    }

    bool simple(DigimonType type)
    {
        static constexpr IdSet compact(compactSpecies);
        return compact.contains(static_cast<unsigned>(type));
    }

    // The two sides of the ground quad already project a diameter along
    // world X and Z. Reuse them for both camera foreshortening and skew.
    static int extent(int a, int b)
    {
        a = abs(a);
        b = abs(b);
        return (max(a, b) * 2 + min(a, b)) * 7 >> 5;
    }

    Contact footprint(const POLY_FT4& anchor)
    {
        int xx = anchor.x1 - anchor.x0, xz = anchor.x2 - anchor.x0;
        int yx = anchor.y1 - anchor.y0, yz = anchor.y2 - anchor.y0;
        int w = max(5, min(18, extent(xx, xz)));
        // Spread compact contacts laterally to approximate the lost limbs.
        // At level four restore most of the vertical reach before
        // swapping the compact contact for the full-size ellipse.
        bool compact = light.detail <= 3;
        if (compact) w += 3;
        else if (light.detail == 4) w = min(18, w + 3);
        int cap = compact ? 4 : light.detail == 4 ? 9 : 10;
        int h = max(3, min(cap, extent(yx, yz)));
        // Never move the center more than half a radius from the feet.
        int dx = (xx * light.x + xz * light.z + 512) >> 10;
        int dy = (yx * light.x + yz * light.z + 512) >> 10;
        return {max(-w / 2, min(w / 2, dx)), max(-h / 2, min(h / 2, dy)), w, h};
    }

    void Silhouette::contact(const POLY_FT4& anchor, int x, int opacity, bool companion)
    {
        auto c = footprint(anchor);
        // As the NPC returns and the tamer regains limb sweeps, narrow
        // contacts can look too faint and wide ones too dark. Adjust
        // only this last recovery draw, scaling by 76/64 to 58/64.
        // Preserve faint contacts with only one five-bit tone step.
        if (companion && light.detail == 5 && light.visible == 3 && opacity >= 16)
            opacity = (opacity * min(76, 112 - 3 * c.w)) >> 6;
        cover(x + c.dx, half + c.dy, c.w, c.h, opacity);
    }

    Floor contactBand(int x, int center, int height)
    {
        int mid = center + MAP_HEIGHT * 64;
        int dx = MAP_WIDTH * 64;
        if (mid >= height && mid + height <= MAP_HEIGHT * 128) {
            auto band = IceSurface::commonFloor(x + dx, mid - height, mid + height);
            if (band.endY == mid + height)
                return {static_cast<int16_t>(band.left - dx), static_cast<int16_t>(band.right - dx)};
        }
        return {};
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
        for (int i = first; i < end; ++i) {
            auto band = IceSurface::drySpan(anchor + dx, y + i);
            floor[i].left = band.left - dx;
            floor[i].right = band.right - dx;
        }
    }
}
