#pragma once
#include "../engine/sdk/cs2/cs2_offsets.h"
#include "../engine/sdk/cs2/cs2_entities.h"
#include "../../utility/globals.h"
#include "../../utility/kernel/comm.h"
#include "../../framework/imgui/imgui.h"
#include <cmath>
#include <random>
#include <chrono>
#include <Windows.h>

struct QAngle { float pitch, yaw, roll; };

namespace aimbot
{
    static inline float norm(float a) {
        while (a >  180.f) a -= 360.f;
        while (a < -180.f) a += 360.f;
        return a;
    }
    static inline float clamp89(float a) {
        return a < -89.f ? -89.f : (a > 89.f ? 89.f : a);
    }
    static inline float calc_fov(const QAngle& view, const Vector3& from, const Vector3& to) {
        float dx=to.x-from.x, dy=to.y-from.y, dz=to.z-from.z;
        float d2d=sqrtf(dx*dx+dy*dy);
        float dp=norm(-atan2f(dz,d2d)*(180.f/3.14159265f)-view.pitch);
        float dy2=norm(atan2f(dy,dx)*(180.f/3.14159265f)-view.yaw);
        return sqrtf(dp*dp+dy2*dy2);
    }
    static inline QAngle calc_angle(const Vector3& from, const Vector3& to) {
        float dx=to.x-from.x, dy=to.y-from.y, dz=to.z-from.z;
        float d2d=sqrtf(dx*dx+dy*dy);
        return { -atan2f(dz,d2d)*(180.f/3.14159265f), atan2f(dy,dx)*(180.f/3.14159265f), 0.f };
    }

    static constexpr int BONE_CANDIDATES[] = { 3, 5, 6, 7 };
    static inline Vector3 get_target_pos(const CS2Player& p, const QAngle& view, const Vector3& eye) {
        using namespace globals::aimbot;
        if (!p.bonesValid) return p.headPos;
        switch (target_bone) {
        case BoneTarget::BONE_TARGET_HEAD:   return p.bonePos[7];
        case BoneTarget::BONE_TARGET_NECK:   return p.bonePos[6];
        case BoneTarget::BONE_TARGET_CHEST:  return p.bonePos[5];
        case BoneTarget::BONE_TARGET_PELVIS: return p.bonePos[3];
        default: {
            Vector3 best=p.bonePos[7]; float bestF=999.f;
            for (int i:BONE_CANDIDATES) {
                const Vector3& b=p.bonePos[i];
                if (b.x==0.f&&b.y==0.f&&b.z==0.f) continue;
                float f=calc_fov(view,eye,b);
                if (f<bestF) { bestF=f; best=b; }
            }
            return best;
        }
        }
    }

    // ── I/O ───────────────────────────────────────────────────────────────
    static inline QAngle read_view() {
        QAngle a{}; slime::rpm(slime::base+cs2off::dwViewAngles,&a,sizeof(a)); return a;
    }
    static inline void write_view(const QAngle& a) {
        slime::wpm(slime::base+cs2off::dwViewAngles,&a,sizeof(a));
    }

    // ── Hardkodowane wzorce spray ─────────────────────────────────────────
    // Format: { pitch, yaw } per strzal (indeks 0 = strzal 1)
    // pitch ujemny = recoil w gore, yaw = boczny drift
    struct SprayEntry { float pitch, yaw; };

    static constexpr SprayEntry k_ak47[30] = {
        {-1.0994f, -0.5682f},
        {-1.3537f,  0.2501f},
        {-1.5295f, -0.0771f},
        {-1.6905f, -0.0549f},
        {-1.8155f,  0.3989f},
        {-1.9418f,  0.3375f},
        {-1.9362f,  0.5715f},
        {-1.9913f, -0.2394f},
        {-1.5837f, -1.1910f},
        {-1.8430f, -0.8693f},
        {-2.0150f, -0.0323f},
        {-1.8230f, -0.8497f},
        {-1.6108f, -1.2569f},
        {-1.8824f, -0.7944f},
        {-1.9343f,  0.3934f},
        {-2.0393f,  0.1462f},
        {-2.0533f,  0.1789f},
        {-1.9351f,  0.6772f},
        {-1.6805f,  1.1633f},
        {-1.9320f, -0.1967f},
        {-1.9532f,  0.4888f},
        {-2.0427f,  0.1115f},
        {-2.0625f,  0.0431f},
        {-1.8615f,  0.8017f},
        {-1.9872f,  0.5184f},
        {-2.0236f, -0.1966f},
        {-1.8989f, -0.7443f},
        {-1.5188f, -1.3477f},
        {-1.8399f, -0.8775f},
        {-2.0074f,  0.0385f},
    };

