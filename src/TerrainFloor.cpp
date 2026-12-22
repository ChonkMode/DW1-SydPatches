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
        int h = max(3, min(10, extent(yx, yz)));
        // Never move the center more than half a radius from the feet.
        int dx = (xx * light.x + xz * light.z + 512) >> 10;
        int dy = (yx * light.x + yz * light.z + 512) >> 10;
        return {max(-w / 2, min(w / 2, dx)), max(-h / 2, min(h / 2, dy)), w, h};
    }

    void Silhouette::contact(const POLY_FT4& anchor, int opacity)
    {
        auto c = footprint(anchor);
        cover(c.dx, half + c.dy, c.w, c.h, opacity);
    }

    void measureModel(Part* parts, Entity& entity, bool partner, int count)
    {
        for (int i = 0; i < count; ++i) {
            auto& center = parts[i].center;
            center = {};
            auto* mesh = entity.posData[i].obj.tmd;
            if (!mesh || !mesh->n_vert) continue;
            measurePart(*mesh, center, partner);
        }
    }

    bool clipFloor(Floor* floor, int top, int anchor, const Silhouette& shadow)
    {
        // Include every intervening row back to the feet, even when
        // the visible cast lies entirely on one side of the anchor.
        int dx = MAP_WIDTH * 64;
        int y = top + MAP_HEIGHT * 64;
        int first = max(-y, min(half, shadow.begin >> 1));
        int end = min(MAP_HEIGHT * 128 - y, max(half + 1, shadow.end >> 1));
        // On an open platform the same interval covers every occupied
        // pixel. Prove it from the linear edges before decoding per row.
        if (IceSurface::floorLoaded == CURRENT_SCREEN &&
            first <= min(half, shadow.begin >> 1) && end >= max(half + 1, shadow.end >> 1)) {
            auto band = IceSurface::commonFloor(anchor + dx, y + first, y + end);
            if (band.endY == y + end) {
                int l = band.left - dx - anchor, r = band.right - dx - anchor;
                int i = shadow.begin;
                for (; i < shadow.end; ++i) {
                    if (shadow.spans[i].left < l || shadow.spans[i].right > r) break;
                }
                if (i == shadow.end) return false;
            }
        }
        for (int i = 0; i < 2 * half; ++i) floor[i] = {1024, -1024};
        if (IceSurface::floorLoaded != CURRENT_SCREEN) return true;
        for (int i = first; i < end; ++i) {
            auto band = IceSurface::drySpan(anchor + dx, y + i);
            floor[i].left = band.left - dx;
            floor[i].right = band.right - dx;
        }
        return true;
    }
}
