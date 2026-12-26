#pragma once
#include "sdk/offsets.h"
#include "../../utility/globals.h"
#include "../../utility/kernel/comm.h"
#include "../../utility/math/vec.h"
#include "sdk/def/def.h"
#include <sstream>

class entInfo
{
public:
	uintptr_t player;
	uintptr_t localPlayer;
	Vector3 position;
	bool isVisible;
	int i;
	float distance;
	std::string name;
};

class gInfo
{
public:
	bool inGame;
	int playerCount;
	uintptr_t clientInfo;
	uintptr_t clientBase;
	uintptr_t boneBase;
	int index;
	uintptr_t localPlayer;
	uint8_t localTeam;
	Vector3 localPos;
	RefDef_T refdef;
};

namespace engine
{
	namespace client
	{
		inline bool is_user_in_game()
		{
			return mem::read<int32_t>(slime::base + offsets::game_mode) > 1;
		}

		inline int32_t player_count()
		{
			const int32_t count =
				mem::read<int32_t>(slime::base + offsets::game_mode);

			return count;
		}

		Vector3 retrieve_camera_posistion()
		{
			const uintptr_t player_camera =
				mem::read<uintptr_t>(slime::base + offsets::camera_base);

			if (player_camera == 0)
				return {};

			return mem::read<Vector3>(player_camera + offsets::camera_pos);
		}

		auto units_to_m(float units) -> float {
			return units * 0.0254;
		}

		bool world_to_screen(
			Vector3 world,
			Vector2& out,
			Vector3 cam_pos,
			const RefDef_T& refdef
		)
		{
			Vector3 local = world - cam_pos;

			Vector3 trans;
			trans.x = local.Dot(refdef.axis[RIGHT_VEC]);
			trans.y = local.Dot(refdef.axis[UP_VEC]);
			trans.z = local.Dot(refdef.axis[FORWARD_VEC]);

			if (trans.z < 0.01f)
				return false;

			out.x = (refdef.width * 0.5f) * (1.f - (trans.x / refdef.fov.x / trans.z));
			out.y = (refdef.height * 0.5f) * (1.f - (trans.y / refdef.fov.y / trans.z));

			if (out.x < 1.f || out.y < 1.f ||
				out.x > refdef.width || out.y > refdef.height)
				return false;

			return true;
		}

		bool w2s(Vector3 world, Vector2& screen)
		{
			uintptr_t refdef_ptr = DecryptRefDef->GetRefDef();
			if (refdef_ptr == 0)
				return false;

			RefDef_T refdef = mem::read<RefDef_T>(refdef_ptr);

			return world_to_screen(
				world,
				screen,
				retrieve_camera_posistion(),
				refdef
			);
		}
	}

	namespace player
	{
		inline bool is_player_valid(uintptr_t pAddr)
		{
			bool response = mem::read<bool>(pAddr + offsets::player::valid);
			return response;
		}

		inline int local_player_index(uintptr_t clientBase, uintptr_t clientInfo)
		{
			auto index = mem::read<uintptr_t>(clientInfo + offsets::local_index);
			int read_return = mem::read<int>(index + offsets::local_index_pos);
			return read_return;
		}

		inline Vector3 get_position(uintptr_t pAddr)
		{
			auto local_position = mem::read<uintptr_t>(pAddr + offsets::player::pos);
			Vector3 final_pos = mem::read<Vector3>(local_position + 0x80);
			return final_pos;
		}

		int is_visible(uint32_t p_index)
		{
			auto sighted_enemy_fools = mem::read<client_bits_t>((uintptr_t)decrypt_client_info() + offsets::o_visible_bit);
			auto bitmask = 0x80000000 >> (p_index & 0x1F);
			return sighted_enemy_fools.array[p_index >> 5] & bitmask;
		}

		uint8_t team_id_check(uintptr_t player) {
			return mem::read<uint8_t>(player + offsets::player::team);
		}
	}
}