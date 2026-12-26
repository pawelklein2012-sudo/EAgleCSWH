#pragma once
#include "../engine/cache/cache.h"

inline std::string ConvertDistanceToString(float dist) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%.1fM", dist);
    return std::string(buf);
}

inline bool box(const Vector3& ent_position, Vector4& box) {
    Vector2 headScreen, feetScreen;
    Vector3 headPos = ent_position;
    headPos.z += 70.0f; // estimated pos, you can do that with real bones 

    Vector3 feetPos = ent_position;
    if (!engine::client::w2s(headPos, headScreen) || !engine::client::w2s(feetPos, feetScreen)) {
        return false;
    }

    float height = abs(headScreen.y - feetScreen.y);
    float width = height * 0.45f;

    if (height <= 0 || width <= 0) {
        return false;
    }

    box.x = headScreen.x - width / 2;
    box.y = headScreen.y;
    box.z = width;
    box.w = height;

    return true;
}

inline th g_cache_system;

inline void renderLoop()
{

    const auto& entities = g_cache_system.get_entities();

    if (entities.empty()) {
        return;
    }

    const gInfo* game = g_cache_system.get_game_info();
    if (!game || !game->inGame) {
        return;
    }

    for (const auto& ent : entities) {

        Vector3 ent_position = ent.position;
        if (ent_position.is_zero())
            continue;

        const float ent_distance = static_cast<float>(ent.distance);

        Vector4 bbox{};
        if (!box(ent_position, bbox))
            continue;

        if (bbox.x <= 0 || bbox.y <= 0 || bbox.z <= 0 || bbox.w <= 0)
            continue;

        if (globals::visual::render_enabled && ent_distance < globals::visual::max_distance) {

            ImColor render_color = ent.isVisible
                ? ImColor(0, 255, 0, 255)

                : ImColor(255, 0, 0, 255);

            if (globals::visual::box_enabled) {

                ImGui::GetBackgroundDrawList()->AddRect(
                    ImVec2(bbox.x - 1, bbox.y - 1),
                    ImVec2(bbox.x + bbox.z + 1, bbox.y + bbox.w + 1),
                    ImColor(0, 0, 0, 255),
                    0.0f,
                    0,
                    2.0f
                );

                ImGui::GetBackgroundDrawList()->AddRect(
                    ImVec2(bbox.x, bbox.y),
                    ImVec2(bbox.x + bbox.z, bbox.y + bbox.w),
                    render_color,
                    0.0f,
                    0,
                    1.0f
                );
            }

            if (globals::visual::distance_enabled) {
                const std::string dist_str = ConvertDistanceToString(static_cast<int>(ent_distance));
                const float text_width = ImGui::CalcTextSize(dist_str.c_str()).x;
                const float text_x = bbox.x + bbox.z * 0.5f - text_width * 0.5f;
                const float text_y = bbox.y + bbox.w + 2;

                ImGui::GetBackgroundDrawList()->AddText(
                    ImVec2(text_x + 1, text_y + 1),
                    ImColor(0, 0, 0, 255),
                    dist_str.c_str()
                );
                ImGui::GetBackgroundDrawList()->AddText(
                    ImVec2(text_x, text_y),
                    render_color,
                    dist_str.c_str()
                );
            }

        }
    }
}