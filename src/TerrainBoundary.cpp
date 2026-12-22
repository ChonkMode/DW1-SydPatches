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

    static int endpoint(const uint8_t* p, int delta)
    {
        uint32_t word;
        __builtin_memcpy(&word, __builtin_assume_aligned(p, 4), sizeof(word));
        int base = word >> 13;
        int slope = static_cast<int32_t>(word << 19) >> 19;
        return (base + slope * delta) >> 8;
    }

    Span drySpan(const uint8_t* run, int x, int y, int left, int right)
    {
        int delta;
        while ((delta = y - run[0] - 256*run[1]) >= run[2]) run += 4 + run[3];
        Span result{0, 0, y + 1};
        int distance = 2048;
        auto* end = run + 4 + run[3];
        for (auto* p = run + 4; p < end; p += 8) {
            int l = endpoint(p, delta), r = endpoint(p+4, delta);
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
}
