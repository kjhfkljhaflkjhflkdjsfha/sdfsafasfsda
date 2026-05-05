#include "../Core/Offsets.h"
#include "../Core/Memory.h"
#include "Requeriments/imgui.h"
#include "Requeriments/imgui_impl_win32.h"
#include "Requeriments/imgui_impl_dx11.h"
#include "Utils/Variables/index.h"
#include "../Core/Engine.h"
#include "../Driver/Driver.hpp"
#include <iostream>
#include <sstream>
#include <iomanip>

extern bool menu_visible;

bool showmenu = true;
Engine engine = Engine();

static int frame_count = 0;
static float last_fps = 0.0f;
static auto last_time = std::chrono::steady_clock::now();
static uint64_t last_gworld = 0;
static uint64_t last_controller = 0;
static uint64_t last_pawn = 0;

void Render(HWND hwnd)
{
    frame_count++;
    auto current_time = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(current_time - last_time);
    if (elapsed.count() >= 1000) {
        last_fps = (float)frame_count * 1000.0f / elapsed.count();
        frame_count = 0;
        last_time = current_time;
    }

    // Update game state
    engine.Update();
    engine.EntityList();
    engine.RobotList();
    engine.WorldList();

    if (showmenu != menu_visible) {
        showmenu = menu_visible;
    }

    ImDrawList* drawList = ImGui::GetForegroundDrawList();

    if (var::enableesp) {
        engine.RenderEsp();
    }

    engine.AimAssistence();

    if (showmenu) {
        LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
        if (exStyle & WS_EX_TRANSPARENT) {
            SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle & ~WS_EX_TRANSPARENT);
        }
        ShowWindow(hwnd, SW_SHOW);

        ImGui::SetNextWindowSize(ImVec2(700.f, 500.f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(0.97f);

        if (ImGui::Begin("Support Cheats Debug", nullptr,
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar))
        {
            if (ImGui::BeginTabBar("##DebugTabs"))
            {
                // =================== MEMORY TAB ===================
                if (ImGui::BeginTabItem("Memory Debug"))
                {
                    ImGui::Text("=== BASE ADDRESS ===");
                    ImGui::Text("Base Address (virtualaddy): 0x%llx", virtualaddy);
                    ImGui::Text("UWorld Offset: 0x%x", (unsigned)Offsets::UWorld);
                    ImGui::Text("UWorld Address: 0x%llx (base + offset)", virtualaddy + Offsets::UWorld);

                    ImGui::Separator();
                    ImGui::Text("=== POINTER CHAIN ===");

                    // Manually read UWorld
                    uint64_t uworld_ptr = virtualaddy + Offsets::UWorld;
                    uint64_t gworld = Memory::read<uint64_t>(uworld_ptr);
                    ImGui::Text("GWorld @ 0x%llx: 0x%llx %s",
                        uworld_ptr, gworld,
                        (gworld != last_gworld) ? "[CHANGING]" : "");
                    last_gworld = gworld;

                    if (gworld) {
                        uint64_t game_instance = Memory::read<uint64_t>(gworld + Offsets::GameInstance);
                        ImGui::Text("  -> GameInstance @ +0x%x: 0x%llx",
                            (unsigned)Offsets::GameInstance, game_instance);

                        if (game_instance) {
                            uint64_t local_players = Memory::read<uint64_t>(game_instance + Offsets::LocalPlayers);
                            ImGui::Text("    -> LocalPlayers @ +0x%x: 0x%llx",
                                (unsigned)Offsets::LocalPlayers, local_players);

                            if (local_players) {
                                uint64_t local_player = Memory::read<uint64_t>(local_players);
                                ImGui::Text("      -> LocalPlayer[0] @ +0: 0x%llx", local_player);

                                if (local_player) {
                                    uint64_t player_controller = Memory::read<uint64_t>(local_player + Offsets::APlayerController);
                                    ImGui::Text("        -> PlayerController @ +0x%x: 0x%llx %s",
                                        (unsigned)Offsets::APlayerController, player_controller,
                                        (player_controller != last_controller) ? "[CHANGING]" : "");
                                    last_controller = player_controller;
                                }
                            }
                        }
                    }

                    ImGui::Separator();
                    ImGui::Text("=== CURRENT STATE ===");
                    ImGui::Text("FPS: %.1f", last_fps);
                    ImGui::Text("PlayerController: 0x%llx", (uint64_t)engine.PlayerController);
                    ImGui::Text("GWorld: 0x%llx", (uint64_t)engine.GWorld);
                    ImGui::Text("AcknowledgedPawn: 0x%llx", (uint64_t)engine.AcknowledgedPawn);
                    ImGui::Text("Camera Pos: %.1f, %.1f, %.1f",
                        engine.g_Camera.Location.x,
                        engine.g_Camera.Location.y,
                        engine.g_Camera.Location.z);

                    ImGui::EndTabItem();
                }

                // =================== CACHE TAB ===================
                if (ImGui::BeginTabItem("Cache"))
                {
                    ImGui::Text("Players in cache: %zu", engine.playerCache.size());
                    ImGui::Text("Robots in cache: %zu", engine.robotCache.size());
                    ImGui::Text("World items in cache: %zu", engine.worldCache.size());

                    if (ImGui::TreeNode("Player Cache Details")) {
                        for (const auto& [key, entry] : engine.playerCache) {
                            ImGui::BulletText("0x%llx: %s (health: %.1f, drawing: %s)",
                                key, entry.ActorName.c_str(), entry.health,
                                entry.Drawing ? "yes" : "no");
                        }
                        ImGui::TreePop();
                    }

                    ImGui::EndTabItem();
                }

                // =================== SETTINGS TAB ===================
                if (ImGui::BeginTabItem("Settings"))
                {
                    ImGui::Checkbox("Enable ESP", &var::enableesp);
                    ImGui::Checkbox("Enable Aimbot", &var::enable_aimbot);
                    ImGui::SliderFloat("ESP Distance", &var::esp_distance, 1.0f, 500.0f);
                    ImGui::SliderFloat("Aimbot FOV", &var::aimbot_fov, 1.f, 360.f);

                    ImGui::EndTabItem();
                }

                ImGui::EndTabBar();
            }

            ImGui::Separator();
            ImGui::TextColored(ImVec4(0, 1, 0, 1), "Press INSERT to hide/show");
            ImGui::TextColored(ImVec4(1, 0, 0, 1), "Press END to exit");
        }
        ImGui::End();
    }
    else {
        LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
        if (!(exStyle & WS_EX_TRANSPARENT)) {
            SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle | WS_EX_TRANSPARENT);
        }

        ImVec2 screen_center(GetSystemMetrics(SM_CXSCREEN) / 2.0f, GetSystemMetrics(SM_CYSCREEN) / 2.0f);
        drawList->AddCircle(screen_center, 50.0f, ImColor(0, 255, 0, 255), 32, 2.0f);
    }

    if (GetAsyncKeyState(VK_INSERT) & 1) {
        showmenu = !showmenu;
        menu_visible = showmenu;
        std::cout << "[*] Menu visibility toggled: " << (menu_visible ? "Visible" : "Hidden") << std::endl;
    }
}
