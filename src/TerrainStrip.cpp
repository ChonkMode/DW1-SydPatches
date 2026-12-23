#include "TerrainShadow.hpp"

#include "Math.hpp"
#include "extern/libgte.hpp"

namespace TerrainShadow
{
    Sweep sweep = Sweep::FullTurn;

    void skyCycle()
    {
        // One turn is 4096 units. Keep the map's own bearing at noon.
        int phase = ((HOUR * 60 + MINUTE) * 128 + 22) / 45;
        int bearing = libgte_ratan2(light.z, light.x);
        if (sweep == Sweep::HalfTurn)
            bearing -= (libgte_rsin(phase) + 2) >> 2; // ±1024 at the horizons
        else
            bearing += phase - 2048;

        // Reach per 256 units of height. Both arcs meet at 240 and
        // shorten smoothly to 120 at noon and 88 at midnight.
        int elevation = libgte_rcos(phase);
        bool night = elevation > 0;
        int arc = (elevation * elevation) >> 12;
        int length = 240 - ((arc * (night ? 152 : 120)) >> 12);
        light.x = (libgte_rcos(bearing) * length + 2048) >> 12;
        light.z = (libgte_rsin(bearing) * length + 2048) >> 12;

        // Fade high parts most at twilight. Sunlight reaches full strength
        // before noon, while even high moonlight retains half the softness.
        light.moon = max(0, 176 - ((arc * (night ? 48 : 512)) >> 12));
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
