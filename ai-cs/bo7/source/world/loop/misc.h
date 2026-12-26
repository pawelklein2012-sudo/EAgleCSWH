#pragma once
#include "../engine/sdk/cs2/cs2_offsets.h"
#include "../../utility/globals.h"
#include "../../utility/kernel/comm.h"
#include <Windows.h>
#include <cmath>

namespace misc
{
    inline uintptr_t g_localPawn = 0;

    // ── bhop ──────────────────────────────────────────────────────────────
    // Prawidlowa logika external bhop w CS2:
    // - gracze trzyma SPACE
    // - gdy bylismy w powietrzu A TERAZ ladujemy -> wyslij KEYDOWN SPACE
    // - gdy bylismy na ziemi A TERAZ wchodzimy w powietrze -> wyslij KEYUP SPACE
    // Efekt: gra otrzymuje skok dokladnie w momencie ladowania
    inline void bhop_tick() {
        if (!globals::misc::bhop) return;
        if (!g_localPawn) return;
        if (!(GetAsyncKeyState(VK_SPACE) & 0x8000)) return;

        static bool wasOnGround = false;

        uint32_t flags = mem::read<uint32_t>(g_localPawn + cs2off::m_fFlags);
        bool onGround = (flags & 1);

        if (onGround && !wasOnGround) {
            // wlasnie wyladowalismy - wyslij SPACE DOWN zeby wyskoczyc
            INPUT inp[2] = {};
            inp[0].type    = INPUT_KEYBOARD;
            inp[0].ki.wVk  = VK_SPACE;
            inp[1].type    = INPUT_KEYBOARD;
            inp[1].ki.wVk  = VK_SPACE;
            inp[1].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(2, inp, sizeof(INPUT));
        }

        wasOnGround = onGround;
    }

    // ── autostrafe ────────────────────────────────────────────────────────
    // Prawidlowa logika: w powietrzu, strafe w kierunku ruchu myszy
    // Wysylamy KEYDOWN na czas jednego tiku, potem KEYUP
    inline void autostrafe_tick() {
        if (!globals::misc::autostrafe) return;
        if (!g_localPawn) return;

        uint32_t flags = mem::read<uint32_t>(g_localPawn + cs2off::m_fFlags);
        bool onGround = (flags & 1);
        if (onGround) return;

        static POINT lastCursor{};
        POINT cur{};
        GetCursorPos(&cur);
        int dx = cur.x - lastCursor.x;
        lastCursor = cur;

        if (dx == 0) return;

        WORD vk = (dx > 0) ? 'D' : 'A';

        INPUT inp[2] = {};
        inp[0].type   = INPUT_KEYBOARD;
        inp[0].ki.wVk = vk;
        inp[1].type   = INPUT_KEYBOARD;
        inp[1].ki.wVk = vk;
        inp[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(2, inp, sizeof(INPUT));
    }

    // ── FOV changer ───────────────────────────────────────────────────────
    inline void fov_tick() {
        if (!g_localPawn) return;
        if (!globals::misc::fov_changer) return;

        uintptr_t camSvc = mem::read<uintptr_t>(g_localPawn + cs2off::m_pCameraServices);
        if (!camSvc || !slime::valid_address(camSvc)) return;

        int target = globals::misc::fov_value;
        slime::wpm(camSvc + cs2off::m_iFOV, &target, sizeof(int));
    }

    // ── viewmodel ─────────────────────────────────────────────────────────
    // m_flViewmodelOffset* sa na C_CSPlayerPawn (nie na viewmodel entity)
    // Serwer resetuje je co tick - piszemy co tick zeby nadpisac
    inline void viewmodel_tick() {
        if (!g_localPawn) return;
        if (!globals::misc::viewmodel) return;

        float vx  = globals::misc::vm_x;
        float vy  = globals::misc::vm_y;
        float vz  = globals::misc::vm_z;
        float vfov = globals::misc::vm_fov;

        slime::wpm(g_localPawn + cs2off::m_flViewmodelOffsetX, &vx,   sizeof(float));
        slime::wpm(g_localPawn + cs2off::m_flViewmodelOffsetY, &vy,   sizeof(float));
        slime::wpm(g_localPawn + cs2off::m_flViewmodelOffsetZ, &vz,   sizeof(float));
        slime::wpm(g_localPawn + cs2off::m_flViewmodelFOV,     &vfov, sizeof(float));
    }

    // ── tick all ──────────────────────────────────────────────────────────
    inline void tick(uintptr_t localPawn) {
        g_localPawn = localPawn;
        bhop_tick();
        autostrafe_tick();
        fov_tick();
        viewmodel_tick();
    }
}
