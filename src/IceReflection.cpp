#pragma GCC optimize ("Os")
#include "IceReflection.hpp"

#include "Helper.hpp"
#include "IceSurface.hpp"
#include "Math.hpp"
#include "extern/libgs.hpp"

namespace
{
    // Keep the models ahead of the backdrop and the HUD behind it in OT order.
    // Resolve after all models and before the snow (30) and HUD (32).
    constexpr int backdrop = 128;
    constexpr int capture  = backdrop + 1;
    constexpr int last     = 0xFFF;

    int offsetX, offsetY;
    using IceReflection::collecting;
    bool glow;
    POLY_FT4* tiles[12];
    int count;

    struct Foot
    {
        int x, y, height;
        POLY_FT4* shadow;
        int16_t radius;
        uint8_t ice;
    };

    Foot actors[ENTITY_TABLE.table.size()];
    int actorCount;
    POLY_FT4* items[sizeof(DROPPED_ITEMS) / sizeof(*DROPPED_ITEMS)];
    int itemCount;

    // Defer translucent scenery until the background is present.
    POLY_FT4* overlays[48];
    int overlayCount;

    // One 64x48 16-bit scratch rectangle. The igloo's last foreground
    // sprite leaves only 48 columns. Other maps reserve different pages.
    int scratchX;
    constexpr int scratchY = 168;
    static_assert(64 * 48 * 2 == 6144);

    using IceSurface::Region;

    struct Mirror
    {
        Region bounds;
        int fade;
        int strength;
        int weight(int x, int y) const
        {
            auto& b = bounds;
            if (!fade) return (strength * (b.bottom - y)) / (b.bottom - b.top);
            int edge = min(min(x - b.left, b.right - x), fade);
            return (strength * (b.bottom - y) * edge) / ((b.bottom - b.top) * fade);
        }
    };

    // Assign each column shared by nearby silhouettes to one anchor.
    // For two feet almost directly above one another, give the nearer
    // figure priority and shorten the farther image at the next foot.
    Region clip(const Foot& f)
    {
        int radius = min(f.radius, CURRENT_SCREEN == 137 ? 24 : 32);
        int l = max(f.x - radius, -offsetX), r = min(f.x + radius, 320 - offsetX);
        int y = f.y + offsetY;
        int rows = min(f.height, min(y, 240 - y));
        for (int i = 0; i < actorCount; ++i) {
            auto& other = actors[i];
            if (&other == &f || IceSurface::magnitude(f.y - other.y) >= max(other.height, rows)) continue;
            if (IceSurface::magnitude(other.x - f.x) < 10) {
                if (f.y < other.y || (other.y == f.y && &f < &other))
                    rows = min(rows, other.y - f.y);
                continue;
            }
            int split = (f.x + other.x) >> 1;
            if (f.x < other.x) r = min(r, split);
            else l = max(l, split);
        }
        return {l, f.y, r, f.y + rows};
    }

    uint32_t pair(int x, int y)
    {
        return static_cast<uint16_t>(x) | (static_cast<uint32_t>(y) << 16);
    }

    // Allocate ordinary linked packets from this frame's work base. Insertion
    // is LIFO within a depth, so build each stage in reverse GPU execution order.
    uint32_t* packet(int depth, int words)
    {
        auto* p = static_cast<uint32_t*>(libgs_GsGetWorkBase());
        *p      = words << 24;
        libgpu_AddPrim(ACTIVE_ORDERING_TABLE->origin + depth, p);
        libgs_GsSetWorkBase(p + words + 1);
        return p + 1;
    }

    void mask(int depth, int mode)
    {
        *packet(depth, 1) = 0xE6000000u | mode;
    }

    void copy(const Region& s)
    {
        auto* p = packet(capture, 4);
        p[0]    = 0x80000000;
        p[1]    = pair(s.left + offsetX,
                       (1 - ACTIVE_FRAMEBUFFER) * 240 + offsetY + 2 * s.top - s.bottom);
        p[2]    = pair(scratchX, scratchY);
        p[3]    = pair(s.right - s.left, s.bottom - s.top);
    }

