#include "TerrainShadow.hpp"

#include "Math.hpp"

namespace TerrainShadow
{
    // Crossfade the light vector, never the rendered shadows. The moon
    // moves back across world X as the sun sets. Signed minutes from
    // midnight are continuous across the clock reset.
    void skyCycle()
    {
        int noon = HOUR * 60 + MINUTE - 720;
        int midnight = noon < 0 ? noon + 720 : noon - 720;
        int distance = abs(noon);
        int moon = min(128, max(0, distance - 300));
        int sun = 128 - moon;
        int shorten = max(0, 360 - distance) >> 2;
        int length = ((256 - shorten) * sun - 128 * moon) >> 7;
        int dayDrift = max(-300, min(300, noon)) / 4;
        int drift = (dayDrift * sun - (midnight / 3) * moon) >> 7;
        light.x = max(-288, min(288, ((light.x * length + 255) >> 8) + drift));
        light.z = (light.z * length + 255) >> 8;
        light.strength -= (light.strength * moon) >> 8;
        light.moon = moon;
    }

    void moonEdge(Strip& strip, int width)
    {
        // Let broad silhouettes soften first as twilight advances.
        int spread = width * light.moon;
        strip.edge += (spread >= 1280) + (spread >= 2304);
        strip.rim -= (strip.core * light.moon) >> 10;
    }
}
