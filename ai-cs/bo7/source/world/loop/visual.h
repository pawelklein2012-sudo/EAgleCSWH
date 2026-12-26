#pragma once
#include "../engine/sdk/cs2/cs2_entities.h"
#include "../../utility/globals.h"
#include "../../framework/imgui/imgui.h"
#include "aimbot.h"
#include "misc.h"
#include <array>
#include <atomic>
#include <thread>
#include <mutex>
#include <cstdio>

// ─── View matrix ─────────────────────────────────────────────────────────────
struct ViewMatrix { float m[4][4]; };

// ─── Shared frame state (pod g_frameMtx) ─────────────────────────────────────
// Read thread pisze, render thread czyta — ZAWSZE pod lockiem g_frameMtx.
// Render robi snapshot na poczatku klatki i renderuje z kopii lokalnej.
struct FrameState {
    ViewMatrix              viewMatrix{};
    std::array<CS2Player,64> players;
    Vector3                 localPos{};
    Vector3                 localEyePos{};
    int                     localTeam  = 0;
    uintptr_t               localPawn  = 0;
    int                     shotsFired = 0;   // m_iShotsFired z read thread
    float                   punchPitch = 0.f; // viewPunch w momencie strzalu
    float                   punchYaw   = 0.f;
};

inline std::mutex    g_frameMtx;
inline FrameState    g_frame{};            // tylko pod g_frameMtx

// zostawione dla kompatybilnosci z aimbotem / misc (sa wylacznie z render threadu)
inline std::atomic<bool> g_readRunning{ false };
// legacy aliasy — NIE uzywac bezposrednio poza render threadem
inline ViewMatrix                g_viewMatrix{};   // nieuzywane — zostaje dla debugSnap
inline std::mutex                g_vmMtx;          // nieuzywane — zostaje
inline std::array<CS2Player, 64> g_players{};      // nieuzywane — zostaje
inline Vector3                   g_localPos{};
inline int                       g_localTeam   = 0;
inline uintptr_t                 g_localPawn   = 0;

// ─── Debug snapshot ──────────────────────────────────────────────────────────
struct DbgSnapshot {
    uintptr_t clientBase    = 0;
    uintptr_t entityListPtr = 0;
    uintptr_t chunk0_at08   = 0;
    uintptr_t chunk0_at10   = 0;
    uintptr_t localPawnPtr  = 0;
    uintptr_t localCtrlPtr  = 0;
    uintptr_t rawCtrl[6]    = {};
    uint32_t  rawHandle[6]  = {};
    Vector3   localOrigin{};
    int       localTeam     = 0;
    int       localHealth   = 0;
    float     vm00=0,vm01=0,vm02=0,vm03=0;
    int       validCount    = 0;
    int       totalChecked  = 0;
    struct PlayerSnap {
        int      slot=0; bool valid=false,alive=false;
        int      team=0,health=0,armor=0;
        float    dist=0; Vector3 origin{};
        char     name[64]={};
        uint64_t steamId=0;
        bool     w2sOk=false;
        float    screenX=0,screenY=0;
    };
    std::array<PlayerSnap,10> players{};
    int snappedCount = 0;
};

inline std::mutex  g_dbgMtx;
inline DbgSnapshot g_dbg{};

// ─── W2S ─────────────────────────────────────────────────────────────────────
inline bool cs2_w2s(const Vector3& world, ImVec2& screen, float sw, float sh) {
    const auto& m = g_viewMatrix.m;
    float w = m[3][0]*world.x + m[3][1]*world.y + m[3][2]*world.z + m[3][3];
    if (w < 0.001f) return false;
    float x = m[0][0]*world.x + m[0][1]*world.y + m[0][2]*world.z + m[0][3];
    float y = m[1][0]*world.x + m[1][1]*world.y + m[1][2]*world.z + m[1][3];
    screen.x = (sw*0.5f) + (x/w)*(sw*0.5f);
    screen.y = (sh*0.5f) - (y/w)*(sh*0.5f);
    return true;
}

