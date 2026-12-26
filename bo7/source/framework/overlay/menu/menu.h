#pragma once
#include "../../../utility/globals.h"
#include "../imgui/imgui.h"
#include <Windows.h>

namespace menu
{
    // key name helper
    static const char* key_name(int vk) {
        switch (vk) {
        case VK_RBUTTON: return "RMB";
        case VK_LBUTTON: return "LMB";
        case VK_MBUTTON: return "MMB";
        case VK_XBUTTON1: return "M4";
        case VK_XBUTTON2: return "M5";
        case VK_SHIFT:   return "SHIFT";
        case VK_CONTROL: return "CTRL";
        case VK_MENU:    return "ALT";
        case VK_CAPITAL: return "CAPS";
        default: {
            static char buf[8];
            buf[0] = (char)vk; buf[1] = '\0';
            return buf;
        }
        }
    }

    inline bool  g_bindCapture    = false;
    inline char  g_bindLabel[64]  = "";  // ktory binding aktualnie czeka na klawisz
    inline DWORD g_bindOpenedAt   = 0;   // czas otwarcia (debounce — nie wylapuj klawisza ktory otworzyl)

    static void keybind_button(const char* label, int& key) {
        bool thisCapturing = g_bindCapture && (strcmp(g_bindLabel, label) == 0);

        char buf[48];
        if (thisCapturing) {
            snprintf(buf, sizeof(buf), "[nacisnij klawisz]##%s", label);
        } else {
            snprintf(buf, sizeof(buf), "%s##%s", key_name(key), label);
        }

        if (ImGui::Button(buf, ImVec2(140, 0))) {
            g_bindCapture = true;
            strncpy_s(g_bindLabel, label, sizeof(g_bindLabel)-1);
            g_bindOpenedAt = GetTickCount();
        }

        if (thisCapturing) {
            // czekaj min 200ms zeby nie wylapac klawisza ktory otworzyl binding
            if ((int)(GetTickCount() - g_bindOpenedAt) > 200) {
                // sprawdz klawisze — takze boczne przyciski myszy
                static const int SCAN_KEYS[] = {
                    VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2,
                    VK_SHIFT, VK_CONTROL, VK_MENU, VK_CAPITAL,
                    'A','B','C','D','E','F','G','H','I','J','K','L','M',
                    'N','O','P','Q','R','S','T','U','V','W','X','Y','Z',
                    VK_F1,VK_F2,VK_F3,VK_F4,VK_F5,VK_F6,
                    VK_F7,VK_F8,VK_F9,VK_F10,VK_F11,VK_F12,
                    VK_NUMPAD0,VK_NUMPAD1,VK_NUMPAD2,VK_NUMPAD3,VK_NUMPAD4,
                    VK_INSERT,VK_DELETE,VK_HOME,VK_END,VK_PRIOR,VK_NEXT,
                    VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,
                };
                for (int vk : SCAN_KEYS) {
                    if (GetAsyncKeyState(vk) & 0x8000) {
                        key = vk;
                        g_bindCapture = false;
                        break;
                    }
                }
                // ESC = anuluj
                if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
                    g_bindCapture = false;
                }
            }
        }
    }

    inline void menu()
    {
        ImGui::SetNextWindowSize(ImVec2(520, 520), ImGuiCond_Once);
        ImGui::Begin("CS2 External  |  INSERT = toggle  /  END = exit");

        // ── TABS ─────────────────────────────────────────────────────────
        if (ImGui::BeginTabBar("##tabs")) {

            // ═══════════════════════════════════════════════════════ ESP ══
            if (ImGui::BeginTabItem("ESP")) {
                ImGui::Checkbox("Enable ESP", &globals::visual::render_enabled);
                ImGui::Separator();

                if (!globals::visual::render_enabled) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.4f);

                ImGui::Columns(2, nullptr, false);

                ImGui::Checkbox("Box",          &globals::visual::box_enabled);
                ImGui::Checkbox("Health bar",   &globals::visual::healthbar_enabled);
                ImGui::Checkbox("HP number",    &globals::visual::hp_number_enabled);
                ImGui::Checkbox("Armor",        &globals::visual::armor_enabled);
                ImGui::Checkbox("Name",         &globals::visual::name_enabled);

                ImGui::NextColumn();

                ImGui::Checkbox("Distance",     &globals::visual::distance_enabled);
                ImGui::Checkbox("Snaplines",    &globals::visual::snapline_enabled);
                ImGui::Checkbox("Steam64 ID",   &globals::visual::steamid_enabled);
                ImGui::Checkbox("Skeleton",     &globals::visual::skeleton_enabled);
                ImGui::Checkbox("Skip teammates", &globals::visual::team_check);

                ImGui::Columns(1);
                ImGui::Separator();

                ImGui::SliderFloat("Max distance (m)", &globals::visual::max_distance, 10.f, 1000.f, "%.0f");

                ImGui::Spacing();
                ImGui::Text("Enemy");    ImGui::SameLine(80);
                ImGui::ColorEdit4("##ec", globals::visual::box_colorE,
                    ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
                ImGui::SameLine(0, 20);
                ImGui::Text("Teammate"); ImGui::SameLine();
                ImGui::ColorEdit4("##tc", globals::visual::box_colorT,
                    ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);

                if (!globals::visual::render_enabled) ImGui::PopStyleVar();

                ImGui::EndTabItem();
            }

            // ═══════════════════════════════════════════════════ AIMBOT ══
            if (ImGui::BeginTabItem("Aimbot")) {
                ImGui::Checkbox("Enable Aimbot", &globals::aimbot::enabled);
                ImGui::Separator();

                if (!globals::aimbot::enabled) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.4f);

                // hold key
                ImGui::Text("Hold key");
                ImGui::SameLine(110);
                keybind_button("aim_key", globals::aimbot::key);

                ImGui::SliderFloat("FOV",    &globals::aimbot::fov,    1.f,  30.f, "%.1f deg");
                ImGui::SliderFloat("Smooth", &globals::aimbot::smooth, 1.f, 30.f, "%.1f");
                ImGui::TextDisabled("  1 = instant  |  higher = smoother/slower");

                ImGui::Spacing();
                ImGui::Checkbox("Show FOV circle", &globals::aimbot::show_fov);
                if (globals::aimbot::show_fov) {
                    ImGui::SameLine(0, 10);
                    ImGui::ColorEdit4("##fovcol", globals::aimbot::fov_color,
                        ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
                    ImGui::Checkbox("FOV follows crosshair recoil", &globals::aimbot::fov_follows_crosshair);
                    ImGui::TextDisabled("  wlacz gdy masz 'crosshair recoil' w CS2");
                }

                ImGui::Spacing();
                ImGui::Spacing();
                ImGui::Text("Target bone");
                ImGui::SameLine(110);
                {
                    static const char* bone_names[] = {
                        "Head",
                        "Neck",
                        "Chest",
                        "Pelvis",
                        "Nearest (dynamic)"
                    };
                    ImGui::SetNextItemWidth(160.f);
                    ImGui::Combo("##target_bone", &globals::aimbot::target_bone, bone_names, 5);
                }
                ImGui::TextDisabled("  Nearest = celuje w kosc najblizej celownika");

                ImGui::Spacing();
                ImGui::Checkbox("Skip teammates (uncheck = ALL)", &globals::aimbot::team_check);
                ImGui::Checkbox("Only visible targets", &globals::aimbot::only_visible);

                if (!globals::aimbot::enabled) ImGui::PopStyleVar();

                ImGui::Separator();
                ImGui::Spacing();
                ImGui::TextColored({1,0.8f,0.2f,1}, "Recoil Control (RCS)");

                ImGui::Checkbox("Enable RCS", &globals::aimbot::rcs_enabled);
                if (!globals::aimbot::rcs_enabled) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.4f);

                ImGui::SliderFloat("RCS Pitch (X)", &globals::aimbot::rcs_x, 0.f, 2.f, "%.2f");
                ImGui::SliderFloat("RCS Yaw   (Y)", &globals::aimbot::rcs_y, 0.f, 2.f, "%.2f");
                ImGui::TextDisabled("  0=off  1=full comp  2=over-comp");
                ImGui::TextDisabled("  RCS integrates with aimbot when aim key held.");
                ImGui::TextDisabled("  Standalone when aimbot key not held.");

                if (!globals::aimbot::rcs_enabled) ImGui::PopStyleVar();

                ImGui::EndTabItem();
            }

            // ═══════════════════════════════════════════════ TRIGGERBOT ══
            if (ImGui::BeginTabItem("Trigger")) {
                ImGui::Checkbox("Enable Triggerbot", &globals::triggerbot::enabled);
                ImGui::Separator();

                if (!globals::triggerbot::enabled) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.4f);

                // hold key
                ImGui::Text("Hold key");
                ImGui::SameLine(110);
                keybind_button("trig_key", globals::triggerbot::key);
                ImGui::SameLine();
                if (ImGui::SmallButton("M4")) globals::triggerbot::key = VK_XBUTTON1;
                ImGui::SameLine();
                if (ImGui::SmallButton("M5")) globals::triggerbot::key = VK_XBUTTON2;
                ImGui::SameLine();
                if (ImGui::SmallButton("RMB")) globals::triggerbot::key = VK_RBUTTON;
                ImGui::SameLine();
                if (ImGui::SmallButton("SHIFT")) globals::triggerbot::key = VK_SHIFT;

                ImGui::SliderFloat("Hitchance", &globals::triggerbot::hitchance, 0.f, 100.f, "%.0f%%");
                ImGui::SliderFloat("Trigger FOV", &globals::triggerbot::trigger_fov, 0.5f, 5.f, "%.1f deg");
                ImGui::SliderInt("Delay (ms)", &globals::triggerbot::delay_ms, 0, 200, "%d ms");
                ImGui::TextDisabled("  delay = czas po namierzeniu zanim strzeli");

                ImGui::Spacing();
                ImGui::Checkbox("Head only", &globals::triggerbot::head_only);
                ImGui::Checkbox("Skip teammates##trig", &globals::triggerbot::team_check);
                ImGui::Checkbox("Only visible##trig", &globals::triggerbot::only_visible);

                if (!globals::triggerbot::enabled) ImGui::PopStyleVar();

                ImGui::EndTabItem();
            }

            // ════════════════════════════════════════════════════════ MISC ══
            if (ImGui::BeginTabItem("Misc")) {

                // ── Movement ──
                ImGui::TextColored({0.5f,1,0.5f,1}, "Movement");
                ImGui::Checkbox("Bunny Hop",   &globals::misc::bhop);
                ImGui::SameLine(160);
                ImGui::Checkbox("Auto Strafe", &globals::misc::autostrafe);

                ImGui::Separator();

                // ── FOV ──
                ImGui::TextColored({0.5f,1,0.5f,1}, "FOV");
                ImGui::Checkbox("FOV Changer", &globals::misc::fov_changer);
                if (globals::misc::fov_changer) {
                    ImGui::SliderInt("FOV value", &globals::misc::fov_value, 60, 130);
                }

                ImGui::Separator();

                // ── Viewmodel ──
                ImGui::TextColored({0.5f,1,0.5f,1}, "Viewmodel");
                ImGui::Checkbox("Custom viewmodel", &globals::misc::viewmodel);
                if (globals::misc::viewmodel) {
                    ImGui::SliderFloat("VM X", &globals::misc::vm_x,   -10.f, 10.f, "%.2f");
                    ImGui::SliderFloat("VM Y", &globals::misc::vm_y,   -10.f, 10.f, "%.2f");
                    ImGui::SliderFloat("VM Z", &globals::misc::vm_z,   -10.f, 10.f, "%.2f");
                    ImGui::SliderFloat("VM FOV", &globals::misc::vm_fov, 30.f, 120.f, "%.0f");
                }

                ImGui::Separator();

                // ── Settings ──
                ImGui::TextColored({0.5f,1,0.5f,1}, "Settings");
                ImGui::Checkbox("VSync",        &globals::settings::vsync);
                ImGui::Checkbox("Debug overlay",&globals::debug::show);

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::End();
    }
}
