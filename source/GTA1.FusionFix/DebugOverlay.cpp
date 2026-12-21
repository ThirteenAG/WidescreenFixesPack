#ifdef ASI_OVERLAY
#include <stdafx.h>
#include "DebugOverlay.hpp"
#include "overlay/OverlaySoftware.hpp"
#include "overlay/DebugPage.hpp"

import ComVars;

namespace GTA1Debug
{
    using Camera = asi_debug::FreeCamera;
    using asi_debug::Vector;
    asi_overlay::SoftwareOverlay overlay;
    HMODULE host{};
    HDC canvas{};
    HBITMAP image{};
    void* bits{};
    int width{}, height{};

    void (__cdecl* unlinkPed)(void*, int*);
    int (__cdecl* linkPed)(char, short, void*, int*, int, int);
    int (__cdecl* award)(int, int, int, int, int, short);
    int (__cdecl* give)(int, int, char);
    int (__cdecl* clearWanted)(short);
    int (__cdecl* setLevel)(short, int);
    int (__cdecl* addWanted)(short, short);
    short (__cdecl* createCar)(int, int, int, short, short, short, char);
    int (__cdecl* ground)(int, int, int);
    bool spawn{};
    short* pedIds{};
    bool money{}, weapons{}, onFoot{}, playing{};
    int wanted = -1, balance{}, level{};
    Vector location{};
    std::optional<Vector> destination;

    bool Block() { return overlay.BlocksInput() || Camera::BlocksGameInput(); }

    void ReleaseCanvas()
    {
        if (canvas) DeleteDC(canvas);
        if (image) DeleteObject(image);
        canvas = nullptr;
        image = nullptr;
        bits = nullptr;
    }