    // GT4 modulation has unity at 128. Lay down (1-a)*ice, then add
    // a*figure with ABR 1. The full map subsequently fills all zero texels.
    void draw(const Mirror& mirror, const Region& s, const POLY_FT4* tile)
    {
        int l = s.left, t = s.top, r = s.right, b = s.bottom;
        int u = (scratchX & 63) + l - mirror.bounds.left;
        int v = scratchY + mirror.bounds.bottom - t - 1;
        int lastV = scratchY + mirror.bounds.bottom - b - 1;
        int clut = 0, page = 0x120 | (scratchX / 64);
        if (tile) {
            l = max(l, tile->x0);
            r = min(r, tile->x3);
            t = max(t, tile->y0);
            b = min(b, tile->y3);
            u     = tile->u0 + l - tile->x0;
            // Lower map tiles end at 255. A literal 256 wraps to row zero.
            int span = tile->v3 - tile->v0;
            v        = tile->v0 + (((t - tile->y0) * span + 64) >> 7);
            lastV    = tile->v0 + (((b - tile->y0) * span + 64) >> 7);
            clut  = tile->clut;
            page  = tile->tpage;
        }
        auto tint = [&](int x, int y) {
            int a = mirror.weight(x, y);
            return (tile ? 128 - a : a) * 0x010101;
        };
        auto* p = packet(capture, 12);
        p[0]    = (tile ? 0x3C000000 : 0x3E000000) | tint(l, t);
        p[1]    = pair(l, t);
        p[2]    = pair(u | (v << 8), clut);
        p[3]    = tint(r, t);
        p[4]    = pair(r, t);
        p[5]    = pair((u + r - l) | (v << 8), page);
        p[6]    = tint(l, b);
        p[7]    = pair(l, b);
        p[8]    = u | (lastV << 8);
        p[9]    = tint(r, b);
        p[10]   = pair(r, b);
        p[11]   = (u + r - l) | (lastV << 8);
    }

    bool reflect(const Foot& f)
    {
        Region box = clip(f);
        // Two anchors at exactly the same point share one image. Avoid
        // inserting the hidden actor's blob over the surviving image.
        if (box.left >= box.right || box.top >= box.bottom) return true;
        Region rows[14];
        auto n = bands(box, rows);
        if (!n) return false;
        int fade = min(f.radius >= 28 ? 10 : 4, (box.right - box.left) / 2);
        // Crowded Sanctuary scenes can exhaust the three-refresh budget.
        // Small silhouettes still get the vertical fade in a single column.
        // Adjacent strips of the lake share one continuous vertical fade.
        if (!f.shadow || (actorCount >= 4 && f.radius < 28)) fade = 0;
        // Feet on shore still cast a blob on land. Only the part reaching
        // the water receives the normal full-strength reflection.
        Mirror m{box, fade, f.ice ? (f.ice - 32) * 2 : 64};
        // Three lateral bands. Each can intersect at most four tiles.
        auto* end = GS_WORK_BASES[ACTIVE_FRAMEBUFFER] + sizeof(GS_WORK_BASES[0]);
        if (glow) end -= sizeof(tiles) / sizeof(*tiles) * sizeof(POLY_FT4) + 20;
        constexpr int packetBytes = 13 * sizeof(uint32_t);
        if (libgs_GsGetWorkBase() > end - (n * 3 * 5 * packetBytes + 256)) return false;
        int edges[] = {box.left, box.left + fade, box.right - fade, box.right};
        // LIFO: all source pixels copied and cache invalidated before any
        // ground writes. Both passes use identical clipped geometry.
        for (int pass = 0; pass < 2; ++pass) {
            for (int i = 0; i < n; ++i) {
                for (int j = 0; j < 3; ++j) {
                    Region q = rows[i];
                    q.left = max(q.left, edges[j]);
                    q.right = min(q.right, edges[j+1]);
                    if (q.left >= q.right) continue;
                    if (!pass) draw(m, q, nullptr);
                    else {
                        for (int k = 0; k < count; ++k) {
                            const auto* tile = tiles[k];
                            if (q.left < tile->x3 && q.right > tile->x0 &&
                                q.top < tile->y3 && q.bottom > tile->y0)
                                draw(m, q, tile);
                        }
                    }
                }
            }
            // The lake strip has already hidden the submerged geometry.
            // Only there, let the water pass replace those masked pixels.
            bool waterCover = !f.shadow && f.x >= -128 && f.x < 0;
            mask(capture, pass ? (waterCover ? 0 : 2) : 3);
        }
        *packet(capture, 1) = 0x01000000;
        copy(box);
        mask(capture, 0);
        return true;
    }
} // namespace