    // Typy broni — item_definition_index z schema
    // https://totalcsgo.com/gun (item def index)
    enum WeaponID : uint16_t {
        WEAPON_AK47   = 7,
        WEAPON_M4A4   = 16,
        WEAPON_M4A1S  = 60,
        WEAPON_FAMAS  = 10,
        WEAPON_GALILAR= 13,
        WEAPON_UNKNOWN= 0xFFFF,
    };

    // Czyta item_definition_index aktywnej broni przez m_hActiveWeapon
    // Zwraca WEAPON_UNKNOWN gdy brak broni lub nie mozna odczytac
    static inline WeaponID read_active_weapon_id(uintptr_t localPawn) {
        if (!localPawn) return WEAPON_UNKNOWN;
        // m_pWeaponServices -> m_hActiveWeapon (handle)
        uintptr_t weapSvc = mem::read<uintptr_t>(localPawn + cs2off::m_pWeaponServices);
        if (!weapSvc || !slime::valid_address(weapSvc)) return WEAPON_UNKNOWN;
        uint32_t handle = mem::read<uint32_t>(weapSvc + cs2off::m_hActiveWeapon);
        if (!handle || handle == 0xFFFFFFFF) return WEAPON_UNKNOWN;

        // resolve handle -> weapon entity
        uintptr_t entitySystem = mem::read<uintptr_t>(slime::base + cs2off::dwEntityList);
        if (!entitySystem) return WEAPON_UNKNOWN;
        int idx = handle & 0x7FFF;
        uintptr_t le = mem::read<uintptr_t>(entitySystem + 0x10 + (uintptr_t)(idx >> 9) * 0x8);
        if (!le) return WEAPON_UNKNOWN;
        uintptr_t weapon = mem::read<uintptr_t>(le + (uintptr_t)(idx & 0x1FF) * 0x70);
        if (!weapon || !slime::valid_address(weapon)) return WEAPON_UNKNOWN;

        // m_AttributeManager -> m_Item -> m_iItemDefinitionIndex
        // offset: +0x360 -> +0x68 -> +0x1FC  (schema CS2, zweryfikowane)
        uintptr_t attrMgr = mem::read<uintptr_t>(weapon + 0x360);
        if (!attrMgr || !slime::valid_address(attrMgr)) return WEAPON_UNKNOWN;
        uint16_t defIdx = mem::read<uint16_t>(attrMgr + 0x1FC);
        return (WeaponID)defIdx;
    }

    // Zwraca wskaznik na hardkodowany wzorzec dla danej broni (lub nullptr)
    static inline const SprayEntry* get_hardcoded_pattern(WeaponID wid, int& outCount) {
        switch (wid) {
        case WEAPON_AK47:
            outCount = 30;
            return k_ak47;
        // dodaj kolejne bronie tutaj gdy beda nagrane
        default:
            outCount = 0;
            return nullptr;
        }
    }

    // ── state ─────────────────────────────────────────────────────────────
    inline bool      g_aiming         = false;
    inline float     g_lastPunchPitch = 0.f;
    inline float     g_lastPunchYaw   = 0.f;
    inline uintptr_t g_lastTargetPawn = 0;
    inline WeaponID  g_lastWeaponID   = WEAPON_UNKNOWN;
    inline char      g_dbgBuf[256]    = "aimbot: idle";

    // ── spray recorder (dynamiczny, nadpisuje hardkodowany gdy nagrany) ───
    // Nagrywamy punch z CameraServices per strzal.
    // Indeks = shotsFired - 1.
    inline SprayEntry g_sprayLog[30]  = {};
    inline int  g_sprayCount          = 0;
    inline int  g_lastShotsFired      = -1;
    inline bool g_pendingShot         = false;
    inline bool g_sprayCopied         = false;

