module;

#include <stdafx.h>
#include "DebugOverlay.hpp"
#include "FixSettings.hpp"
#include "Shared/RWGTA/GameThread.hpp"

export module Camera;

import ComVars;
import Log;

// Chinatown Wars style camera: the view turns so that the player's vehicle (and
// optionally the player on foot) faces the top of the screen. GTA2 renders a
// top-down perspective whose axis is the screen centre, so a rotation of the
// world around that axis is exactly a rotation of every projected vertex around
// the screen centre. The renderer DLL receives screen-space vertices through a
// table of function pointers, which is where the rotation is applied; the map
// and sprite culling ranges are widened so the corners of the rotated view stay
// filled, and world-to-screen projections used for labels are rotated as well.
export namespace GTA2Camera
{
    using Draw4 = int(__stdcall*)(uint32_t, uint32_t, float*, uint32_t);
    using Draw5 = int(__stdcall*)(uint32_t, uint32_t, float*, uint32_t, uint32_t);
    Draw4 OriginalDrawTile = nullptr, OriginalDrawTilePart = nullptr, OriginalDrawQuad = nullptr, OriginalDrawTriangle = nullptr;
    Draw5 OriginalDrawQuadClipped = nullptr;
    SafetyHookInline LoaderHook, ProjectionHook, LayersHook, ScoreHook;
    bool DrawingScore = false;
    int __fastcall DrawScore(void* score, int, int digit, int offset)
    {
        const bool previous = DrawingScore;
        DrawingScore = true;
        auto result = ScoreHook.thiscall<int>(score, digit, offset);
        DrawingScore = previous;
        return result;
    }
    std::array<SafetyHookInline, 2> WorldToScreenHooks;
    SafetyHookMid FrameHook, ArrowHook;
    void* (__fastcall* GetCurrentPed)(void*, int) = nullptr;
    char* ViewCamera = nullptr;     // camera the world is drawn with (set every frame)

    bool Enabled = true, RotateVehicle = true, RotateFoot = false;
    float Smoothing = 0.35f;
    int ToggleKey = 'C';
    bool Active = false;          // rotation applied to the current frame
    float Angle = 0.0f, Sin = 0.0f, Cos = 1.0f;
    float CenterX = 320.0f, CenterY = 240.0f;
    float Expand = 1.0f;          // culling range factor for the rotated view
    float RangeScale = 1.0f;      // MAIN.FOVFactor: the view (and its culling ranges) this much wider
    double Frequency = 0.0;
    LONGLONG LastFrame = 0;
    bool Logged = false;

    float ScreenWidth() { return CenterX * 2.0f; }
    float ScreenHeight() { return CenterY * 2.0f; }

    // Direction on screen (x right, y down) to the direction it has in the world.
    void ScreenToWorldDirection(float& x, float& y)
    {
        if (!Active) return;
        float wx = x * Cos + y * Sin, wy = -x * Sin + y * Cos;
        x = wx; y = wy;
    }

    void Rotate(float& x, float& y)
    {
        float dx = x - CenterX, dy = y - CenterY;
        x = CenterX + dx * Cos - dy * Sin;
        y = CenterY + dx * Sin + dy * Cos;
    }

    // Renderer vertices are 32 bytes: x, y, z, 1/z, colour, specular, u, v.
    void RotateVertices(const float* source, float* copy, int count)
    {
        memcpy(copy, source, size_t(count) * 32);
        for (int i = 0; i < count; ++i) Rotate(copy[i * 8], copy[i * 8 + 1]);
    }

