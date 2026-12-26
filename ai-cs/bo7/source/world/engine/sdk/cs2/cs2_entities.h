#pragma once
#include "cs2_offsets.h"
#include "../../../../utility/kernel/comm.h"
#include "../../../../utility/math/vec.h"
#include <array>
#include <cstdint>
#include <cstring>

// ── CTransform (format kosci w CS2) ─────────────────────────────────────────
// Pozycja (x,y,z,w=1.0) = 16 bajtow PIERWSZA, potem kwaternion (qx,qy,qz,qw) = 16 bajtow
// Razem 32 bajty na kosc
struct BoneMatrix { float m[3][4]; }; // zostaje dla kompatybilnosci z chain debuggerem

struct CTransform {
    float x, y, z, w;   // pozycja w world space (w=1.0 = scale)
    float qx, qy, qz, qw; // kwaternion rotacji (ignorujemy)
};
static_assert(sizeof(CTransform) == 32, "CTransform must be 32 bytes");

static constexpr int BONE_COUNT = 28;

// path:
//   pawn + 0x30  -> deref -> CBodyComponentSkeletonInstance*
//   +0x80        -> inline CSkeletonInstance (brak deref)
//   +0x140       -> inline CModelState       (brak deref)
//   +0x80        -> deref -> float matrix3x4[]
inline bool get_bone_pos(uintptr_t pawn, int boneIdx, Vector3& out) {
    uintptr_t bodyComp = mem::read<uintptr_t>(pawn + cs2off::m_CBodyComponent);
    if (!bodyComp) return false;
    uintptr_t boneArr = mem::read<uintptr_t>(
        bodyComp
        + cs2off::m_skeletonInstance
        + cs2off::m_modelState_in_skel
        + cs2off::m_boneArray
    );
    if (!boneArr) return false;
    CTransform ct{};
    slime::rpm(boneArr + (uintptr_t)boneIdx * sizeof(CTransform), &ct, sizeof(CTransform));
    out = { ct.x, ct.y, ct.z };
    return (out.x != 0.f || out.y != 0.f || out.z != 0.f);
}

struct CS2Player {
    bool      valid       = false;
    bool      isAlive     = false;
    bool      isScoped    = false;
    bool      isVisible   = false;
    bool      bonesValid  = false;
    int       team        = 0;
    int       health      = 0;
    int       armor       = 0;
    uint64_t  steamId64   = 0;
    float     distance    = 0.f;
    Vector3   origin      = {};
    Vector3   headPos     = {};          // z kości head (bone 6), fallback origin+64
    Vector3   bonePos[BONE_COUNT] = {};  // wszystkie kości do skeletu
    char      name[128]   = {};
    uintptr_t pawnPtr     = 0;
};

// ─────────────────────────────────────────────────────────────────────────────
inline uintptr_t cs2_get_entity(uintptr_t entitySystem, int index) {
    uintptr_t list_entry = mem::read<uintptr_t>(
        entitySystem + 0x10 + (uintptr_t)(index >> 9) * 0x8
    );
    if (!list_entry) return 0;
    return mem::read<uintptr_t>(list_entry + (uintptr_t)(index & 0x1FF) * 0x70);
}

inline void cs2_read_players(std::array<CS2Player, 64>& out, Vector3 localPos) {
    uintptr_t entitySystem = mem::read<uintptr_t>(slime::base + cs2off::dwEntityList);
    if (!entitySystem) return;

    for (int i = 1; i <= 64; i++) {
        CS2Player& p = out[i - 1];
        p = {};

        int ctrlIdx = i & 0x7FFF;

        uintptr_t ctrl = cs2_get_entity(entitySystem, ctrlIdx);
        if (!ctrl) continue;

        uint32_t pawnHandle = mem::read<uint32_t>(ctrl + cs2off::m_hPlayerPawn);
        if (!pawnHandle || pawnHandle == 0xFFFFFFFF) continue;

        int pawnIdx = pawnHandle & 0x7FFF;
        uintptr_t pawnListEntry = mem::read<uintptr_t>(
            entitySystem + 0x10 + (uintptr_t)(pawnIdx >> 9) * 0x8
        );
        if (!pawnListEntry) continue;
        uintptr_t pawn = mem::read<uintptr_t>(
            pawnListEntry + (uintptr_t)(pawnIdx & 0x1FF) * 0x70
        );
        if (!pawn) continue;

        uint8_t lifeState = mem::read<uint8_t>(pawn + cs2off::m_lifeState);
        p.health = mem::read<int>(pawn + cs2off::m_iHealth);
        if (lifeState != 0 || p.health <= 0 || p.health > 100) continue;

        p.isAlive = true;
        p.team    = mem::read<int>(pawn + cs2off::m_iTeamNum);
        p.armor   = mem::read<int>(ctrl + cs2off::m_iPawnArmor);

        uintptr_t sceneNode = mem::read<uintptr_t>(pawn + cs2off::m_pGameSceneNode);
        if (!sceneNode) continue;
        p.origin = mem::read<Vector3>(sceneNode + cs2off::m_vecAbsOrigin);

        // ── Kości: CTransform (pos x,y,z,w + quat qx,qy,qz,qw = 32B/kosc) ──
        {
            uintptr_t bodyComp = mem::read<uintptr_t>(pawn + cs2off::m_CBodyComponent);
            if (bodyComp) {
                uintptr_t boneArr = mem::read<uintptr_t>(
                    bodyComp
                    + cs2off::m_skeletonInstance
                    + cs2off::m_modelState_in_skel
                    + cs2off::m_boneArray
                );
                if (boneArr && slime::valid_address(boneArr)) {
                    CTransform bones[BONE_COUNT]{};
                    if (slime::rpm(boneArr, bones, sizeof(bones))) {
                        for (int b = 0; b < BONE_COUNT; b++) {
                            p.bonePos[b] = { bones[b].x, bones[b].y, bones[b].z };
                        }
                        const Vector3& h = p.bonePos[cs2off::BONE_HEAD];
                        const float zDiff = h.z - p.origin.z;
                        // HEAD musi byc 30-100 jednostek powyzej nog
                        if ((h.x != 0.f || h.y != 0.f || h.z != 0.f)
                            && zDiff > 30.f && zDiff < 100.f) {
                            p.headPos    = h;
                            p.bonesValid = true;
                        }
                    }
                }
            }
        }
        // Fallback jesli kosci nie dzialaja
        if (!p.bonesValid)
            p.headPos = { p.origin.x, p.origin.y, p.origin.z + 72.f };

        p.isScoped  = mem::read<bool>(pawn + cs2off::m_bIsScoped);
        p.distance  = localPos.distance_to(p.origin) * 0.0254f;
        p.steamId64 = mem::read<uint64_t>(ctrl + cs2off::m_steamID);
        p.pawnPtr   = pawn;

        // visibility: m_entitySpottedState + m_bSpotted
        p.isVisible = mem::read<bool>(pawn + cs2off::m_entitySpottedState + cs2off::m_bSpotted);

        slime::rpm(ctrl + cs2off::m_iszPlayerName, p.name, 127);
        p.name[127] = '\0';

        p.valid = true;
    }
}
