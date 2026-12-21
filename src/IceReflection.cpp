#include "IceReflection.hpp"

#include "Helper.hpp"
#include "IceSurface.hpp"
#include "Math.hpp"
#include "Timestamp.hpp"
#include "extern/libetc.hpp"
#include "extern/libgs.hpp"

namespace
{
    // Both field cameras leave a gap between the observed models and HUD.
    // Resolve after all models and before the snow (30) and HUD (32).
    constexpr int backdrop = 128;
    constexpr int capture  = backdrop + 1;
    constexpr int last     = 0xFFF;

    bool collecting;
    bool reflected;
    POLY_FT4* tiles[12];
    int count;

    struct Foot
    {
        int x, y, height;
        POLY_FT4* shadow;
        bool player;
        uint8_t ice;
    };

    Foot actors[ENTITY_TABLE.table.size()];
    int actorCount;
    POLY_FT4* items[sizeof(DROPPED_ITEMS) / sizeof(*DROPPED_ITEMS)];
    int itemCount;

    // FRZL14 has two igloo fronts. FRZL16 has eleven water sprites.
    struct Overlay
    {
        POLY_FT4* prim;
        int depth;
    };

    Overlay overlays[11];
    int overlayCount;

    // A strip is half-open in packet coordinates. Both framebuffer axes include
    // the scrolling draw offset when used in a VRAM move.
    struct Strip
    {
        int left, top, right, bottom;
        int u, v;
        const Foot& foot;

        bool visible() const
        {
            if (left >= right || top >= bottom) return false;
            // The near band tapers to the far band's 56-pixel width.
            return v != 83 || (left < foot.x + 28 && right > foot.x - 28);
        }

        int weight(int y) const { return ((foot.ice - 32) * 2 * (foot.y + foot.height - y)) / foot.height; }
    };

    constexpr int pageX = 640;
    static_assert(2 * (48 * 19 + 96 * 12 + 56 * 18) == 6144);

    Strip clip(const Foot& f, int u, int v, int width, int first, int rows)
    {
        int l = max(f.x - width / 2, -DRAWING_OFFSET_X_COPY);
        int r = min(f.x + width / 2, 320 - DRAWING_OFFSET_X_COPY);
        // The image has no per-entity ID. Split shared columns between feet
        // only where the vertical sampling regions can intersect.
        for (int i = 0; i < actorCount; ++i) {
            auto& other = actors[i];
            if (&other == &f || f.y - f.height >= other.y || other.y - other.height >= f.y) continue;
            int split = (f.x + other.x) >> 1;
            if (f.x < other.x || (f.x == other.x && &f < &other))
                r = min(r, split);
            else
                l = max(l, split);
        }
        int y   = f.y + DRAWING_OFFSET_Y_COPY;
        int end = min(min(f.height, first + rows), min(y, 240 - y));
        return {l, f.y + first, r, f.y + end, u, v, f};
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

    void copy(const Strip& s)
    {
        auto* p = packet(capture, 4);
        p[0]    = 0x80000000;
        p[1]    = pair(s.left + DRAWING_OFFSET_X_COPY,
                       (1 - ACTIVE_FRAMEBUFFER) * 240 + DRAWING_OFFSET_Y_COPY + 2 * s.foot.y - s.bottom);
        p[2]    = pair(pageX + s.u, s.v);
        p[3]    = pair(s.right - s.left, s.bottom - s.top);
    }

    // GT4 modulation has unity at 128. Lay down (1-a)*ice, then add
    // a*figure with ABR 1. The full map subsequently fills all zero texels.
    void draw(const Strip& s, const POLY_FT4* tile)
    {
        int l = s.left, t = s.top, r = s.right, b = s.bottom;
        int u = s.u, v = s.v + b - t - 1, lastV = s.v - 1;
        int clut = 0, page = 0x120 | (pageX / 64);
        if (tile) {
            l = max(l, tile->x0);
            r = min(r, tile->x3);
            t = max(t, tile->y0);
            b = min(b, tile->y3);
            if (l >= r || t >= b) return;
            u     = tile->u0 + l - tile->x0;
            // Lower map tiles end at 255. A literal 256 wraps to row zero.
            int span = tile->v3 - tile->v0;
            v        = tile->v0 + (((t - tile->y0) * span + 64) >> 7);
            lastV    = tile->v0 + (((b - tile->y0) * span + 64) >> 7);
            clut  = tile->clut;
            page  = tile->tpage;
        }
        int upper = s.weight(t), lower = s.weight(b);
        if (tile) {
            upper = 128 - upper;
            lower = 128 - lower;
        }
        // Narrow the near reflection to the far strip at the seam. Keep U
        // aligned one-to-one with screen X, including clipped screen edges.
        int bl = l, br = r;
        if (!tile && s.v == 83) {
            bl = max(l, s.foot.x - 28);
            br = min(r, s.foot.x + 28);
        }
        auto* p = packet(capture, 12);
        p[0]    = (tile ? 0x3C000000 : 0x3E000000) | (upper * 0x010101);
        p[1]    = pair(l, t);
        p[2]    = pair(u | (v << 8), clut);
        p[3]    = upper * 0x010101;
        p[4]    = pair(r, t);
        p[5]    = pair((u + r - l) | (v << 8), page);
        p[6]    = lower * 0x010101;
        p[7]    = pair(bl, b);
        p[8]    = (u + bl - l) | (lastV << 8);
        p[9]    = p[6];
        p[10]   = pair(br, b);
        p[11]   = (u + br - l) | (lastV << 8);
    }

    bool reflect(const Foot& f)
    {
        // One character owns the scratch area until its last quad has sampled it.
        // Keep the original narrow tamer crop on FRZL14.
        bool narrow = f.player && CURRENT_SCREEN == 133;
        // The closer FRZL16 camera can exceed 30 rows. Reuse the tamer
        // rectangle for the faint last 19 rows of those taller reflections.
        Strip strips[] = {clip(f, 0, 64, 48, narrow ? 0 : 30, 19),
                          clip(f, 0, 83, 96, 0, narrow ? 0 : 12),
                          clip(f, 48, 64, 56, 12, narrow ? 0 : 18)};
        if (!strips[0].visible() && !strips[1].visible() && !strips[2].visible()) return false;

        // Insertion is reversed. GPU order is copy, invalidate, dim, then add.
#pragma GCC unroll 1
        for (auto& s : strips)
            if (s.visible()) draw(s, nullptr);
        mask(capture, 3);
#pragma GCC unroll 1
        for (auto& s : strips)
            if (s.visible())
                for (int i = 0; i < count; ++i)
                    draw(s, tiles[i]);
        mask(capture, 2);
        *packet(capture, 1) = 0x01000000; // Invalidate cached texels after overwriting scratch.
#pragma GCC unroll 1
        for (auto& s : strips)
            if (s.visible()) copy(s);
        mask(capture, 0);
        return true;
    }
} // namespace

namespace IceReflection
{
    Stats stats;