    int __stdcall DrawTile(uint32_t flags, uint32_t texture, float* vertices, uint32_t extra)
    {
        if (!Active || !vertices) return OriginalDrawTile(flags, texture, vertices, extra);
        float copy[32]; RotateVertices(vertices, copy, 4);
        return OriginalDrawTile(flags, texture, copy, extra);
    }
    int __stdcall DrawTilePart(uint32_t flags, uint32_t texture, float* vertices, uint32_t extra)
    {
        if (!Active || !vertices) return OriginalDrawTilePart(flags, texture, vertices, extra);
        float copy[32]; RotateVertices(vertices, copy, 4);
        return OriginalDrawTilePart(flags, texture, copy, extra);
    }
    int __stdcall DrawQuad(uint32_t flags, uint32_t texture, float* vertices, uint32_t extra)
    {
        // 0x20000 marks interface quads: HUD, text and menus stay upright.
        if (!Active || !vertices || DrawingScore || (flags & 0x20000)) return OriginalDrawQuad(flags, texture, vertices, extra);
        float copy[32]; RotateVertices(vertices, copy, 4);
        return OriginalDrawQuad(flags, texture, copy, extra);
    }
    int __stdcall DrawQuadClipped(uint32_t flags, uint32_t texture, float* vertices, uint32_t extra, uint32_t clip)
    {
        if (!Active || !vertices || DrawingScore || (flags & 0x20000)) return OriginalDrawQuadClipped(flags, texture, vertices, extra, clip);
        float copy[32]; RotateVertices(vertices, copy, 4);
        return OriginalDrawQuadClipped(flags, texture, copy, extra, clip);
    }
    int __stdcall DrawTriangle(uint32_t flags, uint32_t texture, float* vertices, uint32_t extra)
    {
        if (!Active || !vertices || (flags & 0x20000)) return OriginalDrawTriangle(flags, texture, vertices, extra);
        float copy[24]; RotateVertices(vertices, copy, 3);
        return OriginalDrawTriangle(flags, texture, copy, extra);
    }

    void Attach()
    {
        auto take = [](GameRef<void*>& slot, auto& original, auto replacement)
        {
            if (!slot || slot == reinterpret_cast<void*>(replacement)) return;
            original = reinterpret_cast<std::remove_reference_t<decltype(original)>>(slot.get());
            slot = reinterpret_cast<void*>(replacement);
        };
        take(gbh_DrawTile, OriginalDrawTile, DrawTile);
        take(gbh_DrawTilePart, OriginalDrawTilePart, DrawTilePart);
        take(gbh_DrawQuad, OriginalDrawQuad, DrawQuad);
        take(gbh_DrawQuadClipped, OriginalDrawQuadClipped, DrawQuadClipped);
        take(gbh_DrawTriangle, OriginalDrawTriangle, DrawTriangle);
    }
    int __stdcall LoadRenderer(const char* name)
    {
        // The game resolves the renderer exports into its pointer table here.
        int result = LoaderHook.stdcall<int>(name);
        Attach();
        return result;
    }

