#include "TerrainShadow.hpp"

#include "Math.hpp"

namespace TerrainShadow
{
    void measurePart(const TMD_STRUCT& mesh, SVector& center, bool partner)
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
        // Extents and the tapered reduction below are nonnegative.
        int x = hi.x - lo.x, y = hi.y - lo.y, z = hi.z - lo.z;
        int total = x + y + z;
        center.pad = static_cast<unsigned>(total) / 6;
        if (!partner) return;

        // A long limb gets its length from the projected bone sweep, so
        // narrow its footprint. Round parts keep the full radius.
        int longest = max(x, max(y, z));
        int breadth = (total - longest) >> 1;
        if (2 * longest <= 3 * breadth) return;
        int reduction = min((longest - breadth) >> 2, (center.pad * 5) >> 4);
        center.pad |= min(127, reduction) << 9;
    }

    // Work only on the retained component. At most two spans in the row
    // above can connect to this one. Leave actual gaps between them intact.
    // Keep GCC from emitting two copies of the scan in this small area.
    [[gnu::optimize("no-shrink-wrap")]]
    void Silhouette::connectLimbs()
    {
        // A merged scanline takes the strongest mesh's tone. Redistribute
        // those jumps locally, preserving each pair's sum across rounding.
        // Both passes run on a cache miss, before receiver clipping.
        for (int pass = 0; pass < 2; ++pass) {
            for (int i = begin + 2; i < end; ++i) {
                auto& span = spans[i];
                if (!span.opacity) continue;
                int row = (i & ~1) - 2;
                for (int j = 0; j < 2; ++j) {
                    auto& above = spans[row + j];
                    if (!above.opacity || above.left > span.right || above.right < span.left) continue;
                    int sum = span.opacity + above.opacity;
                    span.opacity = sum >> 1;
                    above.opacity = sum - span.opacity;
                    if (pass) continue;

                    // Connect a corner once and reserve a shared core.
                    if (above.right == span.left) --span.left;
                    if (above.left == span.right) ++span.right;
                    int limit = (min(above.right - span.left, span.right - above.left) - 1) >> 1;
                    above.edgeLimit = min(above.edgeLimit, limit);
                    span.edgeLimit = min(span.edgeLimit, limit);
                }
            }
        }
    }
}
