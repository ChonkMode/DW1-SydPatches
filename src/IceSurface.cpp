#include "IceSurface.hpp"
#include "Math.hpp"
#include "extern/dw1.hpp"
#include "extern/libc.hpp"

namespace IceSurface
{
    // Cache the current map only. Each row is a run count, a byte count,
    // then pairs of half-open X bounds in background coordinates.
    static uint8_t data[capacity];
    static uint16_t index[224];
    static int loaded = -1;

    // The loader already checked the map list and the span table. Until
    // both are ready, leave the original draw order and shadows in place.
    bool active() { return loaded == CURRENT_SCREEN; }

    void load(int id, const unsigned char* src, bool background)
    {
        if (!background) loaded = -1;
        if (!supported(id) || inBackground(id) != background) return;
        int length = src[0] + 256 * src[1];
        if (length < 6 || length > static_cast<int>(sizeof(data)) || src[2] < 4 || !src[3]) return;
        memcpy(data, src, length);
        int y = 0;
        for (int p = 4; p < length; p += data[p + 1] + 2) {
            if (p + 2 > length || p + 2 + data[p + 1] > length || (data[p + 1] & 1)) return;
            for (int i = 0; i < data[p]; ++i) {
                if (y >= 224) return;
                index[y++] = p;
            }
        }
        if (y == (128 * MAP_HEIGHT + data[2] - 1) / data[2]) loaded = id;
    }

    // Choose the interval nearest the anchor, never bridge a gap.
    Span span(int x, int y, int left, int right)
    {
        Span result{0, 0, y + 4};
        if (loaded != CURRENT_SCREEN || y < 0 || y >= MAP_HEIGHT * 128) return result;
        int row = y / data[2];
        result.endY = (row + 1) * data[2];
        auto* p = data + index[row];
        int distance = 2048;
        for (int j = 2; j < 2 + p[1]; j += 2) {
            int l = p[j] * data[3], r = p[j + 1] * data[3];
            if (l >= right) break;
            if (r <= left) continue;
            int d = x < l ? l - x : x >= r ? x - r + 1 : 0;
            if (d >= distance) continue;
            result.left = l > left ? l : left;
            result.right = r < right ? r : right;
            distance = d;
        }
        return result;
    }

    // Coalesce equal spans. A 48-row footprint touches at most thirteen
    // four-pixel bands, even when it starts partway through the first.
    int bands(const Region& box, Region* out)
    {
        int n = 0;
        int dx = MAP_WIDTH * 64, dy = MAP_HEIGHT * 64;
        int center = (box.left + box.right) / 2 + dx;
        for (int top = box.top; top < box.bottom;) {
            auto span = IceSurface::span(center, top + dy, box.left + dx, box.right + dx);
            int bottom = min(box.bottom, span.endY - dy);
            int l = span.left - dx, r = span.right - dx;
            if (l < r) {
                if (n && out[n-1].bottom == top && out[n-1].left == l && out[n-1].right == r)
                    out[n-1].bottom = bottom;
                else
                    out[n++] = {l, top, r, bottom};
            }
            top = bottom;
        }
        return n;
    }

    int coverage(int map, int x, int y)
    {
        if (map == 133 || map == 135) {
            int amount = 32 + (snow(map, x, y) * 5 >> 2);
            if (amount <= 32) return amount < 0 ? 0 : amount;
            if (span(x, y, x, x + 1).right == 0) return 0;
            return amount > 64 ? 64 : amount;
        }
        return span(x, y, x, x + 1).right ? 64 : 0;
    }
} // namespace IceSurface