    // Native projection: the visible world width is the camera height divided
    // by the zoom, regardless of the viewport, so the game is Vert- by default.
    // Scale the zoom to keep the 4:3 vertical view and extend it sideways.
    // Afterwards widen the visibility rectangles so the rotated view's corners
    // still receive sprites and map blocks.
    // GTA3-style follow: the game still moves its camera (look-ahead, speed-dependent
    // height, cut-scene targets). The view stays locked to the followed ped and a
    // critically damped spring in real time smooths the game's offset and height,
    // removing the per-tick steps of its camera movement.
    bool SmoothFollow = true;
    float FollowTime = 0.25f, HeightTime = 0.35f, MaxLead = 0.5f;
    struct Spring { double position[3]{}, velocity[3]{}; int native[3]{}; bool smoothed = false; LONGLONG time = 0; };
    SafetyHookInline CameraUpdateHook;
    std::map<char*, Spring> Springs;
    // Position of the ped a camera follows (its vehicle when driving).
    bool FollowedPosition(char* camera, double out[2])
    {
        auto ped = *reinterpret_cast<char**>(camera + 0x34);
        if (!ped) return false;
        char* sprite = nullptr;
        if (auto car = *reinterpret_cast<char**>(ped + 0x16C)) sprite = *reinterpret_cast<char**>(car + 0x50);
        else if (auto object = *reinterpret_cast<char**>(ped + 0x168)) sprite = *reinterpret_cast<char**>(object + 0x80);
        if (!sprite) return false;
        out[0] = *reinterpret_cast<int*>(sprite + 0x14); out[1] = *reinterpret_cast<int*>(sprite + 0x18);
        return true;
    }
    void Follow(char* camera)
    {
        auto position = reinterpret_cast<int*>(camera + 0x98); // cameraPos: x, y, z
        auto state = *reinterpret_cast<int*>(camera + 0x3C);   // 1 = follow
        auto& spring = Springs[camera];
        // The projection can run more than once per tick: start again from the
        // game's own position rather than from the smoothed one written last time.
        if (spring.smoothed) memcpy(position, spring.native, sizeof(spring.native));
        memcpy(spring.native, position, sizeof(spring.native));
        spring.smoothed = false;
        LARGE_INTEGER counter{}; QueryPerformanceCounter(&counter);
        double elapsed = spring.time && Frequency ? (counter.QuadPart - spring.time) / Frequency : 0.0;
        spring.time = counter.QuadPart;
        // The camera stays locked to the followed ped; only the game's look-ahead
        // offset and height are smoothed, like GTA3's top-down camera.
        double anchor[2]{};
        bool anchored = FollowedPosition(camera, anchor);
        // The game's own camera position, which trails its look-ahead target.
        double goal[3] = { anchored ? position[0] - anchor[0] : position[0], anchored ? position[1] - anchor[1] : position[1], double(position[2]) };
        bool reset = state != 1 || !anchored || elapsed <= 0.0 || elapsed > 0.25 ||
            std::hypot(goal[0] - spring.position[0], goal[1] - spring.position[1]) / 16384.0 > 6.0;
        if (reset)
        {
            // Teleports, cut-scene cameras and long pauses: start from the game's position.
            spring.position[0] = anchored ? position[0] - anchor[0] : position[0];
            spring.position[1] = anchored ? position[1] - anchor[1] : position[1];
            spring.position[2] = position[2];
            for (auto& velocity : spring.velocity) velocity = 0;
            return;
        }
        for (int i = 0; i < 3; ++i)
        {
            double time = i < 2 ? FollowTime : (goal[i] > spring.position[i] ? HeightTime * 0.5 : HeightTime);
            if (time <= 0.0) { spring.position[i] = goal[i]; spring.velocity[i] = 0; }
            else
            {
                double omega = 2.0 / time, offset = spring.position[i] - goal[i];
                double change = (spring.velocity[i] + omega * offset) * elapsed, decay = std::exp(-omega * elapsed);
                spring.velocity[i] = (spring.velocity[i] - omega * change) * decay;
                spring.position[i] = goal[i] + (offset + change) * decay;
            }
        }
        // Keep the followed vehicle on screen: limit the look-ahead to half the
        // visible half-height (the game's lead grows with speed).
        double zoom = *reinterpret_cast<int*>(camera + 0xA4);
        if (zoom > 0)
        {
            double halfHeight = (8.0 * 16384.0 + spring.position[2]) / zoom * 0.375 * 16384.0;
            double lead = std::hypot(spring.position[0], spring.position[1]), limit = halfHeight * MaxLead;
            if (lead > limit && lead > 0) { spring.position[0] *= limit / lead; spring.position[1] *= limit / lead; }
        }
        for (int i = 0; i < 3; ++i)
            position[i] = int(std::lround(spring.position[i] + (i < 2 ? anchor[i] : 0.0)));
        spring.smoothed = true;
    }
    // The game's camera step starts from its own previous position, not the smoothed one.
    int __fastcall UpdateCamera(char* camera, int)
    {
        {
            auto found = Springs.find(camera);
            if (found != Springs.end() && found->second.smoothed)
            {
                memcpy(camera + 0x98, found->second.native, sizeof(found->second.native));
                found->second.smoothed = false;
            }
        }
        return CameraUpdateHook.thiscall<int>(camera);
    }

    // Pedestrians are generated on a ring just outside a camera's visibility box,
    // up to a per-zone number counted inside that box (plus its margin). The
    // limits were tuned for the 4:3 box at the native zoom: a wider or turned
    // view spreads the same number over a larger area and walks a longer ring.
    // Scale both by how much the box grew, keeping the density of the original.
    struct Population { double area = 1.0, wide = 1.0, tall = 1.0, ring = 1.0; };
    std::map<char*, Population> Populations;
    SafetyHookInline GeneratorHook;
    SafetyHookMid LimitHook;
    GameRef<uint8_t> nSpawnTries, nSpawnSide, bSpawnAhead;
    GameRef<int> nSpawnMargin;
    double LimitScale = 1.0, TriesCarry = 0.0;

