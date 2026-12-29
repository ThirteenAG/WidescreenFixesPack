module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"
#include "overlay/OverlayD3D9.hpp"
#include <commctrl.h>
#include <chrono>
#include <mutex>
#ifdef ASI_OVERLAY
#include <overlay/DebugPage.hpp>
#include <overlay/shaders/Page.hpp>
#endif
#pragma comment(lib, "comctl32.lib")

export module DeveloperOverlay;


#pragma comment(lib, "version.lib")

#ifdef ASI_OVERLAY
export namespace MercenariesOverlay
{
    inline asi_overlay::D3D9Overlay Overlay;
    inline IDirect3DDevice9* CurrentDevice = nullptr;
    inline bool HotkeyDown = false;

    using Camera = asi_debug::FreeCamera;
    using Vector = asi_debug::Vector;

    struct alignas(16) Transform
    {
        Vector position;
        unsigned int revision;
        float rotation[4];
    };

    struct Environment
    {
        uint8_t reserved[16];
        float day;
        float rate;
        uint8_t padding[268];
        float turbidity;
        float inScattering;
        float extinction;
    };
    static_assert(offsetof(Environment, turbidity) == 292);

    struct World
    {
        uint8_t reserved[260];
        Environment* environment;
    };

    struct Speed
    {
        uint8_t reserved[60];
        float scale;
        uint32_t flags;
    };

    struct Campaign
    {
        uint8_t reserved[44];
        int cash;
    };

    inline World** world;
    inline Campaign** campaign;
    inline Speed** clockSpeed;
    inline uintptr_t* renderer;
    inline uintptr_t readTransform;
    inline uintptr_t writeTransform;
    inline uintptr_t bodyTable;
    inline uintptr_t findBody;
    inline std::atomic<uint32_t> character;
    inline std::mutex positionLock;
    inline uint32_t displayedEntity;
    inline Vector displayedPosition;
    inline uint32_t pendingEntity;
    inline Vector pendingDestination;
    inline uint32_t vehicle;

    inline std::atomic<bool> cameraShortcut;

    inline bool BlockInput()
    {
        return cameraShortcut || Overlay.IsOpen() || Camera::BlocksGameInput();
    }

    inline void RawMouse(long x, long y)
    {
        Camera::UseOwnMouse();
        if (Camera::Active() && !Overlay.IsOpen())
            Camera::AddMouse(x, y);
    }

    inline Environment* Sky()
    {
        return *world && character ? (*world)->environment : nullptr;
    }

    inline bool ReadTransform(uint32_t entity, Transform& transform)
    {
        if (!entity)
            return false;
        bool found;
        auto output = &transform;
        __asm
        {
            mov edi, entity
            mov esi, output
            call dword ptr [readTransform]
            mov found, al
        }
        return found;
    }

    inline void* PhysicsBody(uint32_t entity)
    {
        void** slot;
        __asm
        {
            mov eax, entity
            mov ecx, bodyTable
            call dword ptr [findBody]
            mov slot, eax
        }
        return slot ? *slot : nullptr;
    }

    inline void Move(uint32_t entity, const Vector& destination)
    {
        Transform transform{};
        if (!ReadTransform(entity, transform))
            return;
        transform.position = destination;
        ++transform.revision;
        __asm
        {
            mov esi, entity
            push esi
            lea edi, transform
            call dword ptr [writeTransform]
            add esp, 4
        }

        // The script's SetPosition also moves the live physics body.
        if (auto body = PhysicsBody(entity))
        {
            const auto methods = *reinterpret_cast<void***>(body);
            using Kind = int(__thiscall*)(void*);
            using SetTransform = void(__thiscall*)(void*, const Transform*, int);
            using SetPosition = void(__thiscall*)(void*, const Vector*);
            if (reinterpret_cast<Kind>(methods[56])(body) == 1)
            {
                reinterpret_cast<SetTransform>(methods[33])(body, &transform, -1);
                reinterpret_cast<SetPosition>(methods[34])(body, &transform.position);
            }
        }
    }

    using Spawn = char(__stdcall*)(uintptr_t, int, Transform*, uint32_t*, unsigned, void*);
    inline Spawn spawn;
    inline uintptr_t* spawnManager;
    inline uintptr_t hashObject;
    inline uintptr_t resolveTemplate;
    inline std::atomic<int> request{ -1 };
    inline std::atomic<int> outcome;
    inline constexpr const char* templates[] = { "Jetski (PR)", "M151 Softtop (VZ)", "M151 .50Cal (VZ)", "M35 (Cargo) (VZ)" };