    bool Message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, LRESULT& reply)
    {
        if (msg == WM_CLOSE || msg == WM_DESTROY)
        {
            Camera::Set(false);
            overlay.ShutdownRenderer();
            ReleaseCanvas();
            return false;
        }
        if (!overlay.context) return false;
        bool camera = Camera::Message(msg, wp, lp);
        if (overlay.Message(hwnd, msg, wp, lp, reply)) return true;
        return camera || (Block() && msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST);
    }

    void View(int& x, int& y, int& height, double now)
    {
        static double last{};
        float dt = float(std::clamp(now - last, 0.0, 0.1));
        last = now;
        Vector eye{ float(x), float(y), float(height) }, forward{ 0, -1, 0 }, up{ 0, 0, 1 };
        if (!Camera::Update(dt, eye, forward, up)) return;
        eye.x = std::clamp(eye.x, 64.f, 16319.f);
        eye.y = std::clamp(eye.y, 64.f, 16319.f);
        eye.z = std::clamp(eye.z, 16.f, 716.f);
        Camera::SetPosition(eye);
        x = int(eye.x);
        y = int(eye.y);
        height = int(eye.z);
    }

    // Consume edits in the local player's input pass, outside rendering.
    void Tick()
    {
        playing = onFoot = false;
        int player = nLocalPlayer;
        if (!pedIds || !Available() || player < 0 || player >= 4) return;
        auto state = PlayerStates + player * GTA1Build::PlayerStride;
        short id = pedIds[player * GTA1Build::PlayerStride / sizeof(short)];
        if (id < 0) return;
        playing = true;
        if (money) award(player, 10000, 0, 0, 0, 0);
        if (wanted >= 0)
        {
            clearWanted(id);
            // The mission command changes both counters. Points alone only
            // take effect when the police have an active pursuit record.
            if (wanted) addWanted(id, 1000);
            setLevel(id, wanted ? 4 : 0);
            wanted = -1;
        }
        balance = *reinterpret_cast<int*>(state + 56);
        level = *reinterpret_cast<int*>(state + 152);
        onFoot = *reinterpret_cast<int*>(state) == 2 && *reinterpret_cast<short*>(state + 4) == id;
        if (onFoot)
        {
            if (weapons)
                for (int weapon = 1; weapon <= 4; ++weapon) give(player, weapon, 99);
            auto ped = GetPed(id);
            auto pos = reinterpret_cast<int*>(ped + 144);
            // As for a parked map car, let the game choose the ground and a free slot.
            if (spawn && pos[0] > 0 && pos[0] < (16256 << 16) && pos[1] > 0 && pos[1] < (16320 << 16))
                createCar(pos[0] + (64 << 16), pos[1], std::clamp(pos[2], 0, 319 << 16), 4, 0, 0, 0);
            // The grid stores a separate copy of the last linked XY in 16.16.
            if (destination && pos[8] != -1 && pos[9] != -1)
            {
                auto p = *destination;
                if (p.x >= 64 && p.x < 16320 && p.y >= 64 && p.y < 16320)
                {
                    unlinkPed(ped, pos);
                    pos[0] = int(p.x * 65536);
                    pos[1] = int(p.y * 65536);
                    // Camera height is zoom, not terrain elevation.
                    auto cam = Camera::Position();
                    if ((p.x != cam.x || p.y != cam.y || p.z != cam.z) && p.z >= 0 && p.z < 384)
                        pos[2] = int(p.z * 65536);
                    else
                        pos[2] = ground(pos[0], pos[1], std::clamp(pos[2], 0, 319 << 16));
                    linkPed(1, id, ped, pos, pos[0], pos[1]);
                }
            }
            location = { pos[0] / 65536.f, pos[1] / 65536.f, pos[2] / 65536.f };
        }
        destination.reset();
        money = weapons = spawn = false;
    }

    void Setup(HWND hwnd)
    {
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Begin), &host);
        Camera::window = hwnd;
        Camera::overhead = true;
        Camera::rightHanded = false;
        Camera::speed = 180.f;
        Camera::maxSpeed = 1200.f;
        if (GTA1Build::Current == GTA1Build::Kind::Classics)
        {
            auto unlink = hook::pattern("55 56 8B 74 24 10 83 CD FF 57 8B 4E 20 3B CD 0F 84 ? ? ? ? 8B 46 24 3B C5");
            auto link = hook::pattern("51 53 55 8B 6C 24 24 56 57 8B 7C 24 28 C1 FD 17 66 8B CD 66 8B 5C 24 1C C1 FF 17");
            auto cash = hook::pattern("8B 54 24 04 33 C9 56 8D 04 D2 8D 04 82 8D 04 40 C1 E0 02 66 8B 88 ? ? ? ? 8B B0 ? ? ? ? 0F AF 4C 24 0C 03 F1");
            auto ammo = hook::pattern("8B 44 24 04 8B 54 24 08 8D 0C C0 8D 04 88 8D 04 40 C1 E0 02 8A 8C 10 ? ? ? ? 80 F9 64 74 5F");
            auto clear = hook::pattern("E8 ? ? ? ? 84 C0 7C 35 56 66 8B 74 24 08 0F BE C0 8D 0C C0 8D 0C 88 8D 0C 49 C1 E1 02 66 39 B1 ? ? ? ? 75 09 66 C7 81");
            auto set = hook::pattern("E8 ? ? ? ? 84 C0 7C 38 56 66 8B 74 24 08 57 8B 7C 24 10 0F BE C0 8D 0C C0 8D 0C 88 8D 0C 49 C1 E1 02 66 39 B1 ? ? ? ? 75 06 89 B9");
            auto raise = hook::pattern("E8 ? ? ? ? 84 C0 7C 51 53 56 66 8B 74 24 0C 57 66 8B 7C 24 14 BB D0 07 00 00 0F BE C8");
            auto car = hook::pattern("8B 5C 24 20 0F BF CB 66 39 3C 4D ? ? ? ? 75 05 BD 90 01 00 00 66 81 FD 90 01 8B C7 0F 8D E8 00 00 00 8B 54 24 1C 8B 74 24 18 8B 7C 24 14 52 56 57 E8");
            auto terrain = hook::pattern("83 EC 0C 8B 4C 24 18 8B 44 24 14 53 55 8B 6C 24 18 56 C1 F9 16 C1 F8 16 88 4C 24 1C 8B DD 89 44");
            createCar = reinterpret_cast<decltype(createCar)>(car.get_first(-110));
            ground = reinterpret_cast<decltype(ground)>(terrain.get_first());
            unlinkPed = reinterpret_cast<decltype(unlinkPed)>(unlink.get_first());
            linkPed = reinterpret_cast<decltype(linkPed)>(link.get_first());
            award = reinterpret_cast<decltype(award)>(cash.get_first());
            give = reinterpret_cast<decltype(give)>(ammo.get_first());
            clearWanted = reinterpret_cast<decltype(clearWanted)>(clear.get_first());
            setLevel = reinterpret_cast<decltype(setLevel)>(set.get_first());
            addWanted = reinterpret_cast<decltype(addWanted)>(raise.get_first());
            pedIds = *clear.get_first<short*>(33);
            asi_debug::Menu::SetTeleport({
                [](Vector& p) { p = location; return onFoot; },
                [](const Vector& p) { if (onFoot) destination = p; }
            });
        }
        overlay.AddPage("Debug", "Debug menu", [](asi_overlay::OverlayUI& ui)
        {
            asi_debug::DrawMenu(ui);
            if (!playing || !ui.Section("Player")) return;
            ui.Value("Money", ("$" + std::to_string(balance)).c_str());
            if (ui.Button("Add $10,000", "Applies the current score multiplier.", "Add")) money = true;
            ui.Value("Wanted level", level ? std::to_string(level).c_str() : "None");
            if (ui.Button("Maximum wanted level", nullptr, "Set")) wanted = 1;
            if (ui.Button("Clear wanted level", nullptr, "Clear")) wanted = 0;
            if (onFoot && ui.Button("All weapons", nullptr, "Give")) weapons = true;
            if (onFoot && ui.Button("Police car", "Leave one block clear east of the player.", "Spawn")) spawn = true;
        }, -100);
    }

    // Let GDI expand the palette and scale the game into a client-sized DIB.
    // The overlay then draws at native resolution, including across the bars.
    HDC Begin(HWND hwnd, HDC output, int w, int h)
    {
        if (!host) Setup(hwnd);
        if (!overlay.context) overlay.Present(hwnd, host, nullptr, 0, 0, 0, 0, 0, 0);
        if (!overlay.IsOpen()) return output;
        if (!canvas || width != w || height != h)
        {
            ReleaseCanvas();
            BITMAPINFO info{};
            info.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB };
            canvas = CreateCompatibleDC(output);
            image = CreateDIBSection(output, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (!canvas || !image || !SelectObject(canvas, image))
            {
                ReleaseCanvas();
                return output;
            }
            width = w;
            height = h;
        }
        return canvas;
    }

    void End(HWND hwnd, HDC output, HDC dc)
    {
        if (dc == output) return;
        GdiFlush();
        overlay.Present(hwnd, host, bits, width * 4, width, height, 0xff0000, 0xff00, 0xff);
        BitBlt(output, 0, 0, width, height, dc, 0, 0, SRCCOPY);
    }
}
#endif
