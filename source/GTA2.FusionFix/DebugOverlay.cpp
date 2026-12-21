#ifdef ASI_OVERLAY
#include <stdafx.h>
#include "DebugOverlay.hpp"
#include "overlay/OverlayD3D6.hpp"
#include "overlay/DebugPage.hpp"

import ComVars;

namespace GTA2Debug
{
    using Camera = asi_debug::FreeCamera;
    asi_overlay::D3D6Overlay overlay;
    SafetyHookInline scene, flip;
    HMODULE host{};
    bool rendered{};
    unsigned char *objects{}, *junctions{};
    std::atomic<bool> weapons{}, money{}, god{};
    std::atomic<int> balance{};
    using Adjust = int(__thiscall*)(void*, int);
    using Ammo = int(__thiscall*)(void*, unsigned char);
    Adjust adjust{};
    Ammo ammo{};
    int (__thiscall* relocate)(void*, int, int){};
    unsigned char (__thiscall* getWanted)(void*){};
    int (__thiscall* setWanted)(void*, unsigned short){};
    std::atomic<int> wanted{}, request{ -1 };
    std::mutex positionLock;
    asi_debug::Vector location{};
    char* owner{};
    std::optional<asi_debug::Vector> destination;
    void** cars{};
    void*** carPool{};
    void*** spritePool{};
    char** style{};
    void** map{};
    void* (__thiscall* createCar)(void*, int, int, int, short, int){};
    int* (__thiscall* ground)(void*, int*, int, int){};
    std::atomic<int> spawn{ -1 };

    bool Block() { return overlay.BlocksInput() || Camera::BlocksGameInput(); }