    inline int TemplateId(const char* name)
    {
        int id;
        __asm
        {
            mov edx, name
            call dword ptr [hashObject]
            call dword ptr [resolveTemplate]
            mov id, eax
        }
        return id;
    }

    inline void SpawnVehicle(int index)
    {
        outcome = -1;
        if (!character || !*spawnManager || unsigned(index) >= std::size(templates))
            return;
        const int id = TemplateId(templates[index]);
        if (id >= 0)
            return;
        Transform transform{};
        if (!ReadTransform(vehicle ? vehicle : character.load(), transform))
            return;
        auto direction = Camera::Forward();
        direction.y = 0.0f;
        transform.position = transform.position + direction.Normalized() * 12.0f;
        transform.position.y += 1.5f;
        ++transform.revision;
        uint32_t result = 0;
        spawn(*spawnManager, id, &transform, &result, 0, nullptr);
        outcome = result ? 1 : -1;
    }


    inline void Player(uint32_t actor, uint32_t transport)
    {
        character = actor;
        vehicle = transport;

        // Entity lookups and moves belong on the simulation thread.
        // A seated character has no independent position until they leave the vehicle.
        const auto entity = transport ? 0u : actor;
        Vector destination{};
        bool move;
        {
            std::scoped_lock lock(positionLock);
            move = entity && pendingEntity == entity;
            destination = pendingDestination;
            pendingEntity = 0;
        }
        if (move)
            Move(entity, destination);

        Transform current{};
        const bool available = Overlay.IsOpen() && ReadTransform(entity, current);
        {
            std::scoped_lock lock(positionLock);
            displayedEntity = available ? entity : 0;
            displayedPosition = current.position;
        }

        const auto choice = request.exchange(-1);
        if (choice >= 0)
            SpawnVehicle(choice);
    }

    inline void View(SafetyHookContext& regs)
    {
        if (!character || !*renderer || regs.ebx != *renderer + 3712 + 16)
            return;
        struct alignas(16) Matrix
        {
            Vector right;
            float a;
            Vector up;
            float b;
            Vector forward;
            float c;
            Vector origin;
            float d;
        };
        static Matrix view;
        view = *reinterpret_cast<const Matrix*>(regs.ecx);
        static auto last = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        float seconds = std::chrono::duration<float>(now - last).count();
        last = now;
        Vector up{ 0.0f, 1.0f, 0.0f };
        if (Camera::Update(seconds, view.origin, view.forward, up))
        {
            view.up = up;
            view.right = up.Cross(view.forward).Normalized();
            regs.ecx = uintptr_t(&view);
        }
    }

    inline std::atomic<int> weather;
    inline float* density;
    inline float previousDensity;

    inline void BeginWeather(SafetyHookContext& regs)
    {
        const auto choice = weather.load();
        if (!choice || !character)
            return;
        auto effect = *reinterpret_cast<uintptr_t*>(regs.esi + 0x194);
        if (!effect)
            return;
        density = reinterpret_cast<float*>(effect + 0x248);
        previousDensity = *density;
        *density = choice == 1 ? 0.0f : choice == 2 ? 0.25f : 1.0f;
    }

    inline void EndWeather(SafetyHookContext&)
    {
        if (density)
        {
            *density = previousDensity;
            density = nullptr;
        }
    }

