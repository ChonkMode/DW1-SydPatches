#include "TerrainShadow.hpp"

#include "Helper.hpp"
#include "IceSurface.hpp"
#include "Math.hpp"

namespace
{
    // One proxy per animated mesh. The model loader refreshes the slot before
    // rendering, so the table needs no disk storage or startup initializer.
    struct Part
    {
        SVector center;
    };
    constexpr int limit = 32;
    extern "C" Part SHADOW_PARTS[10][limit];
    static_assert(sizeof(SHADOW_PARTS) == 2560);
    Entity* owners[10];
    DigimonType types[10];
    bool playerOnly;

    struct Ray
    {
        int x, z, strength;
    };

    Ray light()
    {
        int peak = 0;
        int x = 0, z = 0;
        for (const auto& l : LIGHT_DATA) {
            int energy = l.r + 2 * l.g + l.b;
            if (l.y <= 0 || energy <= peak) continue;
            peak = energy;
            x = (l.x * 256) / l.y;
            z = (l.z * 256) / l.y;
        }
        // Art direction for light rigs that project directly behind the actor.
        // Keep the vertical fill compact and preserve the jungle's leftward cast.
        if (abs(x) + abs(z) < 96) x = 128;
        if (CURRENT_SCREEN == 11 || CURRENT_SCREEN == 12) x = -200;
        if (CURRENT_SCREEN == 6 || CURRENT_SCREEN == 8) x = 160;
        if (x == 0 && z == 124) x = 192; // File City outdoor lighting
        return {max(-288, min(x, 288)), max(-256, min(z, 256)), min(56, 24 + (peak >> 4))};
    }

    struct Span
    {
        int16_t left = 1024;
        int16_t right = -1024;
    };

    // Preserve a gap between legs or an outstretched arm and torso. If a
    // third interval arrives, join it to the nearer of the two existing ones.
    struct Row
    {
        Span a, b;
        void include(int l, int r)
        {
            if (l > a.right + 1 && b.left == 1024 && a.left != 1024) {
                b = {static_cast<int16_t>(l), static_cast<int16_t>(r)};
                return;
            }
            if (r < a.left - 1 && b.left == 1024) {
                b = a;
                a = {static_cast<int16_t>(l), static_cast<int16_t>(r)};
                return;
            }
            auto& near = b.left != 1024 && l - a.right > b.left - r ? b : a;
            near.left = min(near.left, l);
            near.right = max(near.right, r);
            if (a.right + 1 >= b.left) {
                a.left = min(a.left, b.left);
                a.right = max(a.right, b.right);
                b = {};
            }
        }
    };

    constexpr int half = 40;

    // Merge overlaps before submission so joints only darken once.
    void cover(Row* rows, int x, int y, int w, int h)
    {
        int start = max(0, y - h);
        int end = min(2 * half, y + h);
        int slope = (w << 7) / h;
        for (int j = start; j < end; ++j) {
            int taper = max(0, abs(2 * (j - y) + 1) - h);
            int r = w - ((slope * taper) >> 8);
            rows[j].include(x - r, x + r);
        }
    }

    uint32_t pair(int x, int y)
    {
        return static_cast<uint16_t>(x) | (static_cast<uint32_t>(y) << 16);
    }
}

namespace TerrainShadow
{
    void beginFrame()
    {
        // The five-actor Ice Sanctuary room exceeded three refreshes. Use
        // renderDigimon's visibility rule once, before either draw path runs.
        // In crowds keep the player's cast and the usual reflections or blobs
        // for everyone else. Never change detail in response to frame timing.
        playerOnly = false;
        if (GAME_STATE != 0 || (POLLED_INPUT & InputButtons::BUTTON_R2)) return;
        int visible = 0;
        for (auto* actor : ENTITY_TABLE.table) {
            if (!actor) continue;
            if (actor->isOnMap == 2 || (actor->isOnMap && actor->isOnScreen)) ++visible;
        }
        playerOnly = visible >= 4;
    }