    bool Message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, LRESULT& result)
    {
        if (msg == WM_DESTROY)
        {
            Camera::Set(false);
            overlay.ShutdownRenderer();
            return false;
        }
        if (!overlay.context) return false;
        bool camera = Camera::Message(msg, wp, lp);
        if (overlay.Message(hwnd, msg, wp, lp, result)) return true;
        if (camera || (Block() && msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST))
        {
            result = 0;
            return true;
        }
        return false;
    }

    bool View(int* position)
    {
        if (!nMultiplayer.is_initialized() || nMultiplayer.get()) return false;
        static auto last = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        asi_debug::Vector eye{ position[0] / 16384.f, position[1] / 16384.f, position[2] / 16384.f };
        asi_debug::Vector forward{ 0, -1, 0 }, up{ 0, 0, 1 };
        if (!Camera::Update(dt, eye, forward, up)) return false;
        position[0] = int(std::clamp(eye.x, 0.f, 255.f) * 16384);
        position[1] = int(std::clamp(eye.y, 0.f, 255.f) * 16384);
        position[2] = int(std::clamp(eye.z, 1.f, 64.f) * 16384);
        return true;
    }

    void Player(void* current)
    {
        if (!nMultiplayer.is_initialized() || nMultiplayer.get()) return;
        auto player = static_cast<char*>(current);
        auto ped = *reinterpret_cast<char**>(player + 708);
        auto car = ped ? *reinterpret_cast<char**>(ped + 0x16C) : nullptr;
        auto body = ped ? *reinterpret_cast<char**>(ped + 0x168) : nullptr;
        auto sprite = car ? *reinterpret_cast<char**>(car + 0x50) : body ? *reinterpret_cast<char**>(body + 0x80) : nullptr;
        std::optional<asi_debug::Vector> target;
        {
            std::lock_guard lock(positionLock);
            if (owner == ped && sprite) target = destination;
            destination.reset();
            owner = sprite ? ped : nullptr;
            if (sprite)
            {
                auto p = reinterpret_cast<int*>(sprite + 20);
                location = { p[0] / 16384.f, p[1] / 16384.f, p[2] / 16384.f };
            }
        }
        if (!sprite) return;
        int model = spawn.exchange(-1);
        if (model >= 0 && *cars && *carPool && **carPool && *spritePool && **spritePool && *style && *map)
        {
            auto models = *reinterpret_cast<void***>(*style + 92);
            auto p = reinterpret_cast<int*>(sprite + 20);
            int x = p[0] + 32768, y = p[1], z = 0;
            if (models && models[model] && x > 0 && x < 255 * 16384 && y > 0 && y < 255 * 16384)
            {
                ground(*map, &z, x, y);
                if (z > 0) createCar(*cars, x, y, z, 0, model);
            }
        }
        // The game's teleport resolves ground height and moves the occupied vehicle too.
        if (target && target->x >= 0 && target->x < 256 && target->y >= 0 && target->y < 256)
            relocate(ped, int(target->x * 16384), int(target->y * 16384));
        static constexpr unsigned short levels[] = { 0, 600, 1600, 3000, 5000, 8000, 12000 };
        int level = request.exchange(-1);
        if (level >= 0 && level <= 6) setWanted(ped, levels[level]);
        wanted = getWanted(ped);
        if (money.exchange(false)) adjust(player, 10000);
        balance = *reinterpret_cast<int*>(player + 724);
        if (weapons.exchange(false))
        {
            auto slots = reinterpret_cast<void**>(player + 1816);
            for (int i = 0; i < 11; ++i)
                if (i != 7 && slots[i]) ammo(slots[i], 99);
        }
        auto& invulnerability = *reinterpret_cast<short*>(ped + 520);
        if (god && invulnerability < 2) invulnerability = 2;
    }

    int __stdcall EndScene(char* renderer)
    {
        if (renderer && hWnd.is_initialized() && hWnd.get())
        {
            Camera::window = hWnd.get();
            auto device = *reinterpret_cast<IDirect3DDevice3**>(renderer + 40);
            rendered = overlay.Present(hWnd.get(), host, device);
        }
        return scene.stdcall<int>(renderer);
    }

    void __stdcall Flip(char* video)
    {
        if (video && !rendered)
        {
            HWND hwnd = *reinterpret_cast<HWND*>(video + 1216);
            Camera::window = hwnd;
            overlay.Present(hwnd, host, nullptr, 0, 0, 0, 0, 0, 0);
            auto back = *reinterpret_cast<IDirectDrawSurface4**>(video + 312);
            if (overlay.IsOpen() && back && SUCCEEDED(back->IsLost()))
            {
                DDSURFACEDESC2 desc{};
                desc.dwSize = sizeof(desc);
                if (SUCCEEDED(back->Lock(nullptr, &desc, DDLOCK_WAIT, nullptr)))
                {
                    auto& f = desc.ddpfPixelFormat;
                    if (f.dwRGBBitCount == 16 || f.dwRGBBitCount == 32)
                        overlay.Present(hwnd, host, desc.lpSurface, desc.lPitch,
                            std::min(int(desc.dwWidth), *reinterpret_cast<int*>(video + 72)),
                            std::min(int(desc.dwHeight), *reinterpret_cast<int*>(video + 76)),
                            f.dwRBitMask, f.dwGBitMask, f.dwBBitMask);
                    back->Unlock(nullptr);
                }
            }
        }
        rendered = false;
        flip.stdcall<void>(video);
    }

    void AttachDevice()
    {
        auto pattern = hook::module_pattern(GetModuleHandleW(L"d3ddll.dll"), "8B 44 24 04 8B 40 28 50 8B 08 FF 51 28 F7 D8 1B C0 F7 D8 C2 04 00");
        scene = safetyhook::create_inline(pattern.get_first(), EndScene);
    }

    void Install()
    {
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Install), &host);
        Camera::overhead = true;
        Camera::rightHanded = false;
        auto vehicle = hook::pattern("51 8B 4E 10 52 8B 56 0C 50 51 8B 0D ? ? ? ? 52 83 C7 08 E8");
        cars = *vehicle.get_first<void**>(12);
        carPool = *hook::pattern("8B 0D ? ? ? ? 84 C0 74 07 E8 ? ? ? ? EB 05 E8 ? ? ? ? 8B F0 89 9E 84 00 00 00").get_first<void***>(2);
        spritePool = *hook::pattern("8B 0D ? ? ? ? E8 ? ? ? ? 8B 4C 24 20 8B 54 24 1C 51 8B 4C 24 1C 52 51 8B C8 89 46 50").get_first<void***>(2);
        style = *hook::pattern("8B 0D ? ? ? ? 53 8B 5C 24 24 57 53 E8 ? ? ? ? 8B F8 8B CF").get_first<char**>(2);
        auto height = hook::pattern("8B 0D ? ? ? ? 52 E8 ? ? ? ? 8B 00 89 45 00 66 8B 7E 1E");
        map = *height.get_first<void**>(2);
        ground = reinterpret_cast<decltype(ground)>(injector::GetBranchDestination(height.get_first(7)).get<void>());
        createCar = reinterpret_cast<decltype(createCar)>(injector::GetBranchDestination(vehicle.get_first(20)).get<void>());
        relocate = reinterpret_cast<decltype(relocate)>(hook::pattern("53 8B 5C 24 08 56 57 8B 7C 24 14 8D 44 24 14 57 8B F1 8B 0D ? ? ? ? 53 50 E8 ? ? ? ? 8B CE E8 ? ? ? ? 85 C0 74 14 8B 4C 24 14 51 57 53").get_first());
        getWanted = reinterpret_cast<decltype(getWanted)>(hook::pattern("66 8B 81 0A 02 00 00 66 3D E0 2E 7D 2C 66 3D 40 1F").get_first());
        setWanted = reinterpret_cast<decltype(setWanted)>(hook::pattern("8B 44 24 04 25 FF FF 00 00 3D B8 0B 00 00 7F 42 74 34").get_first());
        asi_debug::Menu::SetTeleport({
            [](asi_debug::Vector& p)
            {
                std::lock_guard lock(positionLock);
                p = location;
                return owner != nullptr;
            },
            [](const asi_debug::Vector& p)
            {
                std::lock_guard lock(positionLock);
                if (owner) destination = p;
            }
        });
        adjust = reinterpret_cast<Adjust>(hook::pattern("81 C1 D4 02 00 00 E9 ? ? ? ? 90 90 90 90 90 81 C1 D4 02 00 00 E9").get_first(16));
        ammo = reinterpret_cast<Ammo>(hook::pattern("66 0F B6 44 24 04 8D 04 80 03 C0 66 89 01 C2 04 00").get_first());
        objects = *hook::pattern("38 1D ? ? ? ? 0F 84 ? ? ? ? 8B 4C 24 10 E8 ? ? ? ? 8B F0 3B F3").get_first<unsigned char*>(2);
        junctions = *hook::pattern("A0 ? ? ? ? 84 C0 74 0B 8B 0D ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 85 C0 76 05").get_first<unsigned char*>(1);
        overlay.AddPage("Debug", "Debug menu", [](asi_overlay::OverlayUI& ui)
        {
            asi_debug::DrawMenu(ui);
            if (ui.Section("Player"))
            {
                bool on = god;
                if (ui.Toggle("God mode", on)) god = on;
                ui.Value("Money", ("$" + std::to_string(balance.load())).c_str());
                if (ui.Button("Add $10,000", nullptr, "Add")) money = true;
                static const std::vector<std::string> names{ "Clear", "One head", "Two heads", "Three heads", "Four heads", "Five heads", "Six heads" };
                int level = wanted;
                if (ui.Combo("Wanted level", level, names, nullptr, "Other")) request = level;
                if (ui.Button("All weapons", nullptr, "Give")) weapons = true;
                static const std::vector<std::string> vehicles{ "Aniston BD4", "Bug", "Bus", "Cop Car", "Dementia", "Minx", "Panto", "Taxi", "Van", "Z-Type" };
                static constexpr int models[]{ 2, 8, 11, 12, 29, 13, 16, 56, 68, 70 };
                static int selected = 0;
                ui.Combo("Vehicle", selected, vehicles);
                if (ui.Button("Spawn vehicle", "Choose a clear stretch of road two blocks east of the player.", "Spawn"))
                    spawn = models[selected];
            }
            if (ui.Section("Map"))
            {
                bool show = *objects != 0;
                if (ui.Toggle("Object IDs", show)) *objects = show;
                show = *junctions != 0;
                if (ui.Toggle("Junction IDs", show)) *junctions = show;
            }
        }, -100);
        CallbackHandler::RegisterCallback(L"dmavideo.dll", []()
        {
            auto pattern = hook::module_pattern(GetModuleHandleW(L"dmavideo.dll"), "83 EC 28 56 8B 74 24 30 85 F6 57 0F 84 ? ? ? ? 8B 86 34 01 00 00");
            flip = safetyhook::create_inline(pattern.get_first(), Flip);
        });
    }
}
#endif