    // Musi byc wywolywany PRZED tick()
    inline void spray_record_tick(int shotsFired, float pp, float py) {
        if (shotsFired == 0) {
            g_lastShotsFired = 0;
            g_pendingShot    = false;
            g_sprayCount     = 0;   // reset logu gdy puosciles spust
            return;
        }
        if (g_pendingShot) {
            if (g_sprayCount < 30) {
                g_sprayLog[g_sprayCount++] = { pp, py };
                g_sprayCopied = false;
            }
            g_pendingShot = false;
        }
        if (shotsFired > g_lastShotsFired && g_lastShotsFired >= 0)
            g_pendingShot = true;
        g_lastShotsFired = shotsFired;
    }

    // Zwraca PRZEWIDYWANY punch dla NASTEPNEGO strzalu.
    //
    // Kula N+1 poleci tam gdzie bedzie crosshair po kicku od strzalu N+1.
    // Crosshair po kicku = view_written + punch[N+1]
    // Wiec zeby trafic w target: view_written = target - punch[N+1]
    //
    // punch[N+1] = spray_log[shotsFired]  (0-based: shotsFired = N, wiec N+1 = idx N)
    //
    // Hierarchia:
    //   1. dynamiczny log [shotsFired]   — jesli mamy nagrane wiecej niz shotsFired klatek
    //   2. hardkodowany wzorzec [shotsFired]
    //   3. live punch                    — ostateczny fallback (np. przy > 30 strzalach)
    static inline void get_punch_for_shot(int shotsFired, float livePP, float livePY,
                                          WeaponID wid,
                                          float& outP, float& outY,
                                          const char*& outSrc)
    {
        // idx = shotsFired = przewidywany punch dla NASTEPNEGO strzalu
        int idx = shotsFired;

        // 1. dynamiczny log
        if (idx < g_sprayCount) {
            outP   = g_sprayLog[idx].pitch;
            outY   = g_sprayLog[idx].yaw;
            outSrc = "dyn";
            return;
        }

        // 2. hardkodowany wzorzec
        int patCount = 0;
        const SprayEntry* pat = get_hardcoded_pattern(wid, patCount);
        if (pat && idx < patCount) {
            outP   = pat[idx].pitch;
            outY   = pat[idx].yaw;
            outSrc = "pat";
            return;
        }

        // 3. live fallback (np. shotsFired > 30, brak wzorca, deagle, itp.)
        outP   = livePP;
        outY   = livePY;
        outSrc = "live";
    }

    // ── tick ──────────────────────────────────────────────────────────────
    inline void tick(const std::array<CS2Player,64>& players,
                     const Vector3& localEye, int localTeam,
                     uintptr_t localPawn,
                     float sw, float sh,
                     ImDrawList* dl,
                     const float vm[4][4],
                     int shotsFired,
                     float framePunchPitch,
                     float framePunchYaw)
    {
        using namespace globals::aimbot;

        QAngle view = read_view();

        // ── FOV circle ────────────────────────────────────────────────────
        float cx = sw*0.5f, cy = sh*0.5f;
        if (fov_follows_crosshair && vm && localPawn) {
            QAngle eye{};
            slime::rpm(localPawn + cs2off::m_angEyeAngles, &eye, sizeof(eye));
            float yr = eye.yaw  *(3.14159265f/180.f);
            float pr = eye.pitch*(3.14159265f/180.f);
            Vector3 fwd { cosf(pr)*cosf(yr), cosf(pr)*sinf(yr), -sinf(pr) };
            Vector3 cp  { localEye.x+fwd.x*100.f,
                          localEye.y+fwd.y*100.f,
                          localEye.z+fwd.z*100.f };
            float ww=vm[3][0]*cp.x+vm[3][1]*cp.y+vm[3][2]*cp.z+vm[3][3];
            if (ww>0.001f) {
                float sx=vm[0][0]*cp.x+vm[0][1]*cp.y+vm[0][2]*cp.z+vm[0][3];
                float sy=vm[1][0]*cp.x+vm[1][1]*cp.y+vm[1][2]*cp.z+vm[1][3];
                cx=(sw*0.5f)-(sx/ww)*(sw*0.5f);
                cy=(sh*0.5f)+(sy/ww)*(sh*0.5f);
            }
        }
        if (show_fov) {
            float r=(fov/90.f)*(sh*0.5f);
            dl->AddCircle(ImVec2(cx,cy), r,
                ImGui::ColorConvertFloat4ToU32({fov_color[0],fov_color[1],fov_color[2],fov_color[3]}),
                64, 1.f);
        }

        if (!enabled || !(GetAsyncKeyState(key)&0x8000)) {
            g_aiming         = false;
            g_lastTargetPawn = 0;
            snprintf(g_dbgBuf, sizeof(g_dbgBuf), "aimbot: idle");
            return;
        }

        // ── szukaj najblizszego celu w FOV ────────────────────────────────
        const CS2Player* best = nullptr;
        float bestFov = fov;
        for (const auto& p : players) {
            if (!p.valid || !p.isAlive)           continue;
            if (team_check && p.team == localTeam) continue;
            if (only_visible && !p.isVisible)      continue;
            Vector3 pos = get_target_pos(p, view, localEye);
            float f = calc_fov(view, localEye, pos);
            if (f < bestFov) { bestFov = f; best = &p; }
        }

        if (!best) {
            g_aiming         = false;
            g_lastTargetPawn = 0;
            snprintf(g_dbgBuf, sizeof(g_dbgBuf), "no target fov=%.1f", fov);
            return;
        }

        g_aiming         = true;
        g_lastTargetPawn = best->pawnPtr;

        // ── smooth lerp do celu ───────────────────────────────────────────
        Vector3 aimPos = get_target_pos(*best, view, localEye);
        QAngle  target = calc_angle(localEye, aimPos);

        float s = (smooth < 1.f ? 1.f : smooth);

        float outPitch = norm(view.pitch + norm(target.pitch - view.pitch) / s);
        float outYaw   = norm(view.yaw   + norm(target.yaw   - view.yaw  ) / s);
        outPitch = clamp89(outPitch);

        QAngle out { outPitch, outYaw, view.roll };
        write_view(out);

        snprintf(g_dbgBuf, sizeof(g_dbgBuf),
            "aim->%s  fov=%.2f  s=%.1f", best->name, bestFov, s);
    }

