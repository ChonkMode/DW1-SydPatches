#pragma GCC optimize ("Os")
#include "GameObjects.hpp"
#include "Map.hpp"
#include "extern/libgpu.hpp"

namespace
{
    int field = -1;
    int refresh = -1;
    bool uploading;
}

// The game loop builds its OT and arena in the inactive buffer, and
// waits before swapping. Keep both waits for other loops and modes.
void tickFieldObjects()
{
    if (!GAME_STATE && !(POLLED_INPUT & InputButtons::BUTTON_R2)) field = CURRENT_SCREEN;
    tickObjects();
    field = -1;
}

void refreshCameraTiles(MapTileData* tiles, int32_t offset)
{
    if (field == CURRENT_SCREEN) refresh = offset;
    else uploadMapTileImages(tiles, offset);
}

void finishObjectTicks(int mode)
{
    if (field != CURRENT_SCREEN || GAME_STATE != 0) {
        libgpu_DrawSync(mode);
        refresh = -1;
        return;
    }
    if (refresh < 0) return;

    // The save camera can request one last full refresh. Submit only
    // after callbacks, with the current map's resident TFS. LoadImage
    // copies each RECT, and the final frame wait covers all twelve tiles.
    uploading = true;
    uploadMapTileImages(MAP_TILE_DATA.data(), refresh);
    uploading = false;
    refresh = -1;
}

void waitMapTile(int mode)
{
    if (uploading) return;
    // A newer synchronous map upload supersedes a queued refresh.
    refresh = -1;
    libgpu_DrawSync(mode);
}
