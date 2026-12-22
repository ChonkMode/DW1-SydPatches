#include "IceSurface.hpp"
#include "Math.hpp"
#include "extern/dw1.hpp"
#include "extern/libc.hpp"

namespace IceSurface
{
    // Both encodings share the same bounded one-map cache and row index.
    alignas(4) static uint8_t data[capacity];
    static uint16_t index[224];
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

    void load(int id, const unsigned char* src, bool background)
    {
        if (!background) {
            loaded = -1;
            carpetRows = nullptr;
        }
        auto material = lookup(id);
        if (material == Material::Blocked || inBackground(id) != background) return;
        int length = src[0] + 256 * src[1];
        int extra = hasCarpet(id) ? MAP_HEIGHT * 64 : 0;
        if (length < 6 || length + extra > capacity) return;
        memcpy(data, src, length + extra);
        if (material == Material::Dry) {
            if (!indexDry(data, length, index)) return;
        }
        else {
            if (src[2] < 4 || !src[3]) return;
            int y = 0;
            for (int p = 4; p < length; p += data[p + 1] + 2) {
                if (p + 2 > length || p + 2 + data[p + 1] > length || (data[p + 1] & 1)) return;
                for (int i = 0; i < data[p]; ++i) {
                    if (y >= 224) return;
                    index[y++] = p;
                }
            }
            if (y != (128 * MAP_HEIGHT + data[2] - 1) / data[2]) return;
        }
        loaded = id;
        carpetRows = extra ? data + length : nullptr;
    }

    // Choose the interval nearest the anchor, never bridge a gap.
    Span span(int x, int y, int left, int right)
    {
        Span result{0, 0, y + 4};
        if (loaded != CURRENT_SCREEN || y < 0 || y >= MAP_HEIGHT * 128) return result;
        if (!data[3]) return drySpan(data + index[y >> 2], x, y, left, right);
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

    Material materialAt(int x, int y)
    {
        x += MAP_WIDTH * 64;
        y += MAP_HEIGHT * 64;
        auto covered = interior();
        if (span(x, y, x, x + 1).right) return covered;
        return covered == Material::Dry ? Material::Blocked : Material::Dry;
    }

    bool reflective(int x, int y) { return mirrors(materialAt(x, y)); }
} // namespace IceSurface
