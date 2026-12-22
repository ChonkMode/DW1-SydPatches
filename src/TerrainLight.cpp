#include "TerrainShadow.hpp"

#include "Math.hpp"

namespace TerrainShadow
{
    Light light;
    Entity* fadingNpc;

    int partnerHeight(int height, int reach, int weight, int& opacity, int radius)
    {
        // Long diagonal projections can push high parts past the silhouette
        // window. Keep the lower 112 units, halve each additional rise and
        // halve it again above 304. Ground contacts stay exactly in place.
        if (radius >= 180) {
            // Feather extended parts away from the trunk, but leave a
            // trailing foot or tail at ground level at its original tone.
            weight -= max(0, min(height - 64, reach - 128)) >> 1;
            height -= max(0, height - 112) >> 1;
            height -= max(0, height - 208) >> 1;
        }
        if (weight < 216) opacity = max(8, (opacity * (weight + 40) + 128) >> 8);
        return height;
    }

    // Restrict the clock to exposed paths and plazas. Several caves and
    // shaded forests also have outdoor palettes, so the flag alone won't do.
    static constexpr bool exposed(int id)
    {
        return id == 0 || id == 1 || (id >= 109 && id <= 111) || // Native Forest
               id == 5 || id == 6 || id == 8 || id == 11 || id == 12 || // shores
               (id >= 36 && id <= 44) || (id >= 127 && id <= 129) || // Great Canyon
               (id >= 69 && id <= 78) || id == 131 || // Gear Savanna
               (id >= 168 && id <= 204); // File City
    }

    static constexpr IdSet daylight(exposed);

    static void adjustDirection(int id, int incident)
    {
        // Only the flooded TUNN07 and TUNN08 rooms have a bright lava
        // bank at lower right but no downward light. Their cameras differ.
        if (id == 30 || id == 31) {
            light.x = id == 30 ? -166 : -105;
            light.z = id == 30 ? 24 : -99;
            light.strength = 36;
            return;
        }
        if (!incident) return;
        if (id == 163) {
            // Follow FACT11A's upper-left beam, retaining its intensity.
            light.x = 178;
            light.z = -86;
            return;
        }
        if (id == 32) {
            // TUNN09's western exit is on the left. The camera faces
            // almost along -X, so +Z carries the cast into the room.
            light.x = 36;
            light.z = 204;
            light.strength = max(48, light.strength);
            return;
        }
        if (!daylight.contains(id) || (MAP_ENTRIES[id].flags & 0x40)) return;
        // Fade into the existing three-light direction during twilight.
        // Keep a common west-to-east sweep across changes of camera.
        int minute = HOUR * 60 + MINUTE;
        int fade = min(120, min(minute - 360, 1200 - minute));
        if (fade <= 0) return;
        int noon = minute - 720;
        int shorten = max(0, 360 - abs(noon)) >> 2;
        int drift = max(-300, min(300, noon)) * fade / 480;
        light.x = max(-288, min(288, light.x - ((light.x * shorten) >> 8) + drift));
        light.z -= (light.z * shorten) >> 8;
    }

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
        adjustDirection(CURRENT_SCREEN, total);

        // With both travelers present the third active slot is the NPC.
        // Only this actor should fade, never the new arrival.
        Entity* last = nullptr;
        int visible = 0;
        for (auto* actor : ENTITY_TABLE.table) {
            if (!actor) continue;
            if (actor->isOnMap == 2 || (actor->isOnMap && actor->isOnScreen)) {
                last = actor;
                ++visible;
            }
        }
        light.visible = visible;
        if (visible <= 3) fadingNpc = last;
        // Spend at most two draws stepping down at four. Five actors
        // require immediate compact casts and the full recovery delay.
        int target = visible == 4 ? max(3, min(5, light.detail - 1)) : visible == 3 ? 6 : 8;
        light.detail = visible >= 5 ? 0 : min(target, light.detail + 1);
        if (light.detail < 5) light.npcDetail = 0;
        // Ease back from zero more gently than fading an existing NPC.
        else if (light.detail == 5) light.npcDetail = visible == 4 ? 3 : 2;
        else light.npcDetail = min(visible == 3 ? 5 : 8, light.npcDetail + 1);
    }
}
