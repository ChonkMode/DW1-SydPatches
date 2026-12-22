#include "IceSurface.hpp"
#include "Math.hpp"
#include "extern/dw1.hpp"
#include "extern/libc.hpp"

namespace IceSurface
{
    // MAP/TFS reads reuse GENERAL_BUFFER. Keep independent copies of
    // the reflective bands and the vector floor for the current map.
    int floorLoaded = -1;
    alignas(4) static uint8_t data[capacity];
    static uint16_t index[224];
    // The existing index has eleven bits for a byte offset. Record a
    // bounded lookahead in the high five so a reflection need only clip
    // once against a long run of identical wet bands.
    constexpr int offsetBits = 11;
    constexpr int offsetMask = (1 << offsetBits) - 1;
    static_assert(capacity <= offsetMask + 1);
    static int loaded = -1;
    const unsigned char* carpetRows;
    // Two bits per map. Compile the same material rules as the mask builder
    // once, without duplicating a map list at every rendering call site.
    static constexpr auto materials = [] {
        dtl::array<uint8_t, 64> table{};
        for (int id = 0; id < 256; ++id)
            table[id / 4] |= static_cast<int>(maskMaterial(id)) << (2 * (id % 4));
        return table;
    }();

    static Material lookup(uint8_t id)
    {
        return static_cast<Material>((materials[id >> 2] >> (2 * (id & 3))) & 3);
    }

    Material interior() { return lookup(CURRENT_SCREEN); }

    static bool mirrors(Material m) { return m == Material::Ice || m == Material::Water; }

    // The loader already checked the map list and the span table. Until
    // both are ready, leave the original draw order and shadows in place.
    bool active() { return loaded == CURRENT_SCREEN && mirrors(interior()); }

    // The builder chooses the larger of the available MAP and TFS
    // sector tails after reserving the existing reflection data.
    static constexpr uint8_t backgroundFloors[] = {
#include "../compiled/floor-locations.inc"
    };
    static_assert(sizeof(backgroundFloors) == 32);

    void load(int id, const unsigned char* src, bool background)
    {
        if (!background) {
            loaded = -1;
            floorLoaded = -1;
            carpetRows = nullptr;
        }
        if (!fieldMap(id)) return;
        if (mirrors(lookup(id)) && inBackground(id) == background) {
            int length = src[0] + 256 * src[1];
            if (length < 6 || length > capacity || src[2] < 4 || !src[3]) return;
            memcpy(data, src, length);
            int y = 0;
            for (int p = 4; p < length; p += data[p + 1] + 2) {
                if (p + 2 > length || p + 2 + data[p + 1] > length || (data[p + 1] & 1)) return;
                for (int i = 0; i < data[p]; ++i) {
                    if (y >= 224) return;
                    index[y++] = p | (min(31, data[p] - i) << offsetBits);
                }
            }
            if (y != (128 * MAP_HEIGHT + data[2] - 1) / data[2]) return;
            loaded = id;
            src += length;
        }
        if (((backgroundFloors[id / 8] >> (id % 8)) & 1) != background) return;
        int length = src[0] + 256 * src[1];
        int extra = hasCarpet(id) ? MAP_HEIGHT * 64 : 0;
        if (length < 8 || length + extra > floorCapacity) return;
        auto& atlas = FLOOR_ATLAS;
        memcpy(atlas.data, src, length + extra);
        if (!indexDry(atlas.data, length, atlas.index)) return;
        floorLoaded = id;
        carpetRows = extra ? atlas.data + length : nullptr;
    }

    // Choose the interval nearest the anchor, never bridge a gap.
    Span span(int x, int y, int left, int right)
    {
        if (loaded != CURRENT_SCREEN || static_cast<unsigned>(y) >= MAP_HEIGHT * 128u)
            return {0, 0, y + 4};
        Span result{};
        int row = y / data[2];
        int entry = index[row];
        result.endY = (row + (entry >> offsetBits)) * data[2];
        auto* p = data + (entry & offsetMask);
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

    bool reflective(int x, int y)
    {
        x += MAP_WIDTH * 64;
        y += MAP_HEIGHT * 64;
        return span(x, y, x, x + 1).right != 0;
    }
} // namespace IceSurface