    void MeasurePopulation(char* camera, double zoomScale, double width)
    {
        auto view = reinterpret_cast<int*>(camera + 0x78), outer = reinterpret_cast<int*>(camera + 0x20);
        double marginX = double(view[0]) - outer[0] + double(outer[1]) - view[1];
        double marginY = double(view[2]) - outer[2] + double(outer[3]) - view[3];
        double ring = std::max(0.0, 2.0 * double(nSpawnMargin));
        // The box the original game had at this camera height: 4:3, native zoom.
        double nativeWidth = width * zoomScale, nativeHeight = nativeWidth * 0.75;
        double nativeArea = (nativeWidth + marginX) * (nativeHeight + marginY);
        double viewWidth = double(view[1]) - view[0], viewHeight = double(view[3]) - view[2];
        double area = (double(outer[1]) - outer[0]) * (double(outer[3]) - outer[2]);
        if (nativeArea <= 0.0 || area <= 0.0) return;
        auto& population = Populations[camera];
        population.area = area / nativeArea;
        population.wide = (viewWidth + ring) / (nativeWidth + ring);
        population.tall = (viewHeight + ring) / (nativeHeight + ring);
        population.ring = (viewWidth + viewHeight + 2.0 * ring) / (nativeWidth + nativeHeight + 2.0 * ring);
    }

    char __fastcall GeneratePeds(void* chars, int, char* camera)
    {
        auto found = Populations.find(camera);
        if (found == Populations.end()) return GeneratorHook.thiscall<char>(chars, camera);
        const auto& population = found->second;
        // Tries per tick walk the whole ring, or one side ahead of a moving player.
        double ratio = bSpawnAhead ? ((nSpawnSide & 1) ? population.wide : population.tall) : population.ring;
        uint8_t tries = nSpawnTries;
        TriesCarry += tries * ratio;
        int scaled = std::clamp(int(TriesCarry), 0, 255);
        TriesCarry = std::clamp(TriesCarry - scaled, 0.0, 1.0);
        nSpawnTries = uint8_t(scaled);
        LimitScale = population.area;
        auto result = GeneratorHook.thiscall<char>(chars, camera);
        LimitScale = 1.0;
        nSpawnTries = tries;
        return result;
    }

    int* __fastcall UpdateProjection(char* camera, int)
    {
        if (SmoothFollow) Follow(camera);
#ifdef ASI_OVERLAY
        // The game projects the follow camera first, then copies its 188 bytes to the view.
        if (ViewCamera && camera + 188 == ViewCamera && *reinterpret_cast<int*>(camera + 0x3C) == 1)
        {
            auto& spring = Springs[camera];
            auto position = reinterpret_cast<int*>(camera + 0x98);
            if (!SmoothFollow && spring.smoothed)
            {
                memcpy(position, spring.native, sizeof(spring.native));
                spring.smoothed = false;
            }
            if (!spring.smoothed) memcpy(spring.native, position, sizeof(spring.native));
            if (GTA2Debug::View(position)) spring.smoothed = true;
        }
#endif
        auto& zoom = *reinterpret_cast<int*>(camera + 0xA4);
        auto width = *reinterpret_cast<int*>(camera + 0x68), height = *reinterpret_cast<int*>(camera + 0x6C);
        auto original = zoom;
        if (width > 0 && height > 0 && zoom > 0)
            zoom = std::max(1, int(std::lround(double(zoom) * (4.0 / 3.0) / (double(width) / height) / RangeScale)));
        auto scaled = zoom;
        auto result = ProjectionHook.thiscall<int*>(camera);
        zoom = original;
        auto view = reinterpret_cast<int*>(camera + 0x78), outer = reinterpret_cast<int*>(camera + 0x20);
        double viewWidth = double(view[1]) - view[0];
        if (width > 0 && height > 0 && width * 3 != height * 4)
        {
            // The game makes the box 0.75 as tall as it is wide, the 4:3 screen.
            // Fit it to the screen, so the margins keep their native size and
            // nothing counts as visible above or below the picture.
            double cy = (double(view[2]) + view[3]) * 0.5, half = viewWidth * 0.5 * height / width;
            int top = view[2] - outer[2], bottom = outer[3] - view[3];
            view[2] = int(std::lround(cy - half)); view[3] = int(std::lround(cy + half));
            outer[2] = view[2] - top; outer[3] = view[3] + bottom;
        }
        if (Active)
        {
            // A turned view reaches the world through its corners in every
            // direction: make both halves of the visibility box the half-diagonal.
            for (int offset : { 0x20, 0x78 })
            {
                auto rect = reinterpret_cast<int*>(camera + offset); // left, right, top, bottom (16.14)
                double cx = (double(rect[0]) + rect[1]) * 0.5, cy = (double(rect[2]) + rect[3]) * 0.5;
                double radius = std::hypot((double(rect[1]) - rect[0]) * 0.5, (double(rect[3]) - rect[2]) * 0.5);
                rect[0] = int(std::lround(cx - radius)); rect[1] = int(std::lround(cx + radius));
                rect[2] = int(std::lround(cy - radius)); rect[3] = int(std::lround(cy + radius));
                if (offset == 0x78) { rect[0] = std::max(rect[0], 0); rect[2] = std::max(rect[2], 0); }
            }
        }
        if (original > 0) MeasurePopulation(camera, double(scaled) / original, viewWidth);
        return result;
    }