    inline void Init()
    {
        world = *hook::pattern("8B 15 ? ? ? ? 8B 82 04 01 00 00 F3 0F 10 05 ? ? ? ? F3 0F 11 40 10").get_first<World**>(2);
        campaign = *hook::pattern("A1 ? ? ? ? 56 8B 74 24 08 57 8B 78 2C B8 01 00 00 00 8B CE").get_first<Campaign**>(1);
        clockSpeed = *hook::pattern("A1 ? ? ? ? 0F 28 C8 F3 0F 59 0D ? ? ? ? 0F 2F CB 76 07").get_first<Speed**>(1);
        renderer = *hook::pattern("A1 ? ? ? ? 0F B7 B8 90 2B 00 00 32 C9 0F 28").get_first<uintptr_t*>(1);
        readTransform = injector::GetBranchDestination(hook::pattern("8B 7D 0C 8D 74 24 10 E8 ? ? ? ? 84 C0 75 38 8B").get_first(7)).as_int();
        writeTransform = injector::GetBranchDestination(hook::pattern("56 8D 7C 24 14 F3 0F 11 44 24 1C E8 ? ? ? ? 83 C4 04 8B C6 B9").get_first(11)).as_int();
        auto body = hook::pattern("83 C4 04 8B C6 B9 ? ? ? ? E8 ? ? ? ? 85 C0 74 35 8B 30 85 F6 74 2F 8B 16 8B 82 E0 00 00 00");
        bodyTable = *body.get_first<uintptr_t>(6);
        findBody = injector::GetBranchDestination(body.get_first(10)).as_int();
        static auto camera = safetyhook::create_mid(hook::pattern("8B C6 E8 ? ? ? ? 8B 43 28 8B 08 F3 0F 10 05 ? ? ? ? 6B C9 70").get_first(), View);
        static auto suppress = safetyhook::create_mid(hook::pattern("8B F3 E8 ? ? ? ? 83 C5 01 83 FD 04 89 6C 24 14 0F").get_first(), [](SafetyHookContext& regs)
        {
            if (BlockInput())
            {
                auto state = reinterpret_cast<uint8_t*>(regs.ebx);
                std::fill_n(state + 1, 25, uint8_t{});
                std::fill_n(state + 64, 20, uint8_t{});
                std::fill_n(state + 88, 25, uint8_t{});
            }
        });
        auto resolve = hook::pattern("8B 54 24 34 80 3A 00 74 2B E8 ? ? ? ? E8 ? ? ? ? 85 C0 7D 4A");
        hashObject = injector::GetBranchDestination(resolve.get_first(9)).as_int();
        resolveTemplate = injector::GetBranchDestination(resolve.get_first(14)).as_int();
        auto create = hook::pattern("8B 15 ? ? ? ? 50 51 52 E8 ? ? ? ? 8B 5C 24 18 85 DB 75 36");
        spawnManager = *create.get_first<uintptr_t*>(2);
        spawn = reinterpret_cast<Spawn>(injector::GetBranchDestination(create.get_first(9)).as_int());
        auto rain = hook::pattern("8B 86 94 01 00 00 50 E8 ? ? ? ? C6 05 ? ? ? ? 00 C6 05 ? ? ? ? 00 59 C3");
        const auto endRain = rain.get_first(12);
        static auto start = safetyhook::create_mid(rain.get_first(), BeginWeather);
        static auto end = safetyhook::create_mid(endRain, EndWeather);
        Camera::rightHanded = false;
        asi_debug::Menu::SetWeather({
            { "Game", "Clear", "Light rain", "Heavy rain" },
            []() { return weather.load(); },
            [](int selection) { weather = selection; }
        });
        Camera::speed = 24.0f;
        asi_debug::Menu::SetTime({
            []() { return Sky() ? Sky()->day * 24.0f : 0.0f; },
            [](float hours) { if (auto sky = Sky()) sky->day = hours / 24.0f; },
            []() { return Sky() && Sky()->rate == 0.0f; },
            [](bool stop)
            {
                static float rate = 1.0f / 1440.0f;
                if (auto sky = Sky())
                {
                    if (stop && sky->rate != 0.0f)
                        rate = sky->rate;
                    sky->rate = stop ? 0.0f : rate;
                }
            }
        });
        asi_debug::Menu::SetSpeed({
            []() { return *clockSpeed ? (*clockSpeed)->scale : 1.0f; },
            [](float rate)
            {
                if (auto clock = *clockSpeed; character && clock)
                {
                    clock->scale = std::clamp(rate, 0.05f, 1.0f);
                    clock->flags = (clock->flags & ~4u) | (clock->scale < 0.9999f ? 4u : 0u);
                }
            }, 0.05f
        });
        asi_debug::Menu::SetTeleport({
            [](Vector& position)
            {
                std::scoped_lock lock(positionLock);
                position = displayedPosition;
                return displayedEntity != 0;
            },
            [](const Vector& destination)
            {
                std::scoped_lock lock(positionLock);
                pendingEntity = displayedEntity;
                pendingDestination = destination;
            }
        });
    }

    inline HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    inline std::string BuildTime()
    {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(ThisModule(), path, DWORD(std::size(path)));
        DWORD ignored = 0;
        const auto size = GetFileVersionInfoSizeW(path, &ignored);
        std::vector<uint8_t> data(size);
        if (!size || !GetFileVersionInfoW(path, 0, size, data.data()))
            return "Unknown";
        wchar_t* value = nullptr;
        UINT length = 0;
        if (!VerQueryValueW(data.data(), L"\\StringFileInfo\\040004b0\\BuildTimeUtc", reinterpret_cast<void**>(&value), &length) || !value)
            return "Unknown";
        return asi_settings::text::Narrow(value);
    }

