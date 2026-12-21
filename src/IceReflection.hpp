#pragma once

#include "IceSurface.hpp"
#include "extern/dw1.hpp"
#include "extern/libgpu.hpp"
#include "extern/libgs.hpp"

namespace IceReflection
{
    struct Stats
    {
        uint32_t enabled, intervals, late, busyUs;
    };

    inline bool onIceMap() { return IceSurface::supported(CURRENT_SCREEN); }

    extern Stats stats;
    extern bool reflected;
    bool prepareBattle(GsOT_TAG* ot, bool glow);
    bool trackGlow(bool active, DigimonType type, int x, int y);
    void lightBackdrop(GsOT_TAG* ot, POLY_FT4** tiles, int count);
    int spriteDepth(int depth);
    void overlay(POLY_FT4* prim, int depth);
    void begin();
    void waitForFrame();
    void tile(POLY_FT4* prim);
    void shadow(Entity* entity, POLY_FT4* prim);
    void finish();
} // namespace IceReflection