    void measure(int instanceId, Entity& entity)
    {
        if (instanceId < 0 || instanceId >= 10) return;
        owners[instanceId] = &entity;
        types[instanceId] = entity.type;
        int count = min(limit, getDigimonData(entity.type)->boneCount);
        for (int i = 0; i < count; ++i) {
            auto& center = SHADOW_PARTS[instanceId][i].center;
            center = {};
            auto* mesh = entity.posData[i].obj.tmd;
            if (!mesh || !mesh->n_vert) continue;
            auto* points = reinterpret_cast<const SVector*>(mesh->vert_top);
            auto lo = points[0], hi = points[0];
            for (unsigned j = 1; j < mesh->n_vert; ++j) {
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
            center.pad = (hi.x - lo.x + hi.y - lo.y + hi.z - lo.z) / 6;
        }
    }

    bool draw(Entity& entity, const POLY_FT4& anchor, bool mirror)
    {
        if (GAME_STATE != 0 || (POLLED_INPUT & InputButtons::BUTTON_R2) || entity.flatSprite != 0xFF)
            return false;
        if (playerOnly && &entity != ENTITY_TABLE.tamer) return false;
        auto index = ENTITY_TABLE.getEntityIndex(&entity);
        if (!index.has_value() || owners[*index] != &entity || types[*index] != entity.type) return false;
        auto* base = static_cast<uint32_t*>(libgs_GsGetWorkBase());
        auto* end = GS_WORK_BASES[ACTIVE_FRAMEBUFFER] + sizeof(GS_WORK_BASES[0]);
        if (reinterpret_cast<uint8_t*>(base) > end - 4 * half * 16 - 1024) return false;

        const int footX = (anchor.x0 + anchor.x3) >> 1;
        const int footY = (anchor.y0 + anchor.y3) >> 1;
        const int floor = entity.posData->location.y;
        const auto ray = light();
        auto& view = libgs_REFERENCE_MATRIX;
        int pitch = max(abs(view.m10), abs(view.m12)) + (min(abs(view.m10), abs(view.m12)) >> 1);
        Row rows[half * 2];
        int count = min(limit, getDigimonData(entity.type)->boneCount);
        for (int i = 0; i < count; ++i) {
            auto& center = SHADOW_PARTS[*index][i].center;
            if (!center.pad) continue;
            auto& world = entity.posData[i].posMatrix.work;
            Vector p;
            libgte_ApplyMatrix(&world, &center, &p);
            int height = max(0, floor - world.t[1] - p.y);
            int x = world.t[0] + p.x + ((height * ray.x) >> 8);
            int z = world.t[2] + p.z + ((height * ray.z) >> 8);
            auto screen = getMapPosition(x, floor, z);
            if (screen.depth <= 0) continue;
            int w = min(24, 1 + center.pad * static_cast<int>(VIEWPORT_DISTANCE) / screen.depth);
            int h = max(1, (w * pitch + 2048) >> 12);
            if (abs(screen.screenX - footX) <= 80)
                cover(rows, screen.screenX, screen.screenY - footY + half, w, h);
        }

        bool shore = IceSurface::fishing(CURRENT_SCREEN) || CURRENT_SCREEN == 5 ||
                     CURRENT_SCREEN == 11 || CURRENT_SCREEN == 12;
        int strength = ray.strength;
        if (!shore && IceSurface::reflective(footX, footY)) strength = (strength * 2) / 3;

        // Stay within the command FIFO even during heavy drawing. Each link
        // holds up to three separate rows and restores the standard shadow page.
        auto* bucket = ACTIVE_ORDERING_TABLE->origin + (mirror ? 127 : 4093);
        uint32_t* out = base;
        auto flush = [&]() {
            *out++ = 0xE10000DD;
            *base = static_cast<uint32_t>(out - base - 1) << 24;
            libgpu_AddPrim(bucket, base);
            base = out;
        };
        for (int i = 0; i < 4 * half; ++i) {
            auto& row = rows[i / 2];
            auto span = i % 2 ? row.b : row.a;
            int l = span.left;
            int r = span.right;
            if (l >= r) continue;
            int y = footY + i / 2 - half;
            if (shore) {
                int dx = MAP_WIDTH * 64;
                auto water = IceSurface::span(footX + dx, y + MAP_HEIGHT * 64, l + dx, r + dx);
                if (water.right > water.left) {
                    if (footX + dx < (water.left + water.right) / 2) r = water.left - dx;
                    else l = water.right - dx;
                }
                if (l >= r) continue;
            }
            if (out == base) {
                ++out;
                *out++ = 0xE1000040;
            }
            *out++ = 0x62000000 | strength * 0x010101;
            *out++ = pair(l, y);
            *out++ = pair(r - l, 1);
            if (out == base + 11) flush();
        }
        if (out != base) flush();
        libgs_GsSetWorkBase(out);
        return true;
    }
}
