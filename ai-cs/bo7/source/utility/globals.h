#pragma once
#include <Windows.h>

namespace globals
{
    namespace settings
    {
        inline bool vsync = false;
    }

    namespace debug
    {
        inline bool show       = false;
        inline bool show_chain = false;  // F8 = entity chain debugger
        inline bool show_bones = false;  // F9 = bone path debugger
    }

    namespace visual
    {
        inline bool  render_enabled    = true;

        inline bool  box_enabled       = true;
        inline float box_colorE[4]     = { 1.0f, 0.2f, 0.2f, 1.0f };
        inline float box_colorT[4]     = { 0.2f, 0.5f, 1.0f, 1.0f };

        inline bool  healthbar_enabled = true;
        inline bool  name_enabled      = true;
        inline bool  hp_number_enabled = true;
        inline bool  armor_enabled     = false;
        inline bool  distance_enabled  = true;
        inline float max_distance      = 500.0f;
        inline bool  snapline_enabled  = false;
        inline bool  steamid_enabled   = false;
        inline bool  skeleton_enabled  = false;

        // team filter: true=skip teammates, false=draw all
        inline bool  team_check        = true;
    }

    namespace aimbot
    {
        // wybor kości
        enum BoneTarget : int {
            BONE_TARGET_HEAD    = 0,  // bone 7
            BONE_TARGET_NECK    = 1,  // bone 6 (spine3)
            BONE_TARGET_CHEST   = 2,  // bone 5 (spine2)
            BONE_TARGET_PELVIS  = 3,  // bone 3 (lowerSpine)
            BONE_TARGET_NEAREST = 4,  // dynamicznie - najblizej celownika
        };
        inline int   target_bone  = BONE_TARGET_HEAD;

        inline bool  enabled      = false;
        inline int   key          = VK_RBUTTON;
        inline float fov          = 5.0f;
        inline float smooth       = 10.0f;
        inline bool  show_fov     = true;
        inline float fov_color[4] = { 1.f, 1.f, 1.f, 0.35f };
        inline bool  fov_follows_crosshair = true;  // gdy wlaczone crosshair recoil w CS2
        inline bool  team_check   = true;
        inline bool  only_visible = true;  // celuj tylko w widocznych
        inline bool  rcs_enabled  = false;  // domyslnie OFF — offset jeszcze nie dziala
        inline float rcs_x        = 1.0f;
        inline float rcs_y        = 1.0f;
    }

    namespace triggerbot
    {
        inline bool  enabled      = false;
        inline int   key          = VK_XBUTTON1;  // mouse4 (side button)
        inline float hitchance    = 80.f;         // % szans na strzal (slider 0-100)
        inline float trigger_fov  = 1.5f;         // max odleglosc kata do bonu (stopnie)
        inline bool  team_check   = true;
        inline bool  only_visible = true;         // WYMAGA isVisible
        inline int   delay_ms     = 10;           // opoznienie przed strzalem (ms)
        inline bool  head_only    = false;        // true = tylko headshot
    }

    namespace misc
    {
        inline bool  bhop           = false;
        inline bool  autostrafe     = false;

        inline bool  fov_changer    = false;
        inline int   fov_value      = 103;  // default CS2 fov

        inline bool  viewmodel      = false;
        inline float vm_x           = 0.f;
        inline float vm_y           = 0.f;
        inline float vm_z           = 0.f;
        inline float vm_fov         = 68.f;
    }
}