    int __fastcall DrawLayers(void* layers, int)
    {
        if (!ViewCamera) return LayersHook.thiscall<int>(layers);
        // The block range is depth / zoom wide and 0.75 of that tall, from the
        // 4:3 screen. Widen it to the screen's aspect ratio, and for a turned view
        // to the screen diagonal in both directions.
        auto& zoom = *reinterpret_cast<int*>(ViewCamera + 0xA4);
        double aspect = std::max(1.0, (double(CenterX) / CenterY) / (4.0 / 3.0));
        // Turned: both half-extents reach the half-diagonal (the 4:3 height is 0.75 of the width).
        double horizontal = aspect * (Active ? Expand : 1.0) * RangeScale;
        double vertical = (Active ? aspect * Expand / 0.75 : 1.0) * RangeScale;
        auto savedZoom = zoom; int savedFactor = nBlockRangeFactor;
        zoom = std::max(1, int(std::lround(zoom / horizontal)));
        nBlockRangeFactor = int(std::lround(savedFactor * vertical / horizontal));
        auto result = LayersHook.thiscall<int>(layers);
        zoom = savedZoom; nBlockRangeFactor = savedFactor;
        return result;
    }

    void RotateProjected(int* outX, int* outY)
    {
        if (!Active || !outX || !outY) return;
        float px = *outX / 16384.0f, py = *outY / 16384.0f;
        Rotate(px, py);
        *outX = int(std::lround(px * 16384.0f)); *outY = int(std::lround(py * 16384.0f));
    }
    int __fastcall WorldToScreen0(void* camera, int, int x, int y, int z, int* outX, int* outY)
    {
        auto result = WorldToScreenHooks[0].thiscall<int>(camera, x, y, z, outX, outY);
        RotateProjected(outX, outY);
        return result;
    }
    int __fastcall WorldToScreen1(void* camera, int, int x, int y, int z, int* outX, int* outY)
    {
        auto result = WorldToScreenHooks[1].thiscall<int>(camera, x, y, z, outX, outY);
        // Score glyphs are screen-facing: rotate the world anchor before the
        // native digit layout and clipping, then leave their quads upright.
        if (DrawingScore) RotateProjected(outX, outY);
        return result;
    }

    void KeyDown(WPARAM key)
    {
        if (ToggleKey && int(key) == ToggleKey) Enabled = !Enabled;
    }