namespace IceReflection
{
    bool collecting;
    static_assert(stoneY + stoneRows == scratchY + 48);

    void begin()
    {
        reflected  = false;
        collecting = onIceMap() && GAME_STATE <= 3 && !(POLLED_INPUT & InputButtons::BUTTON_L2);
        if (!collecting) return;
        offsetX = GAME_STATE ? DRAWING_OFFSET_X : DRAWING_OFFSET_X_COPY;
        offsetY = GAME_STATE ? DRAWING_OFFSET_Y : DRAWING_OFFSET_Y_COPY;
        scratchX = CURRENT_SCREEN == 137 ? 720 : CURRENT_SCREEN == 160 ? 576 : CURRENT_SCREEN == 8 ? 448 :
                   (CURRENT_SCREEN == 5 || CURRENT_SCREEN == 6) ? 704 : 640;
        glow = false;
        lineCast = false;
        count = actorCount = itemCount = overlayCount = 0;
    }

    void tile(POLY_FT4* prim)
    {
        if (collecting && count < 12)
            tiles[count++] = prim;
        else
            libgpu_AddPrim(ACTIVE_ORDERING_TABLE->origin + last, prim);
    }

    int spriteDepth(int depth)
    {
        // Translucent status bubbles need the map behind them. Keep the
        // original projection distance and change only their draw order.
        return collecting ? min(depth, backdrop - 4) : depth;
    }

    void overlay(POLY_FT4* prim, int depth)
    {
        if (collecting && !IceSurface::fishing(CURRENT_SCREEN) && depth >= backdrop && overlayCount < 48 &&
            (CURRENT_SCREEN == 133 || (prim->code & 2))) {
            // The GPU ignores the upper halfword following UV2. Keep the
            // original OT bucket there until the fallback decision.
            prim->pad1 = depth;
            overlays[overlayCount++] = prim;
        }
        else
            libgpu_AddPrim(ACTIVE_ORDERING_TABLE->origin + depth, prim);
    }

    void shadow(Entity* entity, POLY_FT4* prim)
    {
        if (collecting && entity && actorCount < static_cast<int>(ENTITY_TABLE.table.size())) {
            auto& loc = entity->posData->location;
            int x = (prim->x0 + prim->x3) >> 1;
            int y = (prim->y0 + prim->y3) >> 1;
            glow = trackGlow(glow, entity->type, x, y);
            int height = getDigimonData(entity->type)->height;
            auto top = getMapPosition(loc.x, loc.y - height, loc.z);
            int rows = min(48, (2 * (y - top.screenY) + 2) / 3);
            if (CURRENT_SCREEN == 136) rows = min(rows, stoneY - scratchY);
            if (CURRENT_SCREEN == 133) {
                if (entity == &TAMER_ENTITY) rows = 19;
                if (entity->type == DigimonType::AGUMON) rows = 16;
                if (entity->type == DigimonType::PHOENIXMON) rows = 29;
            }
            // On the beach the shadow center is five pixels above the soles.
            // Sort and test the surface at the same point used for capture.
            if (CURRENT_SCREEN == 8 && entity == &TAMER_ENTITY) y += 5;
            // Insert ascending. LIFO execution starts at the lowest foot: all
            // its writes are below the rows any later actor will copy.
            int i = actorCount++;
#pragma GCC unroll 1
            while (i && actors[i - 1].y > y) {
                actors[i] = actors[i - 1];
                --i;
            }
            int ice = IceSurface::coverage(CURRENT_SCREEN, x + MAP_WIDTH * 64, y + MAP_HEIGHT * 64);
            int radius = min(32, max(18, rows + 6));
            actors[i] = {x, y, rows, prim, static_cast<int16_t>(radius), static_cast<uint8_t>(ice)};
        }
        else if (collecting && !entity && itemCount < 10)
            items[itemCount++] = prim;
        else
            libgpu_AddPrim(ACTIVE_ORDERING_TABLE->origin + 0xFFD, prim);
    }

