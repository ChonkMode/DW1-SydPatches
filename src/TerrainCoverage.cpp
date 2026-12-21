#include "TerrainShadow.hpp"

#include "Math.hpp"

namespace TerrainShadow
{
    namespace
    {
        // Keep the intervals ordered. If a third separate part arrives,
        // keep the two strongest instead of drawing across a wide gap.
        void include(Span& a, Span& b, int l, int r, int16_t opacity)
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

    // On steep light angles the player's joints can separate in projection.
    // Join each interval to a nearby one above it, across at most three
    // missing rows. Insert narrow links before any receiver clipping.
    void Silhouette::joinLimbs()
    {
        for (int i = begin + 2; i < end; ++i) {
            auto part = spans[i];
            if (!part.opacity) continue;
            int row = i & ~1;
            for (int j = row - 2; j >= begin && j >= row - 8; j -= 2) {
                // Two occupied spans leave no room for a vertical link.
                // Allow two extra pixels only on that adjacent row.
                int gap = j == row - 2 && spans[j+1].opacity ? 8 : 6;
                int x = 0, shade = 0;
                for (int k = j; k < j + 2; ++k) {
                    auto& above = spans[k];
                    if (!above.opacity) continue;
                    int l = max(part.left, above.left);
                    int r = min(part.right, above.right);
                    if (l - r >= gap) continue;
                    gap = l - r;
                    x = (l + r) >> 1;
                    shade = min(part.opacity, above.opacity);
                }
                if (!shade) continue;
                if (j == row - 2 && gap <= 0) break;
                int radius = gap > 0 ? 3 + (gap > 5) : min(5, 3 - (gap >> 2));
                for (int k = j+2; k < row || (k == row && j == row-2); k += 2)
                    include(spans[k], spans[k+1], x - radius, x + radius, shade);
                break;
            }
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
}