    // Once per rendered frame, before the world is drawn.
    void Frame(void* game)
    {
        auto player = game ? *reinterpret_cast<char**>(static_cast<char*>(game) + 0x1C) : nullptr;
        auto camera = player ? player + 0x14C : nullptr;
        ViewCamera = camera;
        if (camera)
        {
            int width = *reinterpret_cast<int*>(camera + 0x68), height = *reinterpret_cast<int*>(camera + 0x6C);
            if (width > 0 && height > 0) { CenterX = width * 0.5f; CenterY = height * 0.5f; }
            Expand = float(std::sqrt(1.0 + double(CenterY) * CenterY / (double(CenterX) * CenterX)));
        }
        LARGE_INTEGER counter{}; QueryPerformanceCounter(&counter);
        double elapsed = LastFrame && Frequency ? (counter.QuadPart - LastFrame) / Frequency : 0.0;
        LastFrame = counter.QuadPart;
        elapsed = std::clamp(elapsed, 0.0, 0.1);

        float target = 0.0f;
        bool follow = false;
        auto ped = player && GetCurrentPed ? static_cast<char*>(GetCurrentPed(player, 0)) : nullptr;
        // A new pedestrian (respawn after being wasted or busted, new game) starts upright.
        static char* lastPed = nullptr;
        if (ped != lastPed)
        {
            if (ped && !*reinterpret_cast<char**>(ped + 0x16C)) { Angle = 0.0f; LastFrame = 0; }
            lastPed = ped;
        }
        if (Enabled && ped)
        {
            auto car = *reinterpret_cast<char**>(ped + 0x16C);
            auto object = *reinterpret_cast<char**>(ped + 0x168);
            int heading = 0;
            if (car && RotateVehicle)
            {
                auto sprite = *reinterpret_cast<char**>(car + 0x50);
                if (sprite) { heading = *reinterpret_cast<uint16_t*>(sprite); follow = true; }
            }
            else if (!car && object && RotateFoot)
            {
                heading = *reinterpret_cast<int16_t*>(object + 0x40); follow = true;
            }
            // Headings count 1440 units per turn, zero pointing down the screen and
            // growing counterclockwise; the view turns clockwise by the angle.
            if (follow) target = float(heading) * float(M_PI) / 720.0f - float(M_PI);
        }
        // Like Chinatown Wars, keep the current orientation while not following
        // (on foot by default): turning the view with the pedestrian would make
        // screen-relative movement curve endlessly.
        if (!follow && Enabled) target = Angle;
        float difference = target - Angle;
        while (difference > float(M_PI)) difference -= 2.0f * float(M_PI);
        while (difference < -float(M_PI)) difference += 2.0f * float(M_PI);
        float blend = Smoothing > 0.0f ? 1.0f - float(std::exp(-elapsed / Smoothing)) : 1.0f;
        if (!LastFrame || elapsed <= 0.0) blend = 1.0f;
        Angle += difference * blend;
        while (Angle > float(M_PI)) Angle -= 2.0f * float(M_PI);
        while (Angle < -float(M_PI)) Angle += 2.0f * float(M_PI);
        if (!Enabled && std::fabs(Angle) < 0.0005f) Angle = 0.0f;
        Active = Angle != 0.0f && OriginalDrawTile != nullptr;
        Sin = std::sin(Angle); Cos = std::cos(Angle);
        if (Log::Enabled && !Logged && Active)
        {
            char message[200]{};
            sprintf_s(message, "GTA2 camera rotation active: centre=%.0f,%.0f expand=%.3f range=%.3f zoom=%.3f z=%.3f", CenterX, CenterY, Expand,
                nBlockRangeFactor.is_initialized() ? nBlockRangeFactor / 16384.0 : 0.0, camera ? *reinterpret_cast<int*>(camera + 0xA4) / 16384.0 : 0.0,
                camera ? *reinterpret_cast<int*>(camera + 0xA0) / 16384.0 : 0.0);
            Log::Write(message); Logged = true;
        }
    }

    void** ExportSlot(const char* name)
    {
        auto module = GetModuleHandleW(nullptr);
        auto begin = reinterpret_cast<uintptr_t>(module);
        auto headers = reinterpret_cast<PIMAGE_NT_HEADERS>(begin + reinterpret_cast<PIMAGE_DOS_HEADER>(module)->e_lfanew);
        std::string bytes;
        for (auto c : std::string_view(name))
        {
            char byte[4]{};
            sprintf_s(byte, "%02X ", uint8_t(c));
            bytes += byte;
        }
        auto text = hook::range_pattern(begin, begin + headers->OptionalHeader.SizeOfImage, bytes + "00").get_first();
        auto address = reinterpret_cast<uintptr_t>(text);
        char signature[128]{};
        sprintf_s(signature, "68 %02X %02X %02X %02X A1 ? ? ? ? 50 FF 15 ? ? ? ? A3 ? ? ? ? 83 3D",
            unsigned(address & 255), unsigned((address >> 8) & 255), unsigned((address >> 16) & 255), unsigned(address >> 24));
        return *hook::module_pattern(module, signature).get_first<void**>(18);
    }

