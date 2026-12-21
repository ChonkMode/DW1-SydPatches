#pragma once

#include "extern/dw1.hpp"
#include "extern/libgpu.hpp"

namespace IceReflection
{
    struct Stats
    {
        uint32_t enabled, intervals, late, busyUs;
    };

    inline bool onIceMap() { return CURRENT_SCREEN == 133 || CURRENT_SCREEN == 135; }

    extern Stats stats;
    int spriteDepth(int depth);
    void overlay(POLY_FT4* prim, int depth);
    void begin();
    void waitForFrame();
    void tile(POLY_FT4* prim);
    void shadow(Entity* entity, POLY_FT4* prim);
    void finish();
} // namespace IceReflection
