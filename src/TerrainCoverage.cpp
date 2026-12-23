#include "TerrainShadow.hpp"

#include "Math.hpp"
#include "extern/psx.hpp"
#include "extern/dtl/vector.hpp"

namespace TerrainShadow
{
    namespace
    {
        // Keep the intervals ordered. If a third separate part arrives,
        // keep the two strongest instead of drawing across a wide gap.
        void include(Span* row, int8_t l, int8_t r, int8_t opacity)
        {
            auto& a = row[0];
            auto& b = row[1];
            // Interior mesh samples usually land on one occupied span.
            // Avoid scoring, reordering and rewriting unchanged edges.
            if (!b.opacity && l <= a.right + 1 && r >= a.left - 1) {
                if (l < a.left) a.left = l;
                if (r > a.right) a.right = r;
                if (opacity > a.opacity) a.opacity = opacity;
                return;
            }
            Span part{l, r, opacity};
            if (!a.opacity) {
                a = part;
                return;
            }
            auto& near = b.opacity && l - a.right > b.left - r ? b : a;
            if (l > near.right + 1 || r < near.left - 1) {
                auto& weaker = a.score() < b.score() ? a : b;
                if (part.score() <= weaker.score()) return;
                weaker = part;
                if (a.left > b.left) {
                    auto tmp = a;
                    a = b;
                    b = tmp;
                }
                return;
            }
            near.left = min(near.left, l);
            near.right = max(near.right, r);
            near.opacity = max(near.opacity, opacity);
            if (a.right + 1 >= b.left) {
                a.left = min(a.left, b.left);
                a.right = max(a.right, b.right);
                a.opacity = max(a.opacity, b.opacity);
                b = {};
            }
        }
    }

    void Silhouette::cover(int x, int y, int w, int h, int opacity)
    {
        int first = max(0, y - h);
        int last = min(2 * half, y + h);
        if (first >= last) return;
        begin = min(begin, 2 * first);
        end = max(end, 2 * last);
        // Share a fixed-point reciprocal between silhouette and lighting.
        int scale = 16384 / h;
        int slope = scale * w;
        int fade = scale * opacity;
        for (int j = first; j < last; ++j) {
            int taper = max(0, abs(2 * (j - y) + 1) - h);
            int r = w - ((slope * taper) >> 15);
            int shade = opacity - ((fade * taper) >> 15);
            include(spans + 2 * j, x - r, x + r, shade);
        }
    }

    // Sweep the footprint along a projected bone. Adjacent rows share a
    // section of the centerline, even when the bone is nearly horizontal.
    // The wider mesh ends provide the rounded caps.
    void Silhouette::sweep(const Joint& a, const Joint& b)
    {
        int dy = b.y - a.y;
        int dx = b.x - a.x;
        int slope = dy ? dx * 256 / dy : 0;
        int w = max(3, (min(a.w, b.w) * 3 + 2) >> 2);
        int h = (min(a.h, b.h) * 3 + 3) >> 2;
        int first = max(0, min(a.y, b.y) - h);
        int last = min(2 * half, max(a.y, b.y) + h);
        if (first >= last) return;
        // A meshless joint may extend beyond the measured mesh ends.
        begin = min(begin, 2 * first);
        end = max(end, 2 * last);
        int shade = (a.opacity + b.opacity) >> 1;
        int left = min(a.x, b.x), right = max(a.x, b.x);
        int x = a.x * 256 + slope * (first - a.y) + (slope >> 1);
        int reach = dy ? abs(slope) * h : abs(dx) * 256;
        for (int i = first; i < last; ++i, x += slope) {
            int l = max(left, (x - reach) >> 8);
            int r = min(right, (x + reach) >> 8);
            include(spans + 2*i, l - w, r + w, shade);
        }
    }

    // Rebuild in mesh order. A chain of pivot joints cannot cast on its
    // own, and shared branches contribute at most one sweep per bone.
    void Silhouette::rasterize(const Joint* joints, int count, uint8_t* partnerLinks)
    {
        // Model sorting has returned. No GPU or GTE submissions occur
        // during this rebuild, so borrow its fast 1 KiB scratchpad until
        // the active rows have been copied back to their owner.
        static_assert(sizeof(Silhouette) <= sizeof(SCRATCHPAD));
        static_assert(alignof(Silhouette) <= alignof(decltype(SCRATCHPAD)));
        auto* work = new (&SCRATCHPAD) Silhouette;
        unsigned linked = 0;
        for (int i = 0; i < count; ++i) {
            auto& joint = joints[i];
            if (!joint.opacity || (joint.link & Joint::pivot)) continue;
            work->cover(joint.x, joint.y, joint.w, joint.h, joint.opacity);
            int child = i;
            while (!(linked & (1u << child))) {
                linked |= 1u << child;
                int parent = (joints[child].link & 31) - 1;
                if (parent < 0) break;
                work->sweep(joints[parent], joints[child]);
                child = parent;
            }
        }
        work->keepBody();
        if (partnerLinks) work->connectLimbs(partnerLinks);
        begin = work->begin;
        end = work->end;
        for (int i = begin; i < end; ++i)
            spans[i] = work->spans[i];
        new (&SCRATCHPAD) decltype(SCRATCHPAD);
    }

    // Only a complete equal key can bypass rasterization. Every byte of
    // the two aligned words participates, including the parent and fade.
    bool Pose::changed(Joint* saved, const Joint* next, int size)
    {
        bool dirty = count != size;
        for (int i = 0; i < size; ++i) {
            if (!dirty) {
                if (__builtin_bit_cast(uint64_t, saved[i]) == __builtin_bit_cast(uint64_t, next[i])) continue;
                dirty = true;
            }
            saved[i] = next[i];
        }
        count = size;
        if (dirty) ++misses;
        else ++hits;
        return dirty;
    }
}
