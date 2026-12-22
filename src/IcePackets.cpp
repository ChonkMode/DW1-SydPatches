#include "IceReflection.hpp"

namespace IceReflection
{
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
}
