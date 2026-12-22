#include "TerrainShadow.hpp"

#include "IceSurface.hpp"
#include "Math.hpp"

namespace TerrainShadow
{
    bool prepareChest(const Vector& location, int width, int height)
    {
        // Preserve the original cull and its call site. Skipping an optional
        // shadow must never suppress a visible chest or its tray.
        if (!isBoxOnScreen(&location, width, height)) return false;
        // Optional scenery follows both travelers and NPCs. Let the detail
        // ramp absorb map entry and short dips below the crowd threshold.
        if (GAME_STATE || (POLLED_INPUT & InputButtons::BUTTON_R2) || light.detail < 6 ||
            IceSurface::interior() != IceSurface::Material::Ordinary)
            return true;
        auto* base = static_cast<uint32_t*>(libgs_GsGetWorkBase());
        auto* end = GS_WORK_BASES[ACTIVE_FRAMEBUFFER] + sizeof(GS_WORK_BASES[0]);
        if (reinterpret_cast<uint8_t*>(base) > end - 24 * 1024) return true;

        // TAKA's body extends 121 units either side of its root and 278
        // above it. Cast from near mid-height, independent of tray motion.
        auto foot = getMapPosition(location);
        if (foot.depth <= 0) return true;
        auto tip = getMapPosition(location.x + (light.x >> 1), location.y, location.z + (light.z >> 1));
        if (tip.depth <= 0) return true;
        int radius = max(6, min(24, 121 * static_cast<int>(VIEWPORT_DISTANCE) / foot.depth));
        int dx = max(1 - radius, min(radius - 1, tip.screenX - foot.screenX));
        // The band extends six rows above its center and four below.
        // Center it across the base, with five rows on either side.
        GroundBand band{foot.screenX, foot.screenY + 1, dx, radius};
        band.emit(ACTIVE_ORDERING_TABLE->origin + 4093, base, light.strength >> 1);
        return true;
    }
}