// ─── Skeleton bone connections (verified from live CS2 bone dump) ─────────────
// [ 3]=lowerSpine(z=43)  [4]=spine1(z=48)  [5]=spine2(z=54)
// [ 6]=spine3(z=60)      [7]=HEAD(z=64)
// [ 9]=clavL(z=56)      [10]=shouldL(z=48)  [11]=elbowL(z=47)
// [13]=clavR(z=57)      [14]=shouldR(z=49)  [15]=elbowR(z=45)
// [17]=hipL(z=35) [18]=kneeL(z=21) [19]=ankleL(z=4)
// [20]=hipR(z=35) [21]=kneeR(z=19) [22]=ankleR(z=4)
static const int g_boneConnections[][2] = {
    // ── spine ──
    {3,  4 }, // lowerSpine -> spine1
    {4,  5 }, // spine1     -> spine2
    {5,  6 }, // spine2     -> spine3
    {6,  7 }, // spine3     -> HEAD
    // ── lewa reka (przez clavicle) ──
    {6,  9 }, // spine3     -> clavicleL
    {9, 10 }, // clavicleL  -> shouldL
    {10, 11}, // shouldL    -> elbowL
    // ── prawa reka (przez clavicle) ──
    {6, 13 }, // spine3     -> clavicleR
    {13, 14}, // clavicleR  -> shouldR
    {14, 15}, // shouldR    -> elbowR
    // ── lewa noga ──
    {3, 17 }, // lowerSpine -> hipL
    {17, 18}, // hipL       -> kneeL
    {18, 19}, // kneeL      -> ankleL
    // ── prawa noga ──
    {3, 20 }, // lowerSpine -> hipR
    {20, 21}, // hipR       -> kneeR
    {21, 22}, // kneeR      -> ankleR
};
static constexpr int g_boneConnectionCount = 16;

// ─── Read thread ─────────────────────────────────────────────────────────────
inline void cs2_read_thread() {
    while (g_readRunning) {
        // ── budujemy LOKALNIE — zero wspoldzielonych zapisow w trakcie RPM ──
        FrameState local{};

        // view matrix
        slime::rpm(slime::base + cs2off::dwViewMatrix, &local.viewMatrix, sizeof(ViewMatrix));

        // local pawn
        uintptr_t lp = mem::read<uintptr_t>(slime::base + cs2off::dwLocalPlayerPawn);
        local.localPawn = lp;
        if (lp && slime::valid_address(lp)) {
            local.localTeam = mem::read<int>(lp + cs2off::m_iTeamNum);
            uintptr_t sn = mem::read<uintptr_t>(lp + cs2off::m_pGameSceneNode);
            if (sn && slime::valid_address(sn))
                local.localPos = mem::read<Vector3>(sn + cs2off::m_vecAbsOrigin);
            Vector3 viewOffset = mem::read<Vector3>(lp + cs2off::m_vecViewOffset);
            local.localEyePos = {
                local.localPos.x + viewOffset.x,
                local.localPos.y + viewOffset.y,
                local.localPos.z + viewOffset.z
            };
            local.shotsFired = mem::read<int>(lp + cs2off::m_iShotsFired);
            // SPRAY PUNCH z AimPunchServices (PRAWDZIWY recoil)
            // m_vecCsViewPunchAngle (CameraServices) to tylko visual shake — nie spray!
            uintptr_t aps = mem::read<uintptr_t>(lp + cs2off::m_pAimPunchServices);
            if (aps && slime::valid_address(aps)) {
                struct { float p, y, r; } vp{};
                slime::rpm(aps + cs2off::m_aimPunch_predictable, &vp, sizeof(vp));
                local.punchPitch = vp.p;
                local.punchYaw   = vp.y;
            }
        }

        // gracze — cs2_read_players pisze do lokalnej tablicy, nie do g_players
        cs2_read_players(local.players, local.localPos);

        // ── jeden swap pod lockiem — render nigdy nie widzi polowy stanu ──
        { std::lock_guard<std::mutex> lk(g_frameMtx); g_frame = local; }

        // aktualizuj g_viewMatrix zeby debug W2S (cs2_w2s) dzialal poprawnie
        g_viewMatrix = local.viewMatrix;

        // ── legacy aliasy dla misc / aimbot ktore biegna poza lockiem ──
        g_localPawn = lp;
        g_localTeam = local.localTeam;
        g_localPos  = local.localPos;

        // ── debug snapshot (osobny lock, niezalezny) ──
        DbgSnapshot snap{};
        snap.clientBase    = slime::base;
        snap.entityListPtr = mem::read<uintptr_t>(slime::base + cs2off::dwEntityList);
        snap.chunk0_at08   = mem::read<uintptr_t>(snap.entityListPtr + 0x08);
        snap.chunk0_at10   = mem::read<uintptr_t>(snap.entityListPtr + 0x10);
        for (int i = 0; i < 6; i++) {
            int slot = i + 1;
            uintptr_t chunk = mem::read<uintptr_t>(snap.entityListPtr + 0x10 + (uintptr_t)(slot >> 9) * 0x8);
            uintptr_t ident = chunk ? (chunk + (uintptr_t)(slot & 0x1FF) * 0x70) : 0;
            snap.rawCtrl[i]   = ident ? mem::read<uintptr_t>(ident) : 0;
            snap.rawHandle[i] = snap.rawCtrl[i] ? mem::read<uint32_t>(snap.rawCtrl[i] + cs2off::m_hPlayerPawn) : 0;
        }
        snap.localPawnPtr = lp;
        snap.localTeam    = local.localTeam;
        snap.localHealth  = lp ? mem::read<int>(lp + cs2off::m_iHealth) : 0;
        snap.localOrigin  = local.localPos;
        snap.vm00 = local.viewMatrix.m[0][0]; snap.vm01 = local.viewMatrix.m[0][1];
        snap.vm02 = local.viewMatrix.m[0][2]; snap.vm03 = local.viewMatrix.m[0][3];

        int validCount = 0, snapCount = 0;
        for (int i = 0; i < 64; i++) {
            const CS2Player& p = local.players[i];
            snap.totalChecked++;
            if (!p.valid) continue;
            validCount++;
            if (snapCount < 10) {
                DbgSnapshot::PlayerSnap& s = snap.players[snapCount++];
                s.slot=i+1; s.valid=p.valid; s.alive=p.isAlive;
                s.team=p.team; s.health=p.health; s.armor=p.armor;
                s.dist=p.distance; s.origin=p.origin; s.steamId=p.steamId64;
                memcpy(s.name, p.name, 63); s.name[63]='\0';
                static const float sw=(float)GetSystemMetrics(SM_CXSCREEN);
                static const float sh=(float)GetSystemMetrics(SM_CYSCREEN);
                ImVec2 sc{};
                s.w2sOk=cs2_w2s(p.origin,sc,sw,sh);
                s.screenX=sc.x; s.screenY=sc.y;
            }
        }
        snap.validCount   = validCount;
        snap.snappedCount = snapCount;
        { std::lock_guard<std::mutex> lk(g_dbgMtx); g_dbg = snap; }

        misc::tick(lp);
        Sleep(8);
    }
}