    void finish()
    {
        if (!collecting) return;
        collecting = false;
        // Each reflection separately checks packet headroom.
        auto* end = GS_WORK_BASES[ACTIVE_FRAMEBUFFER] + sizeof(GS_WORK_BASES[0]);
        // A glowing model needs an extra set of up to twelve background tiles.
        if (glow) end -= sizeof(tiles) / sizeof(*tiles) * sizeof(POLY_FT4) + 20;
        // No one has a ground shadow once the player boards Seadramon.
        auto* npc = ENTITY_TABLE.npc1;
        bool summon = CURRENT_SCREEN == 6 && npc && npc->type == DigimonType::NPC_SEADRAMON &&
                      npc->isOnScreen && LOCAL_MAP_OBJECT_INSTANCE[38].flag != 1;
        bool use = count && (actorCount || summon) && libgs_GsGetWorkBase() <= end - 256;
        auto* ot = ACTIVE_ORDERING_TABLE->origin;
        bool lake = IceSurface::fishing(CURRENT_SCREEN);
        if (use && (GAME_STATE || lake)) use = prepareBattle(ot, glow);
        for (int i = 0; i < count; ++i)
            libgpu_AddPrim(ot + (use ? backdrop : last), tiles[i]);
        for (int i = 0; i < overlayCount; ++i) {
            int depth = CURRENT_SCREEN == 133 ? backdrop - 3 : backdrop - 1;
            libgpu_AddPrim(ot + (use ? depth : overlays[i]->pad1), overlays[i]);
        }
        for (int i = 0; i < itemCount; ++i)
            libgpu_AddPrim(ot + (use ? backdrop - 1 : 0xFFD), items[i]);

        if (use) {
            mask(backdrop - 2, 0);
            mask(capture, 2); // Fill the remaining holes with the map.
        }
        // Track the enabled pass even on snow so the timing counter
        // remains continuous throughout a crossing.
        reflected = use;
        for (int i = 0; i < actorCount; ++i) {
            const auto& foot = actors[i];
            auto* blob = foot.shadow;
            if (use) {
                bool shore = lake || CURRENT_SCREEN == 5 || CURRENT_SCREEN == 11 || CURRENT_SCREEN == 12;
                if (shore && !foot.ice) reflect(foot);
                if (foot.ice > 32 && reflect(foot)) continue;
                if (foot.ice == 32) continue;
                // The stock blob subtracts its modulated texture (ABR 2).
                // Keep its dimensions and fade to zero before adding ice.
                if (foot.ice < 32)
                    blob->r0 = blob->g0 = blob->b0 = (48 * (32 - foot.ice)) >> 5;
            }
            libgpu_AddPrim(ot + (use ? backdrop - 1 : 0xFFD), blob);
        }
        if (use) {
            // MAYO06 object 38 covers the submerged part of the summoned
            // NPC. Its top edge stays at the waterline as the camera pans.
            // The root moves underwater, off the walkable shadow grid.
            // Its waterline is below both riders. Queue it last so LIFO
            // copies the body before the boarding player paints the lake.
            if (summon) {
                // Cover the 128x48 strip in two scratch copies. Animation 30
                // turns broadside for boarding and extends past both ends.
                int extra = npc->animId == 30 ? 64 : 0;
                for (int x = -96 - extra; x < extra; x += 64)
                    reflect({x, 32, 48, nullptr, 32, 64});
            }
            mask(last, 1);
            if (glow) lightBackdrop(ot, tiles, count);
        }
    }
} // namespace IceReflection