    void Read(SettingsReader& ini)
    {
        RotateVehicle = ini.ReadBoolean("CAMERA", "RotateInVehicles", true);
        RotateFoot = ini.ReadBoolean("CAMERA", "RotateOnFoot", false);
        Smoothing = std::clamp(ini.ReadFloat("CAMERA", "RotationSmoothing", 0.35f), 0.0f, 2.0f);
        ToggleKey = ini.ReadInteger("CAMERA", "ToggleRotationKey", 'C');
        RangeScale = std::clamp(ini.ReadFloat("MAIN", "FOVFactor", 1.0f), 0.5f, 2.0f);
        SmoothFollow = ini.ReadBoolean("CAMERA", "SmoothFollow", true);
        FollowTime = std::clamp(ini.ReadFloat("CAMERA", "FollowTime", 0.25f), 0.0f, 2.0f);
        HeightTime = std::clamp(ini.ReadFloat("CAMERA", "HeightTime", 0.35f), 0.0f, 3.0f);
        MaxLead = std::clamp(ini.ReadFloat("CAMERA", "MaxLookAhead", 0.5f), 0.0f, 1.0f);
    }

    void Install(SettingsReader& ini)
    {
        // Changes from FusionFixHub or a preset apply at once, as from the in-game options
        static auto readEnabled = [] { Enabled = SettingsReader().ReadBoolean("CAMERA", "RotateWithPlayer", true); };
        readEnabled();
        Read(ini);
        FixSettings().OnChange("CAMERA.RotateWithPlayer", [] { RWGTA::GameThread::Post(readEnabled); });
        for (auto id : { "CAMERA.RotateInVehicles", "CAMERA.RotateOnFoot", "CAMERA.RotationSmoothing",
            "CAMERA.ToggleRotationKey", "MAIN.FOVFactor", "CAMERA.SmoothFollow", "CAMERA.FollowTime", "CAMERA.HeightTime", "CAMERA.MaxLookAhead" })
            FixSettings().OnChange(id, [] { RWGTA::GameThread::Post([] { SettingsReader values; Read(values); }); });
        LARGE_INTEGER frequency{}; QueryPerformanceFrequency(&frequency); Frequency = double(frequency.QuadPart);

        auto projection = hook::pattern("83 EC 10 53 55 56 8B F1 57 8D 44 24 14 8B 4E 68 8D BE A4 00 00 00");
        ProjectionHook = safetyhook::create_inline(projection.get_first(), UpdateProjection);
        auto update = hook::pattern("51 56 57 8B F1 E8 ? ? ? ? 8D BE A0 00 00 00 8D 44 24 08 57 50 B9");
        CameraUpdateHook = safetyhook::create_inline(update.get_first(), UpdateCamera);

        auto generator = hook::pattern("83 EC 68 53 55 56 8B F1 57 8D 4C 24 18 89 74 24 4C E8");
        nSpawnMargin.SetAddress(*generator.get_first<int*>(0x22));
        auto ahead = hook::pattern("A0 ? ? ? ? 84 C0 89 74 24 2C C7 44 24 1C 00 00 00 00 74 3B 68 ? ? ? ? E8 ? ? ? ? 48 83 F8 03 77 2B FF 24 85 ? ? ? ? B0 01 A2");
        bSpawnAhead.SetAddress(*ahead.get_first<uint8_t*>(1));
        nSpawnSide.SetAddress(*ahead.get_first<uint8_t*>(47));
        auto tries = hook::pattern("A0 ? ? ? ? 8A 0D ? ? ? ? C6 44 24 7C 00 84 C9 0F 86");
        nSpawnTries.SetAddress(*tries.get_first<uint8_t*>(7));
        GeneratorHook = safetyhook::create_inline(generator.get_first(), GeneratePeds);
        // The zone's pedestrian density / 25 against the number in view.
        auto limit = hook::pattern("B8 1F 85 EB 51 F7 E9 C1 FA 03 8B C2 33 C9 C1 E8 1F 03 D0 8B 44 24 ? 8A 48 06 3B CA");
        LimitHook = safetyhook::create_mid(limit.get_first(19), [](SafetyHookContext& context)
        {
            if (LimitScale != 1.0) context.edx = uint32_t(std::lround(int(context.edx) * LimitScale));
        });


        gbh_DrawTile.SetAddress(ExportSlot("gbh_DrawTile"));
        gbh_DrawTilePart.SetAddress(ExportSlot("gbh_DrawTilePart"));
        gbh_DrawQuad.SetAddress(ExportSlot("gbh_DrawQuad"));
        gbh_DrawQuadClipped.SetAddress(ExportSlot("gbh_DrawQuadClipped"));
        gbh_DrawTriangle.SetAddress(ExportSlot("gbh_DrawTriangle"));
        auto loader = hook::pattern("55 8B EC B8 80 13 00 00 E8 ? ? ? ? 53 56 57 83 7D 08 00 75 07 33 C0 E9");
        auto layers = hook::pattern("81 EC 80 00 00 00 A0 ? ? ? ? 53 55 56 8B F1 57 84 C0 89 74 24 10");
        auto range = hook::pattern("68 ? ? ? ? 52 8D 4C 24 20 E8 ? ? ? ? 8B 00 8D 4C 24 2C 8D 54 24 4C 51 52");
        auto frame = hook::pattern("8B 41 1C 8B 0D ? ? ? ? 05 4C 01 00 00 A3 ? ? ? ? E8");
        auto world = hook::pattern("83 EC 10 8D 54 24 1C 56 8B F1 57 8D 4C 24 08 8D 86 A0 00 00 00 50 51 8D 44 24 14 52 50 B9 ? ? ? ? E8");
        auto ped = hook::pattern("8B 41 68 83 F8 02 74 0C 83 F8 03 74 07 8B 81 C4 02 00 00 C3");

        GetCurrentPed = reinterpret_cast<decltype(GetCurrentPed)>(ped.get_first());
        nBlockRangeFactor.SetAddress(*range.get_first<int*>(1));
        LoaderHook = safetyhook::create_inline(loader.get_first(), LoadRenderer);
        LayersHook = safetyhook::create_inline(layers.get_first(), DrawLayers);
        // Labels always rotate their anchors. Arrows still rotate at the draw
        // hook; score pop-ups rotate only their anchors, keeping text readable.
        WorldToScreenHooks[0] = safetyhook::create_inline(world.get(0).get<void>(), WorldToScreen0);
        auto score = hook::pattern("A1 ? ? ? ? 83 EC 10 53 55 8B 68 38 8B 44 24 1C 56 81 C5 4C 01 00 00 57 48 8B F9 74 04 33 F6 EB 05 BE 04 00 00 00");
        ScoreHook = safetyhook::create_inline(score.get_first(), DrawScore);
        WorldToScreenHooks[1] = safetyhook::create_inline(world.get(1).get<void>(), WorldToScreen1);
        FrameHook = safetyhook::create_mid(frame.get_first(), [](SafetyHookContext& context)
        {
            Frame(reinterpret_cast<void*>(context.ecx));
        });
        Attach(); // the renderer may already be loaded

        // Target arrows. Far targets get a ring of fixed on-screen radius, kept in
        // units of 64 pixels (one block at the default camera height). Near targets
        // place the arrow a set world distance short of the target, but the game
        // still converts that radius through the 64-pixel unit, so the arrow lands
        // too far out whenever the camera is higher than default (issue 2181).
        // Keep near-target radii in world units.
        auto arrow = hook::pattern("8B 08 68 ? ? ? ? 89 4C 24 14 8D 4C 24 18 E8 ? ? ? ? 85 C0 75 ? 8B 46 78 8A 48 20");
        ArrowHook = safetyhook::create_mid(arrow.get_first(2), [](SafetyHookContext& context)
        {
            auto arrowState = reinterpret_cast<char*>(context.esi);
            auto target = *reinterpret_cast<char**>(arrowState + 0x78);
            bool close = target && *reinterpret_cast<uint8_t*>(target + 0x20);
            if (close) context.ecx = *reinterpret_cast<uint32_t*>(arrowState + 0x10);
        });

        Log::Write("GTA2 rotating camera installed.");
    }
}