// ─── Debug overlay ────────────────────────────────────────────────────────────
inline void renderDebug() {
    if (!globals::debug::show) return;
    DbgSnapshot s;
    { std::lock_guard<std::mutex> lk(g_dbgMtx); s = g_dbg; }

    ImGui::SetNextWindowSize(ImVec2(530, 420), ImGuiCond_Once);
    ImGui::SetNextWindowPos(ImVec2(10, 10),    ImGuiCond_Once);
    ImGui::SetNextWindowBgAlpha(0.82f);
    if (!ImGui::Begin("##dbg", nullptr,
        ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoCollapse))
    { ImGui::End(); return; }

    ImGui::TextColored({1,1,0,1}, "=== CS2 OFFSET DEBUG ===");
    ImGui::Separator();

    ImGui::TextColored({0.5f,1,0.5f,1}, "BASE");
    ImGui::Text("  client.dll  : 0x%llX", (unsigned long long)s.clientBase);
    ImGui::Text("  EntitySys   : 0x%llX  (off 0x%X)", (unsigned long long)s.entityListPtr, (unsigned)cs2off::dwEntityList);
    ImGui::Text("  chunk@+0x08 : 0x%llX", (unsigned long long)s.chunk0_at08);
    ImGui::Text("  chunk@+0x10 : 0x%llX", (unsigned long long)s.chunk0_at10);
    ImGui::Text("  LocalPawn   : 0x%llX  (off 0x%X)", (unsigned long long)s.localPawnPtr, (unsigned)cs2off::dwLocalPlayerPawn);
    ImGui::TextColored(s.clientBase ? ImVec4{0,1,0,1}:ImVec4{1,0,0,1}, "  client.dll %s", s.clientBase?"[OK]":"[FAIL]");
    const bool lpOk = s.localPawnPtr && slime::valid_address(s.localPawnPtr);
    ImGui::TextColored(lpOk?ImVec4{0,1,0,1}:ImVec4{1,0.5f,0,1}, "  LocalPawn  %s", lpOk?"[OK]":"[NULL]");

    ImGui::Separator();
    ImGui::TextColored({0.5f,1,0.5f,1}, "ENTITY CHAIN (slot 1-6)");
    for (int i=0;i<6;i++) {
        ImGui::TextColored(s.rawCtrl[i]?ImVec4{0,1,0,1}:ImVec4{1,0.3f,0.3f,1},
            "  [%d] ctrl=0x%llX  hPawn=0x%X", i+1,
            (unsigned long long)s.rawCtrl[i], s.rawHandle[i]);
    }

    ImGui::Separator();
    ImGui::TextColored({0.5f,1,0.5f,1}, "LOCAL PLAYER");
    ImGui::Text("  Team:%d  HP:%d  Pos:%.1f %.1f %.1f", s.localTeam, s.localHealth,
        s.localOrigin.x, s.localOrigin.y, s.localOrigin.z);
    const bool originOk = s.localOrigin.x||s.localOrigin.y||s.localOrigin.z;
    ImGui::TextColored(originOk?ImVec4{0,1,0,1}:ImVec4{1,0.5f,0,1},
        "  Origin %s", originOk?"[OK]":"[ZERO]");

    ImGui::Separator();
    ImGui::TextColored({0.5f,1,0.5f,1}, "VIEW MATRIX row0");
    ImGui::Text("  [%.4f %.4f %.4f %.4f]", s.vm00,s.vm01,s.vm02,s.vm03);
    const bool vmOk = s.vm00||s.vm01||s.vm02;
    ImGui::TextColored(vmOk?ImVec4{0,1,0,1}:ImVec4{1,0,0,1}, "  %s", vmOk?"[OK]":"[ALL ZERO]");

    ImGui::Separator();
    ImGui::TextColored({0.5f,1,0.5f,1}, "ENTITIES valid:%d / checked:%d", s.validCount, s.totalChecked);
    if (s.snappedCount > 0) {
        ImGui::Columns(7,"dc",true);
        ImGui::SetColumnWidth(0,35); ImGui::SetColumnWidth(1,110);
        ImGui::SetColumnWidth(2,28); ImGui::SetColumnWidth(3,33);
        ImGui::SetColumnWidth(4,48); ImGui::SetColumnWidth(5,75);
        ImGui::Text("Slot"); ImGui::NextColumn(); ImGui::Text("Name"); ImGui::NextColumn();
        ImGui::Text("TM"); ImGui::NextColumn();   ImGui::Text("HP"); ImGui::NextColumn();
        ImGui::Text("Dist"); ImGui::NextColumn();  ImGui::Text("OriginZ"); ImGui::NextColumn();
        ImGui::Text("Screen"); ImGui::NextColumn(); ImGui::Separator();
        for (int i=0;i<s.snappedCount;i++) {
            const auto& p=s.players[i];
            ImVec4 rc = p.team==2?ImVec4{1,0.6f,0.2f,1}:ImVec4{0.3f,0.7f,1,1};
            ImGui::TextColored(rc,"%d",p.slot); ImGui::NextColumn();
            ImGui::TextColored(rc,"%s",p.name[0]?p.name:"?"); ImGui::NextColumn();
            ImGui::TextColored(rc,"%d",p.team); ImGui::NextColumn();
            ImGui::TextColored(rc,"%d",p.health); ImGui::NextColumn();
            ImGui::TextColored(rc,"%.0fm",p.dist); ImGui::NextColumn();
            ImGui::TextColored(rc,"%.1f",p.origin.z); ImGui::NextColumn();
            if (p.w2sOk) ImGui::TextColored({0,1,0,1},"%.0f %.0f",p.screenX,p.screenY);
            else         ImGui::TextColored({1,0,0,1},"off-scr");
            ImGui::NextColumn();
        }
        ImGui::Columns(1);
    }

    ImGui::End();
}

