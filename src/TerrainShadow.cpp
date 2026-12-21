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

    uint32_t pair(int x, int y)
    {
        return static_cast<uint16_t>(x) | (static_cast<uint32_t>(y) << 16);
    }
}

namespace TerrainShadow
{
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
            measurePart(*mesh, center, instanceId < 2);
        }
    }

    bool draw(Entity& entity, const POLY_FT4& anchor, bool mirror)
    {
        if (GAME_STATE != 0 || (POLLED_INPUT & InputButtons::BUTTON_R2) || entity.flatSprite != 0xFF)
            return false;
        int detail = &entity == ENTITY_TABLE.tamer ? 8 :
                     &entity == ENTITY_TABLE.partner ? light.detail : light.npcDetail;
        // The legacy blob ignores ledges. Suppress it when no projected
        // coverage is available on an outlined floor.
        auto material = IceSurface::interior();
        bool omitBlob = material == IceSurface::Material::Dry;
        // Five actors can exceed one field frame through draw 56 on entry.
        // Keep the reflection or blob until the three-second counter saturates.
        if (!detail || light.age <= 2 || (light.visible >= 5 && light.age < 60)) return omitBlob;
        auto index = ENTITY_TABLE.getEntityIndex(&entity);
        if (!index.has_value() || owners[*index] != &entity || types[*index] != entity.type) return omitBlob;
        auto* base = static_cast<uint32_t*>(libgs_GsGetWorkBase());
        auto* end = GS_WORK_BASES[ACTIVE_FRAMEBUFFER] + sizeof(GS_WORK_BASES[0]);
        if (reinterpret_cast<uint8_t*>(base) > end - 4 * half * 48 - 1024) return omitBlob;

        const int footX = (anchor.x0 + anchor.x3) >> 1;
        const int footY = (anchor.y0 + anchor.y3) >> 1;
        const int floor = entity.posData->location.y;
        const auto& root = entity.posData->location;
        Floor boundary[half * 2];
        clipFloor(boundary, root, footY - half, footX);
        bool shore = material == IceSurface::Material::Water;
        int strength = light.strength * detail / 8;
        if (material == IceSurface::Material::Ice && IceSurface::reflective(footX, footY))
            strength = (strength * 3) / 4;
        auto& view = libgs_REFERENCE_MATRIX;
        int pitch = max(abs(view.m10), abs(view.m12)) + (min(abs(view.m10), abs(view.m12)) >> 1);
        bool split = light.visible < 4 && light.detail >= 5;
        int minimum = light.visible >= 5 ? 35 : light.visible >= 4 ? 26 : 1;
        Silhouette shadow;
        int count = min(limit, getDigimonData(entity.type)->boneCount);
        // The tamer has two root nodes, a torso, head, two three-part
        // arms, an unmeshed pelvis and two three-part legs.
        Joint joints[17];
        bool player = split && entity.type == DigimonType::TAMER && count == 17;
        for (int i = 0; i < count; ++i) {
            if (player) joints[i].opacity = 0;
            auto& center = SHADOW_PARTS[*index][i].center;
            uint16_t shape = center.pad;
            int radius = shape & 511;
            if (radius < minimum) continue;
            auto& world = entity.posData[i].posMatrix.work;
            int offset = split && !player ? (shape >> 11) * 4 : 0;
            int axis = (shape >> 9) & 3;
            // A split part uses narrower samples, tapering toward the tip.
            // Transform both through the current pose before floor projection.
            radius -= offset >> 1;
            for (int j = 0; j <= (offset != 0); ++j) {
                alignas(4) SVector sample = center;
                if (offset) {
                    int direction = center[axis] < 0 ? -offset : offset;
                    sample[axis] += j ? direction : -direction;
                    if (j) radius -= radius / 6;
                }
                Vector p;
                libgte_ApplyMatrix(&world, &sample, &p);
                int height = max(0, floor - world.t[1] - p.y);
                // High and outlying meshes contribute progressively less than
                // grounded parts. This keeps extended wings from painting a disk.
                int x = world.t[0] + p.x;
                int z = world.t[2] + p.z;
                int reach = max(abs(x - root.x), abs(z - root.z));
                int weight = 256 - (max(0, height - 80) >> 1) - (max(0, reach - 100) >> 1);
                int opacity = (strength * weight) >> 8;
                if (opacity < 8) continue;
                x += (height * light.x) >> 8;
                z += (height * light.z) >> 8;
                auto screen = getMapPosition(x, floor, z);
                if (screen.depth <= 0) continue;
                int w = min(24, 1 + radius * static_cast<int>(VIEWPORT_DISTANCE) / screen.depth);
                w = max(1, (w * (256 + weight) + 256) >> 9);
                int h = max(1, (w * pitch + 2048) >> 12);
                int row = screen.screenY - footY + half;
                if (abs(screen.screenX - footX) > 80) continue;
                shadow.cover(screen.screenX, row, w, h, opacity);
                if (player) {
                    auto& joint = joints[i];
                    joint.x = screen.screenX;
                    joint.y = row;
                    joint.w = w;
                    joint.h = h;
                    joint.opacity = opacity;
                    int parent = DIGIMON_SKELETONS[0][i].parent;
                    if (parent == 10) parent = 2; // Join thighs to the torso.
                    if (parent >= 0 && parent < i && joints[parent].opacity)
                        shadow.sweep(joints[parent], joint);
                }
            }
        }

        if (split && *index < 2) shadow.keepBody();

        // Rows of a separate platform can be closest to the same X but
        // disconnected from the feet. Stop at the first break on each side.
        if (omitBlob) {
            for (int i = half; 2 * i > shadow.begin; --i) {
                if (boundary[i-1].left >= boundary[i].right || boundary[i].left >= boundary[i-1].right) {
                    shadow.begin = 2 * i;
                    break;
                }
            }
            for (int i = half + 1; 2 * i < shadow.end; ++i) {
                if (boundary[i-1].left >= boundary[i].right || boundary[i].left >= boundary[i-1].right) {
                    shadow.end = 2 * i;
                    break;
                }
            }
        }

        // Stay within the command FIFO even during heavy drawing. Each link
        // holds a soft edge, core and soft edge and restores the standard shadow page.
        auto* bucket = ACTIVE_ORDERING_TABLE->origin + (mirror ? 127 : 4093);
        uint32_t* out = base;
        auto flush = [&]() {
            *out++ = 0xE10000DD;
            *base = static_cast<uint32_t>(out - base - 1) << 24;
            libgpu_AddPrim(bucket, base);
            base = out;
        };
        for (int i = shadow.begin; i < shadow.end; ++i) {
            auto& span = shadow.spans[i];
            if (!span.opacity) continue;
            int l = max(span.left, boundary[i >> 1].left);
            int r = min(span.right, boundary[i >> 1].right);
            if (l >= r) continue;
            int y = footY + (i >> 1) - half;
            if (shore) {
                int dx = MAP_WIDTH * 64;
                auto water = IceSurface::span(footX + dx, y + MAP_HEIGHT * 64, l + dx, r + dx);
                if (water.right > water.left) {
                    if (footX + dx < (water.left + water.right) / 2) r = water.left - dx;
                    else l = water.right - dx;
                }
                if (l >= r) continue;
            }
            ++out;
            *out++ = 0xE1000040;
            auto strip = [&](int x, int width, int tone) {
                *out++ = 0x62000000 | tone * 0x010101;
                *out++ = pair(x, y);
                *out++ = pair(width, 1);
            };
            int width = r - l;
            int edge = (width >= 3) + (width >= 8) + (width >= 13);
            Strip tone{span.opacity, span.opacity >> 1, edge};
            if (omitBlob) shadeFloor(tone, l, r, y);
            if (tone.edge) {
                strip(l, tone.edge, tone.rim);
                strip(r - tone.edge, tone.edge, tone.rim);
            }
            strip(l + tone.edge, width - 2 * tone.edge, tone.core);
            flush();
        }
        libgs_GsSetWorkBase(out);
        return true;
    }
}