    inline bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return false;
        // The hotkey itself is read at the frame boundary: the game's DirectInput keyboard can take the key messages
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_KEYUP || message == WM_SYSKEYUP) &&
            wParam == VK_F10 && ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || HotkeyDown))
        {
            result = 0;
            return true;
        }
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
        if (Overlay.IsOpen())
            return false;
        const auto handled = Camera::Message(message, wParam, lParam);
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_KEYUP || message == WM_SYSKEYUP) &&
            wParam == Camera::hotkey && (cameraShortcut || (GetAsyncKeyState(VK_CONTROL) & 0x8000)))
        {
            cameraShortcut = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
            result = 0;
            return true;
        }
        return handled;
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR)
    {
        if (msg == WM_NCDESTROY)
            RemoveWindowSubclass(hwnd, WindowProc, id);
        LRESULT result{};
        if (Message(hwnd, msg, wp, lp, result))
            return result;
        return DefSubclassProc(hwnd, msg, wp, lp);
    }

    inline void Keyboard(HWND window)
    {
        cameraShortcut = (GetAsyncKeyState(Camera::hotkey) & 0x8000) && (cameraShortcut || (GetAsyncKeyState(VK_CONTROL) & 0x8000));
        const bool down = window && GetForegroundWindow() == window &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down && !HotkeyDown)
            Overlay.SetOpen(!Overlay.IsOpen());
        HotkeyDown = down;
    }

    inline void BeforeReset(IDirect3DDevice9* device)
    {
        if (device == CurrentDevice)
            Overlay.BeforeReset();
    }

    inline void Present(IDirect3DDevice9* device, HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        if (!device)
            return;
        static const bool page = [window]()
        {
            asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
            {
                static const auto buildTime = BuildTime();
                ui.Value("Version", rsc_ProductVersion);
                ui.Value("BuildTimeUtc", buildTime.c_str());
                ui.Value("Graphics API", "Direct3D 9");
                IDirect3DSurface9* surface = nullptr;
                if (CurrentDevice && SUCCEEDED(CurrentDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface)))
                {
                    D3DSURFACE_DESC desc{};
                    surface->GetDesc(&desc);
                    surface->Release();
                    ui.Value("Resolution", std::to_string(desc.Width) + " x " + std::to_string(desc.Height));
                }
            });
            Camera::window = window;
            asi_debug::AddMenuPage();
            SetWindowSubclass(window, WindowProc, reinterpret_cast<UINT_PTR>(&Overlay), 0);
            asi_overlay::Overlay::AddPage("Debug", "World", [](asi_overlay::OverlayUI& ui)
            {
                if (character && *campaign)
                {
                    auto& cash = (*campaign)->cash;
                    ui.Value("Cash", "$" + std::to_string(cash));
                    if (ui.Button("Add $10,000", nullptr, "Add") && cash <= INT_MAX - 10000)
                        cash += 10000;
                }
                if (character && ui.Section("Vehicles"))
                {
                    static int choice = 0;
                    static const std::vector<std::string> names{ "Jet ski", "M151 soft top", "M151 with machine gun", "M35 cargo truck" };
                    ui.Combo("Vehicle", choice, names);
                    if (ui.Button("Create vehicle", "Place the vehicle ahead of the player. Choose a clear space on land or water.", "Create"))
                        request = choice;
                    if (outcome)
                        ui.Value("Vehicle", outcome > 0 ? "Created" : "Unavailable");
                }
                D3DVIEWPORT9 viewport{};
                if (SUCCEEDED(CurrentDevice->GetViewport(&viewport)))
                {
                    ui.Value("Viewport", std::to_string(viewport.Width) + " x " + std::to_string(viewport.Height));
                    ui.Value("Origin", std::to_string(viewport.X) + ", " + std::to_string(viewport.Y));
                }
                ui.Value("Available texture memory", std::to_string(CurrentDevice->GetAvailableTextureMem() / (1024 * 1024)) + " MiB");
            });
            return true;
        }();
        asi_overlay::shaders::Attach<IDirect3DVertexShader9*, IDirect3DPixelShader9*>(device, true, true);
        Keyboard(window);
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
    }
}

#endif
