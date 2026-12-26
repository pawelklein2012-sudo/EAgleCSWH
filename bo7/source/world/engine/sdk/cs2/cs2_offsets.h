#pragma once
#include <cstdint>

namespace cs2off {
    // ── client.dll global offsets ──────────────────────────────────────────
    constexpr uintptr_t dwEntityList            = 0x254FE70;
    constexpr uintptr_t dwLocalPlayerPawn       = 0x23A5238;
    constexpr uintptr_t dwLocalPlayerController = 0x237FB70;
    constexpr uintptr_t dwViewMatrix            = 0x23AA340;
    constexpr uintptr_t dwViewAngles            = 0x23BAE18; // QAngle direct
    constexpr uintptr_t dwCSGOInput             = 0x23BA790; // ptr
    constexpr uintptr_t dwGlowManager           = 0x23A1708;
    constexpr uintptr_t dwAttack                = 0x209DF80; // buttons::attack (int, 0x10001=shooting)

    // ── Bone array path ────────────────────────────────────────────────────
    // pawn + m_CBodyComponent -> deref -> +m_skeletonInstance(inline) -> +m_modelState(inline) -> +0x80 = bone ptr
    constexpr uintptr_t m_CBodyComponent       = 0x30;   // C_BaseEntity -> ptr
    constexpr uintptr_t m_skeletonInstance     = 0x80;   // CBodyComponentSkeletonInstance inline offset
    constexpr uintptr_t m_modelState_in_skel   = 0x140;  // CSkeletonInstance inline offset
    constexpr uintptr_t m_boneArray            = 0x80;   // CModelState -> m_boneTransforms ptr (CUtlVector data ptr)
    // Bone indices CS2 (verified from live bone dump)
    // [0]=pelvis [1-3]=spine [4]=spine1 [5]=spine2 [6]=spine3 [7]=HEAD [8]=neck_back
    // [9-12]=head/neck area [13-16]=arms [17-22]=legs [25-26]=wrists
    constexpr int BONE_HEAD   = 7;  // zd=63.9 - faktyczna glowa (wyzej niz [8] zd=56.8)
    constexpr int BONE_NECK   = 6;  // zd=60.1 - spine3
    constexpr int BONE_CHEST  = 5;  // zd=54.4 - spine2
    constexpr int BONE_PELVIS = 0;

    // ── C_BaseEntity ───────────────────────────────────────────────────────
    constexpr uintptr_t m_iHealth        = 0x34C;
    constexpr uintptr_t m_iTeamNum       = 0x3E7;
    constexpr uintptr_t m_lifeState      = 0x354;
    constexpr uintptr_t m_pGameSceneNode = 0x330;
    constexpr uintptr_t m_fFlags         = 0x3F4;  // FL_ONGROUND = bit0
    constexpr uintptr_t m_vecAbsVelocity = 0x3F8;
    constexpr uintptr_t m_MoveType       = 0x525;

    // ── CGameSceneNode ─────────────────────────────────────────────────────
    constexpr uintptr_t m_vecAbsOrigin   = 0xC8;
    constexpr uintptr_t m_nodeToWorld    = 0x10;  // matrix3x4 for bones

    // ── C_BasePlayerPawn ───────────────────────────────────────────────────
    constexpr uintptr_t m_vecViewOffset      = 0xE78;  // Vector3 - offset oczu od origin (stojac ~64, kucajac ~46)
    constexpr uintptr_t m_pCameraServices    = 0x1240;
    constexpr uintptr_t m_pMovementServices  = 0x1248;
    constexpr uintptr_t m_pWeaponServices    = 0x1208;
    constexpr uintptr_t m_pAimPunchServices  = 0x14B8;

    // ── EntitySpottedState (visibility) ───────────────────────────────────
    constexpr uintptr_t m_entitySpottedState = 0x1C58; // na C_CSPlayerPawn
    constexpr uintptr_t m_bSpotted           = 0x8;    // bool w EntitySpottedState

    // ── C_CSPlayerPawn ─────────────────────────────────────────────────────
    constexpr uintptr_t m_angEyeAngles       = 0x3340;
    constexpr uintptr_t m_bIsScoped          = 0x1C70;
    constexpr uintptr_t m_iShotsFired        = 0x1C84;  // int — inkrementuje przy kazdym strzale
    constexpr uintptr_t m_flViewmodelFOV     = 0x1BA0;
    constexpr uintptr_t m_flViewmodelOffsetX = 0x1B94;
    constexpr uintptr_t m_flViewmodelOffsetY = 0x1B98;
    constexpr uintptr_t m_flViewmodelOffsetZ = 0x1B9C;

    // ── CCSPlayerBase_CameraServices ───────────────────────────────────────
    constexpr uintptr_t m_iFOV                  = 0x290;
    // viewPunch = to co faktycznie porusza krzyzyk na ekranie
    constexpr uintptr_t m_vecCsViewPunchAngle   = 0x48;  // QAngle w CPlayer_CameraServices

    // ── CCSPlayer_AimPunchServices ─────────────────────────────────────────
    constexpr uintptr_t m_aimPunch_predictable   = 0x50;  // QAngle — SPRAY RECOIL (kumulatywny)
    constexpr uintptr_t m_aimPunch_unpredictable = 0xA4;  // QAngle — random spread
    // m_aimPunchCache = CUtlVector inline na pawnie (NIE przez AimPunchServices ptr)
    // struktura: { uint64 count, uint64 data_ptr }
    // ostatni wpis: data_ptr + (count-1) * 12  (Vec3 = 12 bajtow)
    // to jest KUMULATYWNY punch — delta*2 = kompensacja
    constexpr uintptr_t m_aimPunchCache          = 0x16F0; // inline CUtlVector na C_CSPlayerPawn

    // ── CCSPlayer_MovementServices ─────────────────────────────────────────
    constexpr uintptr_t m_bDucked           = 0x408;
    constexpr uintptr_t m_bDesiresDuck      = 0x415;

    // ── CCSPlayer_WeaponServices ───────────────────────────────────────────
    constexpr uintptr_t m_hActiveWeapon     = 0x60;  // handle

    // ── CBasePlayerController ─────────────────────────────────────────────
    constexpr uintptr_t m_iszPlayerName     = 0x6F4;
    constexpr uintptr_t m_steamID           = 0x780;

    // ── CCSPlayerController ───────────────────────────────────────────────
    constexpr uintptr_t m_bPawnIsAlive      = 0x91C;
    constexpr uintptr_t m_iPawnHealth       = 0x920;
    constexpr uintptr_t m_iPawnArmor        = 0x924;
    constexpr uintptr_t m_hPlayerPawn       = 0x914;

    // ── C_EconEntity (skinchanger) ─────────────────────────────────────────
    constexpr uintptr_t m_nFallbackPaintKit = 0x1680;
    constexpr uintptr_t m_flFallbackWear    = 0x1688;
    constexpr uintptr_t m_nFallbackSeed     = 0x1684;
    constexpr uintptr_t m_nFallbackStatTrak = 0x168C;
}
