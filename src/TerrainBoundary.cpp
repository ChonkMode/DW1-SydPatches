#include "IceSurface.hpp"

#include "Math.hpp"
#include "extern/dw1.hpp"

namespace IceSurface
{
    // A dry record stores first Y, height, payload size and paired
    // fixed-point left/right edges. Index every fourth row so the
    // 256 slots cover up to 1024 pixel rows.
    bool indexDry(const uint8_t* data, int length, uint16_t* index)
    {
        if (data[2] != 1 || data[3] || (length & 3)) return false;
        int y = 0;
        for (int p = 4; p < length; p += 4 + data[p+3]) {
            int end = y + data[p+2];
            if ((data[p] + 256*data[p+1]) != y || end <= y || end > 1024 ||
                (data[p+3] & 7) || p+4+data[p+3] > length)
                return false;
            for (int row = (y+3) >> 2; 4*row < end; ++row) index[row] = p;
            y = end;
        }
        return y == 128 * MAP_HEIGHT;
    }

    // Linear edges stay monotone after rounding. Pick the limiting row
    // from the sign of the slope, reversing the choice for a right edge.
    // An individual scanline uses the same row for both endpoints.
    [[gnu::always_inline]] static inline int endpoint(const uint8_t* p, int first, int last)
    {
        uint32_t word;
        __builtin_memcpy(&word, __builtin_assume_aligned(p, 4), sizeof(word));
        int base = word >> 13;
        int slope = static_cast<int32_t>(word << 19) >> 19;
        return (base + slope * (slope < 0 ? first : last)) >> 8;
    }

    Span drySpan(const uint8_t* run, int x, int y, int left, int right)
    {
        int delta;
        while ((delta = y - run[0] - 256*run[1]) >= run[2]) run += 4 + run[3];
        Span result{0, 0, y + 1};
        int distance = 2048;
        auto* end = run + 4 + run[3];
        for (auto* p = run + 4; p < end; p += 8) {
            int l = endpoint(p, delta, delta), r = endpoint(p+4, delta, delta);
            if (l >= right) break;
            if (r <= left) continue;
            int d = x < l ? l - x : x >= r ? x - r + 1 : 0;
            if (d >= distance) continue;
            result.left = max(l, left);
            result.right = min(r, right);
            distance = d;
            if (d == 0) break;
        }
        return result;
    }

    Span commonFloor(int x, int top, int bottom)
    {
        auto* run = FLOOR_ATLAS.data + FLOOR_ATLAS.index[top >> 2];
        int left = 0, right = MAP_WIDTH * 128;
        while (top < bottom) {
            int y = run[0] + 256 * run[1];
            int end = min(bottom, y + run[2]);
            auto* p = run + 4;
            run = p + run[3];
            if (top >= end) continue;
            int first = top - y, last = end - 1 - y;
            for (; p < run; p += 8) {
                int l = endpoint(p, first, last);
                int r = endpoint(p+4, last, first);
                if (x < l || x >= r) continue;
                left = max(left, l);
                right = min(right, r);
                top = end;
                break;
            }
            // A moving gap may change which interval owns the anchor.
            // Leave that record to the caller's scanline fallback.
            if (p == run) break;
        }
        return {left, right, top};
    }

    Span contactBand(int x, int center, int height)
    {
        int mid = center + MAP_HEIGHT * 64;
        if (mid >= height && mid + height <= MAP_HEIGHT * 128) {
            int origin = MAP_WIDTH * 64;
            auto band = commonFloor(x + origin, mid - height, mid + height);
            if (band.endY == mid + height) {
                band.left -= origin;
                band.right -= origin;
                band.endY -= MAP_HEIGHT * 64;
                return band;
            }
        }
        return {};
    }
}
