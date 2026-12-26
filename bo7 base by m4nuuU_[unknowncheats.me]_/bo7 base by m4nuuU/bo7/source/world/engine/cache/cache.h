#pragma once
#include "../engine.h"
#include <thread>
#include <atomic>
#include <vector>
#include <chrono>

struct game_info_buffer {
    gInfo data{};
    bool valid{ false };
};

struct entity_buffer {
    std::vector<entInfo> data;
    entity_buffer() { data.reserve(128); }
};

class th {
public:
    void start() {
        if (running.load(std::memory_order_relaxed))
            return;

        running.store(true, std::memory_order_relaxed);

        t0 = std::thread(&th::thread_cache_game, this);
        t1 = std::thread(&th::thread_cache_entities, this);
    }

    void stop() {
        running.store(false, std::memory_order_relaxed);

        if (t0.joinable()) t0.join();
        if (t1.joinable()) t1.join();
    }

    const gInfo* get_game_info() const {
        int idx = game_read_idx.load(std::memory_order_acquire);
        return game_buffers[idx].valid ? &game_buffers[idx].data : nullptr;
    }

    const std::vector<entInfo>& get_entities() const {
        int idx = entity_read_idx.load(std::memory_order_acquire);
        return entity_buffers[idx].data;
    }

private:

    std::thread t0, t1;
    std::atomic<bool> running{ false };

    game_info_buffer game_buffers[2]{};
    entity_buffer    entity_buffers[2]{};

    std::atomic<int> game_write_idx{ 0 };
    std::atomic<int> game_read_idx{ 1 };

    std::atomic<int> entity_write_idx{ 0 };
    std::atomic<int> entity_read_idx{ 1 };

private:
    void thread_cache_game() {
        while (running.load(std::memory_order_relaxed)) {
            const int w = game_write_idx.load(std::memory_order_relaxed);
            auto& buf = game_buffers[w];

            buf.valid = false;

            if (engine::client::is_user_in_game()) {
                gInfo info{};
                info.inGame = true;
                info.playerCount = engine::client::player_count();

                if (info.playerCount > 0) {
                    info.clientInfo = decrypt_client_info();
                    info.clientBase = decrypt_client_base(info.clientInfo);
                    info.index = engine::player::local_player_index(info.clientBase, info.clientInfo);
                    info.localPlayer = info.clientBase + (info.index * offsets::player::size);
                    info.boneBase = decrypt_bone_base();

                    info.localPos = engine::player::get_position(info.localPlayer);
                    info.localTeam = engine::player::team_id_check(info.localPlayer);

                    buf.data = info;
                    buf.valid = true;
                }
            }

            game_read_idx.store(w, std::memory_order_release);
            game_write_idx.store(w ^ 1, std::memory_order_relaxed);

            std::this_thread::sleep_for(std::chrono::milliseconds(1)); // this will secure that our cpu does not go at like 100% usage xD
        }
    }

    void thread_cache_entities() {
        while (running.load(std::memory_order_relaxed)) {
            const int w = entity_write_idx.load(std::memory_order_relaxed);
            auto& buf = entity_buffers[w];
            buf.data.clear();

            const gInfo* game = get_game_info();
            if (game) {
                buf.data.reserve(game->playerCount);

                for (int i = 0; i < game->playerCount; ++i) {
                    uintptr_t player = game->clientBase + (i * offsets::player::size);

                    if (!engine::player::is_player_valid(player))
                        continue;

                    Vector3 pos = engine::player::get_position(player);
                    if (pos.is_zero())
                        continue;

                    entInfo ent{};
                    ent.player = player;
                    ent.localPlayer = game->localPlayer;
                    ent.position = pos;
                    ent.i = i;
                    ent.isVisible = engine::player::is_visible(i) != 0;
                    ent.distance = engine::client::units_to_m(
                        game->localPos.distance_to(pos)
                    );

                    buf.data.emplace_back(ent);
                }
            }

            entity_read_idx.store(w, std::memory_order_release);
            entity_write_idx.store(w ^ 1, std::memory_order_relaxed);

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
};