    // ── standalone RCS ────────────────────────────────────────────────────
    // Logika: m_aimPunchCache = CUtlVector<Vec3> inline na pawnie
    //   { uint64 count, uint64 data_ptr }
    //   ostatni wpis = aktualny kumulatywny punch
    //   kompensacja = -(delta) * 2  (weapon_recoil_scale)
    // Resetuje view do oryginalnej gdy przestajesz strzelac (jak referencyjna implementacja)

    struct AimPunchCache { uint64_t count; uint64_t data; };

    inline char      g_rcsBuf[256]       = "rcs: idle";
    inline bool      g_rcsWasAttacking   = false;
    inline QAngle    g_rcsOriginalView   = {};
    inline float     g_rcsOldPunchPitch  = 0.f;
    inline float     g_rcsOldPunchYaw    = 0.f;

    inline void rcs_tick(uintptr_t localPawn) {
        if (!globals::aimbot::rcs_enabled) {
            snprintf(g_rcsBuf, sizeof(g_rcsBuf), "rcs: DISABLED");
            return;
        }
        if (g_aiming) {
            snprintf(g_rcsBuf, sizeof(g_rcsBuf), "rcs: aimbot active, skip");
            return;
        }
        if (!localPawn || !slime::valid_address(localPawn)) {
            snprintf(g_rcsBuf, sizeof(g_rcsBuf), "rcs: no pawn");
            return;
        }

        // Sprawdz czy atakujemy przez buttons::attack (jak w referencji)
        int attackState = mem::read<int>(slime::base + cs2off::dwAttack);
        bool isAttacking = (attackState == 0x10001);
        int shots = mem::read<int>(localPawn + cs2off::m_iShotsFired);

        if (!isAttacking || shots < 1) {
            // Nie strzelamy — jesli strzelalismy poprzednio, przywroc oryginaly view
            if (g_rcsWasAttacking) {
                write_view(g_rcsOriginalView);
                g_rcsWasAttacking = false;
            }
            g_rcsOldPunchPitch = 0.f;
            g_rcsOldPunchYaw   = 0.f;
            snprintf(g_rcsBuf, sizeof(g_rcsBuf), "rcs: idle (atk=%d shots=%d)", attackState, shots);
            return;
        }

        // Pierwszy strzal — zapisz oryginalne katy
        if (shots == 1 && !g_rcsWasAttacking) {
            g_rcsOriginalView = read_view();
            g_rcsWasAttacking = true;
            snprintf(g_rcsBuf, sizeof(g_rcsBuf), "rcs: arm origView=%.2f,%.2f", g_rcsOriginalView.pitch, g_rcsOriginalView.yaw);
            return;
        }

        // Czytaj m_aimPunchCache (CUtlVector inline)
        AimPunchCache cache = mem::read<AimPunchCache>(localPawn + cs2off::m_aimPunchCache);
        if (!cache.count || !cache.data || !slime::valid_address(cache.data)) {
            snprintf(g_rcsBuf, sizeof(g_rcsBuf), "rcs: cache invalid cnt=%llu ptr=0x%llX",
                (unsigned long long)cache.count, (unsigned long long)cache.data);
            return;
        }

        // Ostatni wpis = aktualny punch (Vec3 = 12 bajtow: x,y,z)
        struct Vec3f { float x, y, z; };
        Vec3f punch = mem::read<Vec3f>(cache.data + (cache.count - 1) * sizeof(Vec3f));

        if (shots > 1) {
            QAngle view = read_view();
            QAngle out {
                clamp89(norm(view.pitch - (punch.x - g_rcsOldPunchPitch) * 2.f * globals::aimbot::rcs_x)),
                norm(view.yaw           - (punch.y - g_rcsOldPunchYaw  ) * 2.f * globals::aimbot::rcs_y),
                view.roll
            };
            write_view(out);

            snprintf(g_rcsBuf, sizeof(g_rcsBuf),
                "rcs: p=%.3f,%.3f  op=%.3f,%.3f  cnt=%llu  wrote=%.2f,%.2f",
                punch.x, punch.y, g_rcsOldPunchPitch, g_rcsOldPunchYaw,
                (unsigned long long)cache.count, out.pitch, out.yaw);
        }

        g_rcsOldPunchPitch = punch.x;
        g_rcsOldPunchYaw   = punch.y;
    }

