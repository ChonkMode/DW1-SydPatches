#pragma GCC optimize ("Os")
#include "GameObjects.hpp"
#include "Map.hpp"
#include "TerrainShadow.hpp"
#include "extern/libgpu.hpp"

namespace
{
    int field = -1;
    int refresh = -1;
    bool uploading;
}

// Only the field and BTL frame loops use this entry. Both build the OT
// and arena in the inactive buffer and wait for the GPU before swapping.
// Other loops, including battle loading, still call tickObjects directly.
void tickFieldObjects()
{
    if (TerrainShadow::usesMapLighting() && !(POLLED_INPUT & InputButtons::BUTTON_R2)) field = CURRENT_SCREEN;
    tickObjects();
    field = -1;
}

void refreshCameraTiles(MapTileData* tiles, int32_t offset)
{
    if (!GAME_STATE && field == CURRENT_SCREEN) refresh = offset;
    else uploadMapTileImages(tiles, offset);
}

void finishObjectTicks(int mode)
{
    if (field == CURRENT_SCREEN && TerrainShadow::usesMapLighting()) {
        if (refresh < 0) return;
        if (!GAME_STATE) {
            // Only the field camera can queue a full refresh. Submit it after
            // callbacks using the resident TFS. The final wait covers all tiles.
            uploading = true;
            uploadMapTileImages(MAP_TILE_DATA.data(), refresh);
            uploading = false;
            refresh = -1;
            return;
        }
    }
    libgpu_DrawSync(mode);
    refresh = -1;
}

void waitMapTile(int mode)
{
    if (uploading) return;
    // A newer synchronous map upload supersedes a queued refresh.
    refresh = -1;
    libgpu_DrawSync(mode);
}
