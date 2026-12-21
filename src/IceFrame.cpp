#pragma GCC optimize ("Os")
#include "IceReflection.hpp"
#include "Timestamp.hpp"
#include "Math.hpp"
#include "extern/libetc.hpp"
#include "extern/libgs.hpp"

namespace IceReflection
{
    bool reflected;
    bool lineCast;
    Stats stats;

    // The field loop already waits for DrawSync and VSync(3). Read the clock
    // around the normal wait without introducing another synchronization.
    void waitForFrame()
    {
        static uint32_t previousBlank, previousTime;
        const bool field = GAME_STATE == 0;
        uint32_t ready = field ? getTimestamp() : 0;
        libetc_vsync(3);
        if (!field) {
            previousTime = 0;
            return;
        }
        uint32_t blank = libetc_vsync(-1);
        // Report requested settings even on maps without reflective pixels.
        uint32_t mode = (POLLED_INPUT & InputButtons::BUTTON_R2 ? 0 : 1) |
                        (POLLED_INPUT & InputButtons::BUTTON_L2 ? 0 : 2);
        if (!previousTime || stats.enabled != mode) {
            stats = {mode, 0, 0, 0};
        }
        else {
            ++stats.intervals;
            if (blank - previousBlank > 3) ++stats.late;
            stats.busyUs = ready - previousTime;
        }
        previousBlank = blank;
        previousTime  = getTimestamp();
    }

    // During battle the original effects can submit directly to the OT.
    // Blend them against the resolved scene, preserving their relative order.
    // Keep the original draw order for fullscreen background fades.
    bool prepareBattle(GsOT_TAG* ot, bool glow)
    {
        auto address = [](GsOT_TAG* tag) { return reinterpret_cast<uint32_t>(tag) & 0xFFFFFF; };
        // The lake can submit over fifty animated water patches in bucket
        // 4094. Keep their existing order ahead of the fish and ripples.
        bool lake = IceSurface::fishing(CURRENT_SCREEN);
        if (!lake && ot[4094].p != address(ot + 4093)) return false;

        auto* tail = ot + 127;
        for (auto* bucket = ot + (lake ? 4094 : 4093); bucket > ot + 128; --bucket) {
            // Draw the background waves with mask testing still active.
            // Fish and ripple sprites follow the normal mask reset.
            if (bucket == ot + 4093) tail = ot + 124;
            auto* prev = bucket;
            while (prev->p != address(bucket - 1)) {
                auto* next = reinterpret_cast<GsOT_TAG*>(0x80000000u | prev->p);
                auto op = reinterpret_cast<uint8_t*>(next)[7];
                // Keep translucent GT3/GT4 model faces in the capture. The
                // localized backdrop lights those faces in their original order.
                bool litModel = glow && (op == 0x36 || op == 0x3E);
                // Once cast, move the original line and float WITH the foreground
                // sprites. Moving only the scenery puts distant pipes over the line.
                bool gear = lineCast &&
                            (op == 0x40 || (op == 0x2C && reinterpret_cast<POLY_FT4*>(next)->clut == 0x609C));
                if (next->num && (gear || (!litModel && op >= 0x20 && op < 0x40 && (op & 2)))) {
                    prev->p = next->p;
                    next->p = tail->p;
                    tail->p = address(next);
                    tail = next;
                }
                else prev = next;
            }
        }
        return true;
    }

    static int left, top, right, bottom;

    // Restrict the extra fill to the flame models. Redrawing the entire
    // background costs a refresh in a crowded Ice Sanctuary room.
    bool trackGlow(bool active, DigimonType type, int x, int y)
    {
        if (type != DigimonType::BLUEMERAMON && type != DigimonType::MERAMON &&
            type != DigimonType::NPC_MERAMON && type != DigimonType::DEMIMERAMON)
            return active;
        left   = active ? min(left, x - 40) : x - 40;
        right  = active ? max(right, x + 40) : x + 40;
        top    = active ? min(top, y - 84) : y - 84;
        bottom = active ? max(bottom, y + 16) : y + 16;
        return true;
    }

    // Additive material on the model itself must see the underlying map.
    // Draw the same tiles before mask writes begin. Clear unprotected pixels
    // back to the transparent key before copying any reflected silhouettes.
    void lightBackdrop(GsOT_TAG* ot, POLY_FT4** tiles, int count)
    {
        auto* tile = static_cast<POLY_FT4*>(libgs_GsGetWorkBase());
        for (int i = 0; i < count; ++i) {
            const auto& src = *tiles[i];
            int l = max(left, src.x0), r = min(right, src.x3);
            int t = max(top, src.y0), b = min(bottom, src.y3);
            if (l >= r || t >= b) continue;
            *tile = src;
            tile->x0 = tile->x2 = l;
            tile->x1 = tile->x3 = r;
            tile->y0 = tile->y1 = t;
            tile->y2 = tile->y3 = b;
            tile->u0 = tile->u2 = src.u0 + l - src.x0;
            tile->u1 = tile->u3 = src.u0 + r - src.x0;
            int span = src.v3 - src.v0;
            tile->v0 = tile->v1 = src.v0 + (((t - src.y0) * span + 64) >> 7);
            tile->v2 = tile->v3 = src.v0 + (((b - src.y0) * span + 64) >> 7);
            libgpu_AddPrim(ot + 4095, tile++);
        }
        auto* clear = reinterpret_cast<uint32_t*>(tile);
        clear[0] = 4u << 24;
        clear[1] = 0xE6000002;
        clear[2] = 0x60000000;
        clear[3] = static_cast<uint16_t>(left) | (static_cast<uint32_t>(top) << 16);
        clear[4] = (right - left) | ((bottom - top) << 16);
        libgpu_AddPrim(ot + 129, clear);
        libgs_GsSetWorkBase(clear + 5);
    }
} // namespace IceReflection
