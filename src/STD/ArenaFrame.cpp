#include "../GameObjects.hpp"
#include "../IceReflection.hpp"
#include "../TerrainShadow.hpp"

extern "C"
{
    // Only the stadium owns these entries. VS shares the mode numbers.
    void STD_tickArenaObjects()
    {
        if (POLLED_INPUT & InputButtons::BUTTON_R2) {
            tickObjects();
            return;
        }
        // Build the inactive buffer under the previous draw. STD waits for
        // the GPU at 0x800650b8 before swapping, as in the field battle loop.
        tickObjectCallbacks();
    }

    void STD_renderArenaObjects()
    {
        IceReflection::begin();
        // The ring's three fixed lights reduce to this world-space direction
        // under the indoor weighting. The live camera projects it each frame.
        if (GAME_STATE == 4 || GAME_STATE == 5)
            TerrainShadow::light = {.x = 46, .z = 67, .strength = 60, .detail = 8, .npcDetail = 8, .visible = 2};
        renderObjectCallbacks();
        IceReflection::finish();
    }
}
