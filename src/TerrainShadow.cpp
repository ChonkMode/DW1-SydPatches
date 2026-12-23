#include "TerrainShadow.hpp"

#include "Helper.hpp"
#include "IceSurface.hpp"
#include "Math.hpp"

namespace
{
    using namespace TerrainShadow;
    // Share the previous ten model slots between both travelers and a
    // tagged NPC page. Four or more visible actors use no NPC geometry.
    struct Storage
    {
        TerrainShadow::Pose poses[2];
        int npc;
        Part models[3][limit];
        TerrainShadow::Joint keys[playerBones + limit];
        TerrainShadow::Silhouette casts[2];
    };
    extern "C" Storage SHADOW_PARTS;
    static_assert(sizeof(Storage) <= 2560);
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
        if (instanceId >= 2) {
            // Refresh a borrowed proxy on demand, even if this actor
            // replaces another instance of the same species and address.
            SHADOW_PARTS.npc = -1;
            return;
        }
        SHADOW_PARTS.poses[instanceId] = {0, 0, 0, -1};
        if (!simple(entity.type)) {
            int count = min(limit, getDigimonData(entity.type)->boneCount);
            measureModel(SHADOW_PARTS.models[instanceId], entity, instanceId == 1, count);
        }
    }

    bool draw(Entity& entity, const POLY_FT4& anchor, bool mirror)
    {
        if (!usesMapLighting() || (POLLED_INPUT & InputButtons::BUTTON_R2) || entity.flatSprite != 0xFF)
            return false;
        // The legacy blob ignores ledges. Suppress it when no projected
        // coverage is available on an outlined floor.
        auto material = IceSurface::interior();
        bool omitBlob = material == IceSurface::Material::Dry;
        auto index = ENTITY_TABLE.getEntityIndex(&entity);
        if (!index.has_value() || owners[*index] != &entity || types[*index] != entity.type) return omitBlob;
        bool traveler = *index < 2;
        int detail = traveler ? light.detail : light.npcDetail;
        if (!detail) return omitBlob;
        auto* base = static_cast<uint32_t*>(libgs_GsGetWorkBase());
        auto* end = GS_WORK_BASES[ACTIVE_FRAMEBUFFER] + sizeof(GS_WORK_BASES[0]);
        // Each row can submit two 12-word links. NPCs may sort ahead of
        // either traveler, so leave both maximum casts in the arena.
        constexpr int castBytes = 4 * half * 48;
        int reserve = traveler ? castBytes : 3 * castBytes;
        if (reinterpret_cast<uint8_t*>(base) > end - reserve - 1024) return omitBlob;

        const int footX = (anchor.x0 + anchor.x3) >> 1;
        const int footY = (anchor.y0 + anchor.y3) >> 1;
        const int floor = entity.posData->location.y;
        const auto& root = entity.posData->location;
        bool shore = material == IceSurface::Material::Water;
        int strength = (light.strength * detail) >> 3;
        // MAYO10's surf is resolved in 127. At 126 the cast follows
        // those patches but still precedes the mask reset (LIFO).
        int depth = mirror ? (CURRENT_SCREEN == 8 ? 126 : 127) : 4093;
        auto* bucket = ACTIVE_ORDERING_TABLE->origin + depth;
        bool ice = material == IceSurface::Material::Ice;
        if (!traveler && ice && light.visible >= 5) return false;
        if (ice && IceSurface::reflective(footX, footY)) strength = (strength * 3) >> 2;
        // Only NPCs shed articulation in a crowd. At ledges, on shorelines
        // and on finished floors keep the per-row clip for their contacts.
        bool compact = !traveler && light.visible >= 4;
        if (compact && (ice || material == IceSurface::Material::Ordinary) &&
            crowd(anchor, bucket, base, strength)) return true;
        Silhouette local;
        bool contact = compact || simple(entity.type);
        if (contact) {
            local.contact(anchor, strength);
            if (traveler) ++SHADOW_PARTS.poses[*index].contacts;
        }
        int pitch = contact ? 0 : groundPitch();
        auto* model = getDigimonData(entity.type);
        int count = contact ? 0 : min(limit, model->boneCount);
        int slot = min(2, *index);
        if (slot == 2 && count && SHADOW_PARTS.npc != *index) {
            measureModel(SHADOW_PARTS.models[slot], entity, false, count);
            SHADOW_PARTS.npc = *index;
        }
        Joint joints[limit]{};
        bool player = *index == 0 && count == playerBones;
        bool partner = *index == 1 && !contact;
        bool posed = player || partner;
        for (int i = 0; i < count; ++i) {
            auto& center = SHADOW_PARTS.models[slot][i].center;
            uint16_t shape = center.pad;
            int radius = shape & 511;
            // Meshless pivots carry the pose between branches, e.g. the
            // partner's pelvis and shoulders. Never draw them on their own.
            bool pivot = !radius && partner && i != 0;
            if (!pivot && !radius) continue;
            if (pivot) radius = 28;
            else if (partner) radius -= shape >> 9;
            auto& world = entity.posData[i].posMatrix.work;
            Vector p;
            libgte_ApplyMatrix(&world, &center, &p);
            int height = max(0, floor - world.t[1] - p.y);
            int x = world.t[0] + p.x;
            int z = world.t[2] + p.z;
            int reach = max(abs(x - root.x), abs(z - root.z));
            int weight = 256 - (max(0, height - 80) >> 1) - (max(0, reach - 100) >> 1);
            int opacity = (strength * weight) >> 8;
            if (opacity < 8) continue;
            // Keep contacts grounded. Dim the cast after choosing joints
            // so that twilight cannot disconnect a limb at the cutoff.
            opacity -= (opacity * min(height, light.moon)) >> 8;
            if (partner) height = partnerHeight(height, reach, weight, opacity, model->radius);
            x += (height * light.x) >> 8;
            z += (height * light.z) >> 8;
            auto screen = getMapPosition(x, floor, z);
            int projected = screen.screenX - footX;
            if (screen.depth <= 0 || abs(projected) > 80) continue;
            int w = min(24, 1 + radius * static_cast<int>(VIEWPORT_DISTANCE) / screen.depth);
            w = max(1, (w * (256 + weight) + 256) >> 9);
            // Sweeps supply the limb's length. Reduce both the projected
            // cap and shaft thickness, preserving the smallest contacts.
            if (partner && w > 3) w = (3 * w + 2) >> 2;
            int h = max(1, (w * pitch + 2048) >> 12);
            int row = screen.screenY - footY + half;
            if (!posed) {
                local.cover(projected, row, w, h, opacity);
                continue;
            }

            // Keep distant caps but prevent their use as sweep endpoints.
            int parent = DIGIMON_SKELETONS[static_cast<int>(entity.type)][i].parent;
            if (player && parent == 10) parent = 2; // Tamer thighs join the torso.
            int link = pivot ? Joint::pivot : 0;
            if (partner && weight < 128) link |= Joint::isolated;
            else if (parent >= 0 && parent < i && joints[parent].opacity &&
                     !(joints[parent].link & Joint::isolated))
                link |= parent + 1;
            auto& joint = joints[i];
            joint.x = projected;
            joint.y = row;
            joint.w = w;
            joint.h = h;
            joint.opacity = opacity;
            joint.link = link;
        }

        auto& shadow = posed ? SHADOW_PARTS.casts[slot] : local;
        if (posed) {
            auto* saved = SHADOW_PARTS.keys + slot * playerBones;
            if (SHADOW_PARTS.poses[slot].changed(saved, joints, count)) {
                // Posed casts live in the cache. Reuse the unused local
                // silhouette as scratch only while rebuilding a partner.
                static_assert(sizeof(local) >= maxLinkBytes);
                shadow.rasterize(joints, count, partner ? reinterpret_cast<uint8_t*>(&local) : nullptr);
            }
        }
        // Never cache the receiver, clipped range or emitted commands.
        int first = shadow.begin;
        int last = shadow.end;
        Floor boundary[half * 2];
        bool clipped = clipFloor(boundary, footY - half, footX, shadow);

        // Rows of a separate platform can be closest to the same X but
        // disconnected from the feet. Stop at the first break on each side.
        for (int i = half; clipped && 2 * i > first; --i) {
            if (boundary[i-1].left >= boundary[i].right || boundary[i].left >= boundary[i-1].right) {
                first = 2 * i;
                break;
            }
        }
        for (int i = half + 1; clipped && 2 * i < last; ++i) {
            if (boundary[i-1].left >= boundary[i].right || boundary[i].left >= boundary[i-1].right) {
                last = 2 * i;
                break;
            }
        }

        // Stay within the command FIFO even during heavy drawing. Each link
        // holds a soft edge, core and soft edge and restores the standard shadow page.
        uint32_t* out = base;
        auto flush = [&]() {
            *out++ = 0xE10000DD;
            *base = static_cast<uint32_t>(out - base - 1) << 24;
            libgpu_AddPrim(bucket, base);
            base = out;
        };
        for (int i = first; i < last; ++i) {
            auto& span = shadow.spans[i];
            if (!span.opacity) continue;
            int l = footX + span.left, r = footX + span.right;
            if (clipped) {
                l = max(l, boundary[i >> 1].left);
                r = min(r, boundary[i >> 1].right);
                if (l >= r) continue;
            }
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
            if (light.moon) moonEdge(tone, width);
            if (omitBlob) shadeFloor(tone, l, r, y);
            if (partner) {
                // A dim joint still needs one step of five-bit coverage.
                tone.core = max(tone.core, 8);
                tone.edge = min(tone.edge, span.edgeLimit);
            }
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
