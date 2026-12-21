#pragma GCC optimize ("Os")
#include "IceReflection.hpp"
#include "Math.hpp"
#include "extern/FISH.hpp"

extern "C" {
    void FISH_drawRodSegments(FishingRod*);
    void FISH_drawSprite3D(Vector*, SVector*, Vector*, const void*, int, int, int);
}

namespace
{
    bool water(int x, int y)
    {
        return IceSurface::coverage(CURRENT_SCREEN, x + MAP_WIDTH * 64, y + MAP_HEIGHT * 64);
    }

    uint32_t xy(int x, int y)
    {
        return static_cast<uint16_t>(x) | (static_cast<uint32_t>(y) << 16);
    }

    MapPos mirror(const Vector& v) { return getMapPosition(v.x, -v.y, v.z); }

    // Only the last part of the cast can reach the water. Fade both
    // with world height and along the projected line away from the float.
    void contact(const Vector& tip, const Vector& bobber)
    {
        int light = 48 - IceSurface::magnitude(bobber.y) / 2;
        if (light <= 0) return;
        auto a = mirror(bobber);
        auto b = mirror(tip);
        if (a.depth <= 0 || b.depth <= 0) return;
        int dx = b.screenX - a.screenX, dy = b.screenY - a.screenY;
        int length = IceSurface::mound(dx, dy, 0);
        constexpr int reach = 120;
        if (length > reach) {
            dx = dx * reach / length;
            dy = dy * reach / length;
        }
        // Keep samples under two pixels apart even at full reach, so the
        // longer line still stops at narrow debris and shoreline cells.
        constexpr int shift = 6;
        int n = 0;
        for (; n <= (1 << shift); ++n) {
            if (!water(a.screenX + ((dx * n) >> shift), a.screenY + ((dy * n) >> shift))) break;
        }
        if (n <= 1) return;
        auto* p = static_cast<uint32_t*>(libgs_GsGetWorkBase());
        p[0] = 6 << 24;
        p[1] = 0xE1000020;
        p[2] = 0x52000000 | light * 0x010101;
        p[3] = xy(a.screenX, a.screenY);
        p[4] = 0;
        p[5] = xy(a.screenX + ((dx * (n - 1)) >> shift), a.screenY + ((dy * (n - 1)) >> shift));
        p[6] = 0xE1000000;
        libgpu_AddPrim(ACTIVE_ORDERING_TABLE->origin + 125, p);
        libgs_GsSetWorkBase(p + 7);
    }
}

// Reuse the already projected float, including its current animation frame.
// Copy only after the retail projection actually emitted a sprite.
extern "C" void drawFishingFloat(Vector* pos, SVector* rot, Vector* scale, const void* sprite,
                                 int color, int flags, int depth)
{
    auto* q = static_cast<POLY_FT4*>(libgs_GsGetWorkBase());
    FISH_drawSprite3D(pos, rot, scale, sprite, color, flags, depth);
    if (!IceReflection::collecting || !IceReflection::lineCast ||
        libgs_GsGetWorkBase() != q + 1 || pos->y < -24) return;
    auto* end = GS_WORK_BASES[ACTIVE_FRAMEBUFFER] + sizeof(GS_WORK_BASES[0]);
    if (static_cast<void*>(q + 1) > end - 512) return;
    int y = getMapPosition(pos->x, 0, pos->z).screenY + 2;
    if (!water((q->x0 + q->x1) / 2, y)) return;
    int bottom = y + (q->y3 - q->y0) * 2 / 3;
    auto* p = reinterpret_cast<uint32_t*>(q + 1);
    // The original 4-bit palette has opaque colors. Once all model
    // reflections are resolved, borrow the first 16 words of the same
    // scratch rectangle. Force STP on that copy only. Index zero adds black.
    int x = CURRENT_SCREEN == 6 ? 704 : 448;
    auto* begin = p;
    *p++ = 5 << 24;
    *p++ = 0xE6000001;
    *p++ = 0x80000000;
    *p++ = xy(448, 386); // Both rod types use CLUT 0x609c.
    *p++ = xy(x, 168);
    *p++ = 0x00010010;
    // End the DMA packet at the transfer, before issuing the GT4.
    *p++ = 14 << 24;
    *p++ = 0xE6000000;
    *p = 0x01000000;
    p[1] = 0x3E505050;
    p[2] = xy(q->x0, y);
    p[3] = xy(q->u0 | (q->v2 << 8), 168 * 64 + x / 16);
    p[4] = 0x505050;
    p[5] = xy(q->x1, y);
    p[6] = xy(q->u1 | (q->v3 << 8), q->tpage | 32);
    p[7] = 0;
    p[8] = xy(q->x2, bottom);
    p[9] = q->u2 | (q->v0 << 8);
    p[10] = 0;
    p[11] = xy(q->x3, bottom);
    p[12] = q->u3 | (q->v1 << 8);
    auto* ot = ACTIVE_ORDERING_TABLE->origin + 125;
    libgpu_AddPrim(ot, begin + 6);
    libgpu_AddPrim(ot, begin);
    libgs_GsSetWorkBase(p + 13);
}

extern "C" void drawFishingRod(FishingRod* rod)
{
    FISH_drawRodSegments(rod);
    if (!IceReflection::collecting) return;
    // Held gear shares the player's normal fade. Only a cast line needs
    // separate water contact and foreground ordering.
    IceReflection::lineCast = rod->fishingState >= 8 && rod->fishingState <= 14;
    auto* end = GS_WORK_BASES[ACTIVE_FRAMEBUFFER] + sizeof(GS_WORK_BASES[0]);
    if (IceReflection::lineCast && rod->displayLine && libgs_GsGetWorkBase() <= end - 512)
        contact(rod->lineStart, FISHING_DATA_PTR->swimmerLoc);
}