// ─── Entity Chain Debug ───────────────────────────────────────────────────────
// Pokazuje pelny raw chain dla slotow 1-10:
//   entitySystem -> listEntry -> ctrl -> hPawn -> pawnIdx
//   -> pawnListEntry -> pawn -> sceneNode -> origin
//   -> bodyComp -> boneArr -> bone[BONE_HEAD]
inline void renderChainDebug() {
    if (!globals::debug::show_chain) return;

    uintptr_t entitySystem = mem::read<uintptr_t>(slime::base + cs2off::dwEntityList);

    ImGui::SetNextWindowSize(ImVec2(700, 520), ImGuiCond_Once);
    ImGui::SetNextWindowPos(ImVec2(10, 450),   ImGuiCond_Once);
    ImGui::SetNextWindowBgAlpha(0.88f);
    if (!ImGui::Begin("##chain", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse))
    { ImGui::End(); return; }

    ImGui::TextColored({1,0.8f,0,1}, "=== ENTITY CHAIN DEBUG (F8) ===");
    ImGui::Text("entitySystem: 0x%llX  (client.dll+0x%X)",
        (unsigned long long)entitySystem, (unsigned)cs2off::dwEntityList);
    ImGui::Separator();

    static char chainBuf[8192];
    int bpos = 0;
    auto bw = [&](const char* fmt, ...) {
        va_list ap; va_start(ap, fmt);
        bpos += vsnprintf(chainBuf + bpos, (int)sizeof(chainBuf) - bpos, fmt, ap);
        va_end(ap);
    };
    bw("entitySystem: 0x%llX\n", (unsigned long long)entitySystem);

    for (int i = 1; i <= 10; i++) {
        // --- ctrl ---
        uintptr_t listEntry = entitySystem
            ? mem::read<uintptr_t>(entitySystem + 0x10 + (uintptr_t)((i & 0x7FFF) >> 9) * 0x8)
            : 0;
        uintptr_t ctrl = listEntry
            ? mem::read<uintptr_t>(listEntry + (uintptr_t)((i & 0x1FF)) * 0x70)
            : 0;
        uint32_t  hPawn   = ctrl ? mem::read<uint32_t>(ctrl + cs2off::m_hPlayerPawn) : 0;
        int       pawnIdx = hPawn & 0x7FFF;

        // --- pawn ---
        uintptr_t pawnLE  = (entitySystem && hPawn && hPawn != 0xFFFFFFFF)
            ? mem::read<uintptr_t>(entitySystem + 0x10 + (uintptr_t)(pawnIdx >> 9) * 0x8)
            : 0;
        uintptr_t pawn    = pawnLE
            ? mem::read<uintptr_t>(pawnLE + (uintptr_t)(pawnIdx & 0x1FF) * 0x70)
            : 0;

        // --- pawn fields ---
        uint8_t lifeState = pawn ? mem::read<uint8_t>(pawn + cs2off::m_lifeState) : 0xFF;
        int     hp        = pawn ? mem::read<int>(pawn + cs2off::m_iHealth)       : -1;
        int     team      = pawn ? mem::read<int>(pawn + cs2off::m_iTeamNum)      : -1;

        // --- sceneNode -> origin ---
        uintptr_t sceneNode = pawn ? mem::read<uintptr_t>(pawn + cs2off::m_pGameSceneNode) : 0;
        Vector3   origin    = sceneNode ? mem::read<Vector3>(sceneNode + cs2off::m_vecAbsOrigin) : Vector3{};

        // --- bone chain ---
        uintptr_t bodyComp  = pawn ? mem::read<uintptr_t>(pawn + cs2off::m_CBodyComponent) : 0;
        uintptr_t boneArr   = bodyComp ? mem::read<uintptr_t>(
            bodyComp + cs2off::m_skeletonInstance + cs2off::m_modelState_in_skel + cs2off::m_boneArray) : 0;
        Vector3   headBone  = {};
        if (boneArr && slime::valid_address(boneArr)) {
            CTransform ct{};
            slime::rpm(boneArr + (uintptr_t)cs2off::BONE_HEAD * sizeof(CTransform), &ct, sizeof(CTransform));
            headBone = { ct.x, ct.y, ct.z };
        }

        bool alive = (lifeState == 0 && hp > 0 && hp <= 100);
        ImVec4 col = ctrl ? (alive ? ImVec4{0.2f,1,0.2f,1} : ImVec4{1,0.6f,0,1}) : ImVec4{0.5f,0.5f,0.5f,1};

        ImGui::TextColored({1,1,0,1}, "--- slot %d ---", i);
        ImGui::TextColored(col, "  listEntry : 0x%llX", (unsigned long long)listEntry);
        ImGui::TextColored(col, "  ctrl      : 0x%llX", (unsigned long long)ctrl);
        ImGui::TextColored(col, "  hPawn     : 0x%08X  pawnIdx=%d", hPawn, pawnIdx);
        ImGui::TextColored(col, "  pawnLE    : 0x%llX", (unsigned long long)pawnLE);
        ImGui::TextColored(col, "  pawn      : 0x%llX", (unsigned long long)pawn);
        ImGui::TextColored(col, "  lifeState : %d  hp=%d  team=%d  alive=%s",
            (int)lifeState, hp, team, alive?"YES":"no");
        ImGui::TextColored(col, "  sceneNode : 0x%llX  origin=(%.1f %.1f %.1f)",
            (unsigned long long)sceneNode, origin.x, origin.y, origin.z);
        ImGui::TextColored(col, "  bodyComp  : 0x%llX  boneArr=0x%llX",
            (unsigned long long)bodyComp, (unsigned long long)boneArr);
        ImGui::TextColored(col, "  bone[%d]  : (%.1f %.1f %.1f)  %s",
            cs2off::BONE_HEAD, headBone.x, headBone.y, headBone.z,
            (headBone.x||headBone.y||headBone.z)?"[OK]":"[ZERO]");

        bw("[slot%d] ctrl=0x%llX hPawn=0x%X pawnIdx=%d pawn=0x%llX life=%d hp=%d team=%d\n",
            i, (unsigned long long)ctrl, hPawn, pawnIdx, (unsigned long long)pawn, (int)lifeState, hp, team);
        bw("  sceneNode=0x%llX origin=(%.1f,%.1f,%.1f)\n",
            (unsigned long long)sceneNode, origin.x, origin.y, origin.z);
        bw("  bodyComp=0x%llX boneArr=0x%llX bone[%d]=(%.1f,%.1f,%.1f)\n",
            (unsigned long long)bodyComp, (unsigned long long)boneArr,
            cs2off::BONE_HEAD, headBone.x, headBone.y, headBone.z);
    }

    ImGui::Separator();
    ImGui::End();
}

