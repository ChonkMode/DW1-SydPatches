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

    inline bool onIceMap() { return IceSurface::active(); }

    // Split the existing 64 x 48 scratch on FRZL17. The last 13 rows
    // stay resident throughout the match for the stone CLUTs and sprites.
    inline constexpr int stoneX = 640, stoneY = 203, stoneRows = 13;
    extern bool lineCast;
    extern bool collecting;
    extern Stats stats;
    extern bool reflected;
    uint32_t* packet(int depth, int words);
    void mask(int depth, int mode);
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