    inline void render_rcs_debug(ImDrawList* dl, float sw, float sh) {
        dl->AddText(ImVec2(10.f, sh-50.f), IM_COL32(255,100,100,255), g_rcsBuf);
    }

    // ── debug ─────────────────────────────────────────────────────────────
    inline void render_debug(ImDrawList* dl, float sw, float sh) {
        if (!globals::debug::show) return;
        dl->AddText(ImVec2(sw-500.f, sh-30.f), IM_COL32(255,220,0,220), g_dbgBuf);
    }

    inline void render_punch_debug(ImDrawList* dl, float sw, float sh,
                                   uintptr_t pawn,
                                   float framePunchPitch, float framePunchYaw)
    {
        QAngle v = read_view();
        QAngle eye{};
        if (pawn) slime::rpm(pawn + cs2off::m_angEyeAngles, &eye, sizeof(eye));

        const char* wpnName = "unknown";
        switch (g_lastWeaponID) {
        case WEAPON_AK47:  wpnName = "AK-47";  break;
        case WEAPON_M4A4:  wpnName = "M4A4";   break;
        case WEAPON_M4A1S: wpnName = "M4A1-S"; break;
        case WEAPON_FAMAS: wpnName = "FAMAS";  break;
        case WEAPON_GALILAR: wpnName="Galil";  break;
        default: break;
        }

        char buf[256];
        snprintf(buf, sizeof(buf),
            "view=%.2f,%.2f  punch=%.3f,%.3f  EYE=%.2f,%.2f  wpn=%s  log=%d/30",
            v.pitch, v.yaw, framePunchPitch, framePunchYaw,
            eye.pitch, eye.yaw, wpnName, g_sprayCount);
        dl->AddText(ImVec2(sw*0.5f-340.f, sh*0.5f+20.f), IM_COL32(0,255,255,200), buf);

        if (GetAsyncKeyState(VK_F7)&1) {
            g_sprayCount = 0; g_lastShotsFired = 0; g_sprayCopied = false;
        }

        float x = sw*0.5f+20.f, y = sh*0.5f+36.f;
        for (int i=0; i<g_sprayCount; i++) {
            char line[64];
            snprintf(line, sizeof(line), "[%2d] p=%.3f  y=%.3f", i+1,
                g_sprayLog[i].pitch, g_sprayLog[i].yaw);
            ImU32 c = (i==g_sprayCount-1) ? IM_COL32(255,255,0,255) : IM_COL32(200,200,200,180);
            dl->AddText(ImVec2(x, y+i*13.f), c, line);
        }
    }

