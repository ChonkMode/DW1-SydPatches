#include "TerrainShadow.hpp"

#include "Math.hpp"

namespace TerrainShadow
{
    void Steps::emit(void* bucket, uint32_t* base, int opacity) const
    {
        auto* out = base + 1;
        *out++ = 0xE1000040;
        // Subdivide the tamer's cast into thirds, preserving both ends
        // and the floor interval checked before allocating this packet.
        int divisor = tamer ? 3 : 1;
        for (int step = -divisor; step <= divisor; step += tamer ? 2 : 1) {
            // Taper the tamer's shadow along the light. Round the
            // partner's contact with two lighter, narrower caps.
            int w = radius - (tamer ? max(0, (step + 1) >> 1) : abs(step) * (radius >> 2));
            int px = midX + step * dx / divisor;
            int a = max(l, px - w), b = min(r, px + w);
            int halfHeight = tamer ? 4 : 3 - abs(step);
            int top = center + step * dy / divisor - halfHeight;
            // Limit the cumulative tone for two, three or four
            // overlapping strips as vertical room diminishes.
            int shade = tamer ? min(abs(dy) == 6 ? 27 : dy ? 21 : 16, (opacity * 5) >> 3)
                              : opacity - abs(step) * (opacity >> 2);
            *out++ = 0x62000000 | max(8, shade) * 0x010101;
            *out++ = static_cast<uint16_t>(a) | (static_cast<uint32_t>(top) << 16);
            *out++ = (b - a) | (halfHeight << 17);
        }
        *out++ = 0xE10000DD;
        *base = (tamer ? 14u : 11u) << 24;
        libgpu_AddPrim(bucket, base);
        libgs_GsSetWorkBase(out);
    }
}
