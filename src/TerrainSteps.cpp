#include "TerrainShadow.hpp"

#include "Math.hpp"

namespace TerrainShadow
{
    // Disconnected wing tips can leave dots. Keep the component with the
    // most coverage weighted by opacity. Each span enters the queue once.
    void Silhouette::keepBody()
    {
        // A single overlapping chain needs no component search.
        int i = begin;
        for (; i < end; i += 2) {
            auto& row = spans[i];
            if (!row.opacity || spans[i+1].opacity ||
                (i != begin && (spans[i-2].right < row.left || spans[i-2].left > row.right))) break;
        }
        if (i == end) return;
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