    // ══════════════════════════════════════════════════════════════════════
    // TRIGGERBOT — strzela gdy crosshair na widocznym wrogu
    // Stateful: LEFTDOWN w klatce N, LEFTUP w klatce N+1 — zero Sleep
    // ══════════════════════════════════════════════════════════════════════
    inline char  g_trigBuf[256]  = "trig: idle";
    inline DWORD g_trigLastShot  = 0;

    inline void triggerbot_tick(const std::array<CS2Player,64>& players,
                                const Vector3& localEye, int localTeam,
                                float punchPitch, float punchYaw)
    {
        using namespace globals::triggerbot;

        if (!enabled) {
            snprintf(g_trigBuf, sizeof(g_trigBuf), "trig: OFF");
            return;
        }
        if (!(GetAsyncKeyState(key) & 0x8000)) {
            snprintf(g_trigBuf, sizeof(g_trigBuf), "trig: key not held");
            return;
        }

        QAngle view = read_view();
        constexpr float RECOIL_SCALE = 2.f;
        QAngle crosshair { view.pitch + punchPitch * RECOIL_SCALE,
                           view.yaw   + punchYaw   * RECOIL_SCALE, 0.f };

        const CS2Player* target = nullptr;
        float bestFov = trigger_fov;
        int   bestBone = -1;

        for (const auto& p : players) {
            if (!p.valid || !p.isAlive) continue;
            if (team_check && p.team == localTeam) continue;
            if (only_visible && !p.isVisible) continue;

            if (head_only) {
                const Vector3& h = p.bonesValid ? p.bonePos[7] : p.headPos;
                float f = calc_fov(crosshair, localEye, h);
                if (f < bestFov) { bestFov = f; target = &p; bestBone = 7; }
            } else {
                static constexpr int   TRIG_BONES[]     = { 7, 6, 5, 3 };
                static constexpr float TRIG_FOV_SCALE[] = { 1.0f, 1.2f, 1.5f, 1.5f };
                for (int i = 0; i < 4; i++) {
                    int bi = TRIG_BONES[i];
                    const Vector3& bone = (p.bonesValid
                        && (p.bonePos[bi].x!=0.f || p.bonePos[bi].y!=0.f || p.bonePos[bi].z!=0.f))
                        ? p.bonePos[bi] : p.headPos;
                    float maxFov = trigger_fov * TRIG_FOV_SCALE[i];
                    float f = calc_fov(crosshair, localEye, bone);
                    if (f < maxFov && f < bestFov) {
                        bestFov = f; target = &p; bestBone = bi;
                    }
                }
            }
        }

        if (!target) {
            snprintf(g_trigBuf, sizeof(g_trigBuf), "trig: no target (fov=%.1f)", trigger_fov);
            return;
        }

        // delay cooldown
        DWORD now = GetTickCount();
        if ((int)(now - g_trigLastShot) < delay_ms) {
            snprintf(g_trigBuf, sizeof(g_trigBuf), "trig: cooldown %dms", delay_ms);
            return;
        }

        // hitchance roll — mt19937 zamiast rand() (nie-deterministyczny seed)
        static std::mt19937 s_rng([](){
            std::random_device rd;
            return rd.entropy() > 0.0 ? rd() : (uint32_t)std::chrono::steady_clock::now().time_since_epoch().count();
        }());
        static std::uniform_real_distribution<float> s_dist(0.f, 100.f);
        float roll = s_dist(s_rng);
        if (roll > hitchance) {
            snprintf(g_trigBuf, sizeof(g_trigBuf), "trig: %s MISS(%.0f>%.0f%%)",
                target->name, roll, hitchance);
            return;
        }

        // FIRE — DOWN+UP atomicznie w jednym SendInput (nie moze sie zawiesic)
        INPUT inp[2]{};
        inp[0].type = INPUT_MOUSE; inp[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        inp[1].type = INPUT_MOUSE; inp[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput(2, inp, sizeof(INPUT));
        g_trigLastShot = now;

        snprintf(g_trigBuf, sizeof(g_trigBuf), "trig: FIRE %s b%d fov=%.2f",
            target->name, bestBone, bestFov);
    }

    inline void render_triggerbot_debug(ImDrawList* dl, float sw, float sh) {
        if (!globals::triggerbot::enabled) return;
        dl->AddText(ImVec2(10.f, sh-70.f), IM_COL32(100,255,100,255), g_trigBuf);
    }
}
