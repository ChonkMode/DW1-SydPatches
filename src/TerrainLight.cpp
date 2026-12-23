#include "TerrainShadow.hpp"

#include "Math.hpp"
#include "Map.hpp"

namespace TerrainShadow
{
    Light light;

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

    static void adjustDirection(int id, int incident, bool outdoors)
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
        if (outdoors) skyCycle();
    }

    // Convert a projected radius into the silhouette's vertical extent.
    // Estimate foreshortening from the view's world X and Z components.
    int groundPitch()
    {
        auto& view = libgs_REFERENCE_MATRIX;
        int x = abs(view.m10), z = abs(view.m12);
        return max(x, z) + (min(x, z) >> 1);
    }

    void updateDetail()
    {
        int visible = 0;
        for (auto* actor : ENTITY_TABLE.table) {
            if (!actor) continue;
            if (actor->isOnMap == 2 || (actor->isOnMap && actor->isOnScreen)) ++visible;
        }
        light.visible = visible;
        // Both travelers retain their full silhouette even during entry.
        // NPCs move from posed to clipped contacts at four active slots.
        light.detail = 8;
        light.npcDetail = visible >= 5 ? 2 : visible == 4 ? 3 : visible == 3 ? 5 : 8;
    }

    bool crowd(const POLY_FT4& anchor, void* bucket, uint32_t* base, int opacity)
    {
        int x = (anchor.x0 + anchor.x3) >> 1;
        int y = (anchor.y0 + anchor.y3) >> 1;
        auto c = footprint(anchor);
        return GroundBand{x, y + max(-1, min(2, c.dy >> 1)), c.dx, c.w}.emit(bucket, base, opacity);
    }

    void beginFrame()
    {
        static int map;
        if (!usesMapLighting() || map != CURRENT_SCREEN) {
            map = CURRENT_SCREEN;
            light = {};
        }
        if (!usesMapLighting()) return;
        // Count only consecutive field frames for optional chest shadows.
        light.age = GAME_STATE ? 0 : min(60, light.age + 1);
        if (POLLED_INPUT & InputButtons::BUTTON_R2) return;

        // A unit direction contributes in proportion to incident light on a
        // horizontal surface. Up-light is fill. Opposing casts cancel laterally.
        int total = 0, x = 0, z = 0;
        // Outdoor shadows use the original RGB weights. The native
        // palette switches at 06, 16 and 20 cannot step the cast.
        bool outdoors = daylight.contains(map) && !(MAP_ENTRIES[map].flags & 0x40);
        for (int i = 0; i < 3; ++i) {
            const auto& l = outdoors ? mapLights[i] : LIGHT_DATA[i];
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
        light.moon = 0;
        adjustDirection(map, total, outdoors);
        updateDetail();
    }
}
