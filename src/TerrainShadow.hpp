#pragma once

#include "extern/dw1.hpp"
#include "extern/libgpu.hpp"

namespace TerrainShadow
{
    void beginFrame();
    void measure(int instanceId, Entity& entity);
    bool draw(Entity& entity, const POLY_FT4& anchor, bool mirror);
}