    // The field loop already waits for DrawSync and VSync(3). Read the clock
    // around the normal wait without introducing another synchronization.
    void waitForFrame()
    {
        static uint32_t previousBlank, previousTime;
        const bool field = onIceMap() && GAME_STATE == 0;
        uint32_t ready = field ? getTimestamp() : 0;
        libetc_vsync(3);
        if (!field) {
            previousTime = 0;
            return;
        }
        uint32_t blank = libetc_vsync(-1);
        if (!previousTime || stats.enabled != reflected) {
            stats = {reflected, 0, 0, 0};
        }
        else {
            ++stats.intervals;
            if (blank - previousBlank > 3) ++stats.late;
            stats.busyUs = ready - previousTime;
        }
        previousBlank = blank;
        previousTime  = getTimestamp();
    }

    void begin()
    {
        reflected  = false;
        collecting = onIceMap() && GAME_STATE == 0 && !(POLLED_INPUT & InputButtons::BUTTON_L2);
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
        if (collecting && depth >= backdrop && overlayCount < 11)
            overlays[overlayCount++] = {prim, depth};
        else
            libgpu_AddPrim(ACTIVE_ORDERING_TABLE->origin + depth, prim);
    }

    void shadow(Entity* entity, POLY_FT4* prim)
    {
        if (collecting && entity && actorCount < static_cast<int>(ENTITY_TABLE.table.size())) {
            auto& loc = entity->posData->location;
            int x = (prim->x0 + prim->x3) >> 1;
            int y = (prim->y0 + prim->y3) >> 1;
            int height = getDigimonData(entity->type)->height;
            auto top = getMapPosition(loc.x, loc.y - height, loc.z);
            int rows = min(49, (2 * (y - top.screenY) + 2) / 3);
            if (CURRENT_SCREEN == 133) {
                if (entity == &TAMER_ENTITY) rows = 19;
                if (entity->type == DigimonType::AGUMON) rows = 16;
                if (entity->type == DigimonType::PHOENIXMON) rows = 29;
            }
            // Insert ascending. LIFO execution starts at the lowest foot: all
            // its writes are below the rows any later actor will copy.
            int i = actorCount++;
#pragma GCC unroll 1
            while (i && actors[i - 1].y > y) {
                actors[i] = actors[i - 1];
                --i;
            }
            const int ice = IceSurface::coverage(CURRENT_SCREEN, x + MAP_WIDTH * 64, y + MAP_HEIGHT * 64);
            actors[i] = {x, y, rows, prim, entity == &TAMER_ENTITY, static_cast<uint8_t>(ice)};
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
        // Three strips, each with up to four clipped tiles, one GT4 and a
        // four-word move. Four state packets per actor plus three shared.
        auto* end = GS_WORK_BASES[ACTIVE_FRAMEBUFFER] + sizeof(GS_WORK_BASES[0]);
        int reserve = actorCount * (3 * (5 * 52 + 20) + 4 * 8) + 64;
        bool use = count && actorCount && libgs_GsGetWorkBase() <= end - reserve;
        auto* ot = ACTIVE_ORDERING_TABLE->origin;
        for (int i = 0; i < count; ++i)
            libgpu_AddPrim(ot + (use ? backdrop : last), tiles[i]);
        for (int i = 0; i < overlayCount; ++i) {
            // Water is behind the models. The igloo fronts must draw over them.
            int depth = CURRENT_SCREEN == 135 ? backdrop - 1 : backdrop - 3;
            libgpu_AddPrim(ot + (use ? depth : overlays[i].depth), overlays[i].prim);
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
                if (foot.ice > 32 && reflect(foot)) continue;
                if (foot.ice == 32) continue;
                // The stock blob subtracts its modulated texture (ABR 2).
                // Keep its dimensions and fade to zero before adding ice.
                if (foot.ice < 32)
                    blob->r0 = blob->g0 = blob->b0 = (48 * (32 - foot.ice)) >> 5;
            }
            libgpu_AddPrim(ot + (use ? backdrop - 1 : 0xFFD), blob);
        }
        if (use) mask(last, 1);
    }
} // namespace IceReflection