// ─── Bone path debug ─────────────────────────────────────────────────────────
inline void renderBoneDebug() {
    if (!globals::debug::show_bones) return;

    FrameState fr;
    { std::lock_guard<std::mutex> lk(g_frameMtx); fr = g_frame; }

    uintptr_t targetPawn = 0;
    Vector3   targetOrigin{};
    for (const auto& p : fr.players) {
        if (p.valid && p.isAlive && p.pawnPtr) {
            targetPawn   = p.pawnPtr;
            targetOrigin = p.origin;
            break;
        }
    }

    ImGui::SetNextWindowSize(ImVec2(500, 600), ImGuiCond_Once);
    ImGui::SetNextWindowPos(ImVec2(550, 10),   ImGuiCond_Once);
    ImGui::SetNextWindowBgAlpha(0.88f);
    if (!ImGui::Begin("##bonedebug", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse))
    { ImGui::End(); return; }

    ImGui::TextColored({1,0.5f,0,1}, "=== BONE PATH DEBUG (F9) ===");
    ImGui::Separator();

    if (!targetPawn) {
        ImGui::TextColored({1,0,0,1}, "Brak zywego gracza");
        ImGui::End();
        return;
    }

    // ── step 1: bodyComp ──
    uintptr_t bodyComp = mem::read<uintptr_t>(targetPawn + cs2off::m_CBodyComponent);
    bool bcOk = bodyComp && slime::valid_address(bodyComp);

    ImGui::Text("pawn        : 0x%llX", (unsigned long long)targetPawn);
    ImGui::Text("origin      : (%.2f  %.2f  %.2f)", targetOrigin.x, targetOrigin.y, targetOrigin.z);
    ImGui::TextColored(bcOk?ImVec4{0,1,0,1}:ImVec4{1,0,0,1},
        "bodyComp    : 0x%llX  (pawn+0x%X)  %s",
        (unsigned long long)bodyComp, (unsigned)cs2off::m_CBodyComponent, bcOk?"[OK]":"[FAIL]");

    if (!bcOk) { ImGui::Separator(); ImGui::End(); return; }

    // ── step 2: boneArr ──
    uintptr_t boneArrAddr = bodyComp + cs2off::m_skeletonInstance + cs2off::m_modelState_in_skel + cs2off::m_boneArray;
    uintptr_t boneArr     = mem::read<uintptr_t>(boneArrAddr);
    bool baOk = boneArr && slime::valid_address(boneArr);

    ImGui::Text("offsets     : skelInst=+0x%X  modelState=+0x%X  boneArr=+0x%X",
        (unsigned)cs2off::m_skeletonInstance, (unsigned)cs2off::m_modelState_in_skel, (unsigned)cs2off::m_boneArray);
    ImGui::Text("boneArrAddr : 0x%llX", (unsigned long long)boneArrAddr);
    ImGui::TextColored(baOk?ImVec4{0,1,0,1}:ImVec4{1,0,0,1},
        "boneArr     : 0x%llX  %s", (unsigned long long)boneArr, baOk?"[OK]":"[FAIL/INVALID]");

    if (!baOk) { ImGui::Separator(); ImGui::End(); return; }

    // ── step 3: RPM + kości ──
    // CS2 uzywa CTransform (kwaternion 16B + pozycja 16B = 32B na kosc)
    CTransform bones[BONE_COUNT]{};
    bool rpmOk = slime::rpm(boneArr, bones, sizeof(bones));
    ImGui::TextColored(rpmOk?ImVec4{0,1,0,1}:ImVec4{1,0,0,1},
        "RPM %d bytes: %s", (int)sizeof(bones), rpmOk?"[OK]":"[FAIL]");

    if (!rpmOk) { ImGui::Separator(); ImGui::End(); return; }

    // ── kluczowe kości ──
    ImGui::Separator();
    ImGui::TextColored({1,1,0,1}, "Bone pos (CTransform.x/y/z), zDiff vs origin:");

    static const int   KEY_BONES[] = { 0, 4, 5, 6, 7, 8, 10, 14, 22, 25 };
    static const char* KEY_NAMES[] = { "pelvis","spine1","spine2","spine3","neck","HEAD","shouldL","shouldR","hipL","hipR" };

    for (int ki = 0; ki < 10; ki++) {
        int b = KEY_BONES[ki];
        float x = bones[b].x, y = bones[b].y, z = bones[b].z;
        float zd = z - targetOrigin.z;
        bool nonzero = (x!=0||y!=0||z!=0);
        bool zOk = (zd > 10.f && zd < 160.f);
        ImVec4 c = !nonzero ? ImVec4{0.5f,0.5f,0.5f,1} : (zOk ? ImVec4{0,1,0,1} : ImVec4{1,0.4f,0,1});
        ImGui::TextColored(c, "  [%2d] %-12s  %8.2f %8.2f %8.2f  zd=%.1f%s",
            b, KEY_NAMES[ki], x, y, z, zd,
            !nonzero?" [ZERO]":(zOk?"":" [BAD]"));
    }

    // ── wszystkie 28 kosci ──
    ImGui::Separator();
    ImGui::TextColored({1,1,0,1}, "ALL 28 bones (zDiff vs origin):");
    for (int b = 0; b < BONE_COUNT; b++) {
        float x = bones[b].x, y = bones[b].y, z = bones[b].z;
        float zd = z - targetOrigin.z;
        bool nonzero = (x!=0.f||y!=0.f||z!=0.f);
        ImVec4 c = !nonzero ? ImVec4{0.3f,0.3f,0.3f,1}
                 : (zd > 50.f) ? ImVec4{0,1,0,1}
                 : (zd > 20.f) ? ImVec4{1,1,0,1}
                 : (zd > -10.f) ? ImVec4{1,0.5f,0,1}
                 : ImVec4{0.5f,0.5f,1,1};
        ImGui::TextColored(c, "  [%2d] %8.2f %8.2f %8.2f  zd=%6.1f%s",
            b, x, y, z, zd, !nonzero?" [ZERO]":"");
    }

    ImGui::Separator();
    ImGui::End();
}

