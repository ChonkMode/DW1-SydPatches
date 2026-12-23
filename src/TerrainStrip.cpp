#include "TerrainShadow.hpp"

#include "Math.hpp"
#include "extern/libgte.hpp"

namespace TerrainShadow
{
    // One turn per day from midnight. At both horizons the drift is at
    // an extremum and the squared elevation is zero. The two arcs share
    // the same position and zero velocity there, even at different depths.
    void skyCycle()
    {
        int phase = ((HOUR * 60 + MINUTE) * 128 + 22) / 45;
        int drift = (libgte_rsin(phase) * 76 + 2048) >> 12;
        int elevation = libgte_rcos(phase);
        bool night = elevation > 0;
        int arc = elevation * elevation;
        int length = 256 - ((arc >> 12) * (night ? 128 : 90) >> 12);
        light.x = max(-288, min(288, ((light.x * length + 128) >> 8) - drift));
        light.z = (light.z * length + 128) >> 8;

        // Fade high parts most at twilight. Sunlight reaches full strength
        // before noon, while even high moonlight retains half the softness.
        light.moon = max(0, 176 - ((arc >> 12) * (night ? 48 : 512) >> 12));
    }

    void moonEdge(Strip& strip, int width)
    {
        // Let broad silhouettes soften first as twilight advances.
        int spread = width * light.moon;
        strip.edge += (spread >= 1280) + (spread >= 2304);
        strip.rim -= (strip.core * light.moon) >> 10;
    }

    // Reuse the contact list in scan order. Pairwise averaging preserves
    // the sum at each rounded step without revisiting the edge geometry.
    void Silhouette::smooth(const uint8_t* first, const uint8_t* last)
    {
        for (int pass = 0; pass < 4; ++pass) {
            for (auto* pair = first; pair != last; pair += 2) {
                auto& lower = spans[pair[0]].opacity;
                auto& upper = spans[pair[1]].opacity;
                int sum = lower + upper;
                lower = sum >> 1;
                upper = sum - lower;
            }
        }
    }
}
