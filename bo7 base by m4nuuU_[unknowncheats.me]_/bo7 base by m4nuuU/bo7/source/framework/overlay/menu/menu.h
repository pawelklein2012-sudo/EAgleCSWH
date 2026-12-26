#pragma once

namespace menu
{
	inline void menu()
	{
		ImGui::SetNextWindowSize(ImVec2(500, 400), ImGuiCond_Once);
		if (!ImGui::Begin("Menu"))
		{
			ImGui::End();
			return;
		}

		if (ImGui::CollapsingHeader("Settings", ImGuiTreeNodeFlags_DefaultOpen))
		{
			ImGui::Checkbox("VSync", &globals::settings::vsync);
		}

		if (ImGui::CollapsingHeader("Visual", ImGuiTreeNodeFlags_DefaultOpen))
		{
			ImGui::Checkbox("Enable Render", &globals::visual::render_enabled);

			if (globals::visual::render_enabled)
			{
				ImGui::Checkbox("Box", &globals::visual::box_enabled);
				ImGui::Checkbox("Name", &globals::visual::name_enabled);
				ImGui::Checkbox("Distance", &globals::visual::distance_enabled);

				ImGui::SliderFloat(
					"Max Distance",
					&globals::visual::max_distance,
					50.0f,
					1000.0f,
					"%.0f"
				);
			}
		}

		ImGui::End();
	}
}

