#include "TerrainShadow.hpp"

#include "Math.hpp"

namespace TerrainShadow
{
    void measurePart(const TMD_STRUCT& mesh, SVector& center, bool articulated)
    {
        auto* points = reinterpret_cast<const SVector*>(mesh.vert_top);
        auto lo = points[0], hi = points[0];
        for (unsigned j = 1; j < mesh.n_vert; ++j) {
            const auto& p = points[j];
            lo.x = min(lo.x, p.x);
            lo.y = min(lo.y, p.y);
            lo.z = min(lo.z, p.z);
            hi.x = max(hi.x, p.x);
            hi.y = max(hi.y, p.y);
            hi.z = max(hi.z, p.z);
        }
        center.x = (lo.x + hi.x) / 2;
        center.y = (lo.y + hi.y) / 2;
        center.z = (lo.z + hi.z) / 2;
        center.pad = (hi.x - lo.x + hi.y - lo.y + hi.z - lo.z) / 6;
        if (!articulated) return;

        // Cache the dominant mesh-local axis. Round parts retain a single
        // center. Keep both samples close enough for their footprints to meet.
        int x = hi.x - lo.x, y = hi.y - lo.y, z = hi.z - lo.z;
        int longest = max(x, max(y, z));
        int breadth = (x + y + z - longest) / 2;
        if (2 * longest <= 3 * breadth) return;
        int axis = longest == x ? 0 : longest == y ? 1 : 2;
        int offset = min((longest - breadth) / 2, center.pad * 5 / 8);
        int units = min(31, (offset + 2) / 4);
        center.pad |= (axis << 9) | (units << 11);
    }
}