// ─── Main render loop ─────────────────────────────────────────────────────────
inline void renderLoop() {
    renderDebug();
    renderChainDebug();
    renderBoneDebug();

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float sw = (float)GetSystemMetrics(SM_CXSCREEN);
    const float sh = (float)GetSystemMetrics(SM_CYSCREEN);

    // ── snapshot calego stanu pod jednym lockiem ──────────────────────────
    // Render NIE dotyka g_frame po tym punkcie — brak race condition
    FrameState fr;
    { std::lock_guard<std::mutex> lk(g_frameMtx); fr = g_frame; }

    // helper W2S na lokalnej kopii matrix
    auto w2s = [&](const Vector3& world, ImVec2& screen) -> bool {
        const auto& m = fr.viewMatrix.m;
        float ww = m[3][0]*world.x + m[3][1]*world.y + m[3][2]*world.z + m[3][3];
        if (ww < 0.001f) return false;
        float x = m[0][0]*world.x + m[0][1]*world.y + m[0][2]*world.z + m[0][3];
        float y = m[1][0]*world.x + m[1][1]*world.y + m[1][2]*world.z + m[1][3];
        screen.x = (sw*0.5f) + (x/ww)*(sw*0.5f);
        screen.y = (sh*0.5f) - (y/ww)*(sh*0.5f);
        return true;
    };

    // ── aimbot + standalone RCS ──────────────────────────────────────────
    aimbot::spray_record_tick(fr.shotsFired, fr.punchPitch, fr.punchYaw);
    aimbot::tick(fr.players, fr.localEyePos, fr.localTeam, fr.localPawn,
                 sw, sh, dl, fr.viewMatrix.m,
                 fr.shotsFired, fr.punchPitch, fr.punchYaw);
    aimbot::rcs_tick(fr.localPawn);
    aimbot::triggerbot_tick(fr.players, fr.localEyePos, fr.localTeam,
                           fr.punchPitch, fr.punchYaw);

    if (!globals::visual::render_enabled) return;

    constexpr float MARGIN = 200.f;

    for (const auto& p : fr.players) {
        if (!p.valid || !p.isAlive) continue;
        if (globals::visual::team_check && p.team == fr.localTeam) continue;
        if (p.distance > globals::visual::max_distance) continue;

        ImVec2 sFeet, sHead;
        if (!w2s(p.origin,  sFeet)) continue;
        if (!w2s(p.headPos, sHead)) continue;

        // wysokosc boxa w pikselach
        const float h = sFeet.y - sHead.y;
        if (h < 5.f) continue;

        // oblicz box PRZED cullingiem zeby moc sprawdzic jego krawedzie
        const float bw = h * 0.45f;
        const float x1 = sHead.x - bw*0.5f;
        const float x2 = sHead.x + bw*0.5f;

        // culling: odrzuc jezeli CALY box jest poza ekranem (+ margines)
        if (x2  < -MARGIN || x1  > sw+MARGIN) continue;
        if (sFeet.y < -MARGIN || sHead.y > sh+MARGIN) continue;

        const bool isEnemy = (p.team != fr.localTeam);
        // visible = pelny kolor, niewidoczny = przyciemniony (60% alpha)
        float alpha = p.isVisible ? 1.f : 0.45f;
        ImU32 col = isEnemy
            ? ImGui::ColorConvertFloat4ToU32({globals::visual::box_colorE[0], globals::visual::box_colorE[1], globals::visual::box_colorE[2], globals::visual::box_colorE[3] * alpha})
            : ImGui::ColorConvertFloat4ToU32({globals::visual::box_colorT[0], globals::visual::box_colorT[1], globals::visual::box_colorT[2], globals::visual::box_colorT[3] * alpha});

        // ── Box ──
        if (globals::visual::box_enabled) {
            dl->AddRect({x1-1,sHead.y-1},{x2+1,sFeet.y+1}, IM_COL32(0,0,0,180),0,0,3.f);
            dl->AddRect({x1,  sHead.y  },{x2,  sFeet.y  }, col,                 0,0,1.5f);
        }

        // ── Health bar ──
        if (globals::visual::healthbar_enabled) {
            const float bx   = x1 - 5.f;
            const float barH = h * (p.health/100.f);
            ImU32 hpC = IM_COL32((int)((1.f-p.health/100.f)*255),(int)(p.health/100.f*255),0,220);
            dl->AddRectFilled({bx-2,sHead.y     },{bx+2,sFeet.y      },IM_COL32(0,0,0,160));
            dl->AddRectFilled({bx-2,sFeet.y-barH},{bx+2,sFeet.y      },hpC);
        }

        // ── Labels (stacked above head) ──
        float ty = sHead.y - 2.f;
        auto Label = [&](const char* txt, ImU32 c) {
            ImVec2 sz = ImGui::CalcTextSize(txt);
            ty -= sz.y;
            ImVec2 pos = {sHead.x - sz.x*0.5f, ty};
            dl->AddText({pos.x+1,pos.y+1}, IM_COL32(0,0,0,200), txt);
            dl->AddText(pos, c, txt);
        };

        if (globals::visual::name_enabled && p.name[0])
            Label(p.name, col);
        if (globals::visual::hp_number_enabled) {
            char buf[16]; snprintf(buf,sizeof(buf),"%d HP",p.health);
            Label(buf, IM_COL32((int)((1.f-p.health/100.f)*255),(int)(p.health/100.f*255),0,255));
        }
        if (globals::visual::armor_enabled && p.armor > 0) {
            char buf[16]; snprintf(buf,sizeof(buf),"%d AR",p.armor);
            Label(buf, IM_COL32(100,180,255,220));
        }
        if (globals::visual::steamid_enabled && p.steamId64) {
            char buf[24]; snprintf(buf,sizeof(buf),"%llu",p.steamId64);
            Label(buf, IM_COL32(180,180,180,180));
        }

        // ── Distance (below box) ──
        if (globals::visual::distance_enabled) {
            char buf[16]; snprintf(buf,sizeof(buf),"%.0fm",p.distance);
            ImVec2 sz = ImGui::CalcTextSize(buf);
            float tx = sHead.x - sz.x*0.5f, ty2 = sFeet.y+2.f;
            dl->AddText({tx+1,ty2+1}, IM_COL32(0,0,0,200), buf);
            dl->AddText({tx,  ty2  }, col, buf);
        }

        // ── Snapline ──
        if (globals::visual::snapline_enabled)
            dl->AddLine({sw*0.5f,sh}, sFeet, col, 1.f);

        // ── Skeleton ──
        if (globals::visual::skeleton_enabled && p.bonesValid) {
            ImU32 skelCol = IM_COL32(255, 255, 255, (int)(180 * alpha));
            for (int bi = 0; bi < g_boneConnectionCount; bi++) {
                int a = g_boneConnections[bi][0];
                int b2 = g_boneConnections[bi][1];
                if (a >= BONE_COUNT || b2 >= BONE_COUNT) continue;
                ImVec2 sa, sb;
                if (!w2s(p.bonePos[a],  sa)) continue;
                if (!w2s(p.bonePos[b2], sb)) continue;
                dl->AddLine(sa, sb, skelCol, 1.2f);
            }
        }
    }
}
