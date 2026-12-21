#include "TerrainShadow.hpp"

#include "Math.hpp"

namespace TerrainShadow
{
    Light light;

    void beginFrame()
    {
        // Count field frames independently of shoulder mode or diagnostics.
        static int map;
        if (GAME_STATE != 0 || map != CURRENT_SCREEN) {
            map = CURRENT_SCREEN;
            light = {};
        }
        if (GAME_STATE != 0) return;
        light.age = min(60, light.age + 1);
        if (POLLED_INPUT & InputButtons::BUTTON_R2) return;

        // A unit direction contributes in proportion to incident light on a
        // horizontal surface. Up-light is fill. Opposing casts cancel laterally.
        int total = 0, x = 0, z = 0;
        for (const auto& l : LIGHT_DATA) {
            if (l.y <= 0) continue;
            const int intensity = l.r + 2 * l.g + l.b;
            if (!intensity) continue;
            const int length = libgte_SquareRoot0(l.x * l.x + l.y * l.y + l.z * l.z);
            const int energy = intensity * l.y / length;
            total += energy;
            x += energy * max(-288, min(288, l.x * 256 / l.y));
            z += energy * max(-288, min(288, l.z * 256 / l.y));
        }
        light.x = x / max(1, total);
        light.z = z / max(1, total);
        light.strength = min(60, 18 + total / 12);

        // Four full projections can miss a refresh. Compress the secondary
        // casts as the room fills, then ease them back after the crowd clears.
        int visible = 0;
        for (auto* actor : ENTITY_TABLE.table) {
            if (!actor) continue;
            if (actor->isOnMap == 2 || (actor->isOnMap && actor->isOnScreen)) ++visible;
        }
        light.visible = visible;
        int target = visible == 4 ? 2 : visible == 3 ? 6 : 8;
        light.detail = visible >= 5 ? 0 : max(light.detail - 1, min(target, light.detail + 1));
        light.npcDetail = visible >= 4 ? 0 : min(visible == 3 ? 5 : 8, light.npcDetail + 1);
    }
}
