#include "TerrainShadow.hpp"

#include "Math.hpp"

namespace TerrainShadow
{
    namespace
    {
        // Keep the intervals ordered. If a third separate part arrives,
        // keep the two strongest instead of drawing across a wide gap.
        void include(Span& a, Span& b, int l, int r, int8_t opacity)
        {
            Span part{static_cast<int16_t>(l), static_cast<int16_t>(r), opacity};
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
            include(spans[2 * j], spans[2 * j + 1], x - r, x + r, shade);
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
            include(spans[2*i], spans[2*i+1], l - w, r + w, shade);
        }
    }

    // Disconnected wing tips can leave dots. Keep the component with the
    // most coverage weighted by opacity. Each span enters the queue once.
    void Silhouette::keepBody()
    {
        static_assert(4 * half <= 256);
        uint8_t order[4 * half];
        int tail = 0;
        int best = 0, first = 0, last = 0;
        for (int i = begin; i < end; ++i) {
            if (spans[i].opacity <= 0) continue;
            int start = tail;
            int score = 0;
            spans[i].opacity = -spans[i].opacity;
            order[tail++] = i;
            for (int head = start; head < tail; ++head) {
                int index = order[head];
                auto& current = spans[index];
                score -= current.score();
                int row = index & ~1;
                for (int next = row - 2; next <= row + 2; next += 4) {
                    if (next < begin || next >= end) continue;
                    for (int j = next; j < next + 2; ++j) {
                        auto& adjacent = spans[j];
                        if (adjacent.opacity <= 0 || adjacent.left > current.right || adjacent.right < current.left)
                            continue;
                        adjacent.opacity = -adjacent.opacity;
                        order[tail++] = j;
                    }
                }
            }
            if (score > best) {
                first = start;
                last = tail;
                best = score;
            }
        }
        for (int i = 0; i < tail; ++i) {
            auto& opacity = spans[order[i]].opacity;
            opacity = i >= first && i < last ? -opacity : 0;
        }
    }

    // Convert a projected radius into the silhouette's vertical extent.
    // Estimate foreshortening from the view's world X and Z components.
    int groundPitch()
    {
        auto& view = libgs_REFERENCE_MATRIX;
        int x = abs(view.m10), z = abs(view.m12);
        return max(x, z) + (min(x, z) >> 1);
    }
}
