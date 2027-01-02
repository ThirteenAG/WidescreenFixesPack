module;

#include <stdafx.h>
#include <d3d9.h>
#include <mutex>
#include "FixSettings.hpp"

export module Frontend;

import ComVars;
import Resolution;

std::optional<float> fHudAspectRatioConstraint;
std::atomic<float> fWidescreenHudOffset{ 120.0f };
std::mutex HudLayoutMutex;
std::atomic<bool> HudLayoutChanged{ false };
union HudPos
{
    uint32_t dwPos;
    float fPos;
    HudPos(uint32_t pos) : dwPos(pos) {}
    HudPos(float pos) : fPos(pos) {}
};

class CDatEntry
{
public:
    float fPosX;
    float fPosY;
    float fOffsetX;
    float fOffsetY;

    CDatEntry(float posx, float posy, float fOffsetX, float fOffsetY)
        : fPosX(posx), fPosY(posy), fOffsetX(fOffsetX), fOffsetY(fOffsetY)
    {
    }
};

std::vector<CDatEntry> HudCoords;

// The screen size the HUD offset was made for; the offset follows a change of the constraint at once
float fHudScreenWidth = 640.0f;
float fHudScreenHeight = 480.0f;

void UpdateWidescreenHudOffset()
{
    float width = fHudScreenWidth;
    float height = fHudScreenHeight;
    float offset = -CalculateWidescreenOffset(width, height, 640.0f, 480.0f);
    if (fHudAspectRatioConstraint.has_value() && std::isfinite(*fHudAspectRatioConstraint))
    {
        float value = fHudAspectRatioConstraint.value();
        value = std::min(std::clamp(value, 4.0f / 3.0f, 32.0f / 9.0f), width / height);
        offset = -CalculateWidescreenOffset(height * value, height, 640.0f, 480.0f);
    }
    fWidescreenHudOffset.store(offset);
}

// Layout table: original element position and how far to move it for 16:9.
// Embedded from HudLayout.dat.
void LoadDatFile()
{
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&LoadDatFile), &module);
    HRSRC resource = FindResourceA(module, "HUDLAYOUT", MAKEINTRESOURCEA(10));
    HGLOBAL handle = resource ? LoadResource(module, resource) : nullptr;
    auto text = handle ? static_cast<const char*>(LockResource(handle)) : nullptr;
    if (!text)
        return;

    std::istringstream stream(std::string(text, SizeofResource(module, resource)));
    std::string line;
    while (std::getline(stream, line))
    {
        if (line.empty() || line[0] == '#' || line[0] == '\r')
            continue;

        float PosX, PosY, fOffsetX, fOffsetY;
        if (sscanf_s(line.c_str(), "%*s %f %f %f %f", &PosX, &PosY, &fOffsetX, &fOffsetY) == 4)
            HudCoords.push_back(CDatEntry(PosX, PosY, fOffsetX, fOffsetY));
    }
}

// Movies
namespace
{
    // The story scenes and the opening hold a 16:9 picture in their 4:3 frame
    bool HasWidePicture(const char* name, int, int)
    {
        return name && (_strnicmp(name, "Scene", 5) == 0 || _stricmp(name, "FMVOpening") == 0);
    }

    struct MovieQuad
    {
        float x0, y0, x1, y1, z;
        float u0, v0, u1, v1;
    };

    bool OriginalMovieSize(int frameWidth, int frameHeight)
    {
        return frameWidth == 512 && (frameHeight == 256 || frameHeight == 512);
    }

    bool pictureInBars{};

    // Sample the outer eighths while the decoded frame is still locked.
    void SampleMovie(const uint32_t* pixels, int width, int height)
    {
        static const auto& movieMode = FixSettings().Int("MAIN.FMVWidescreenMode");
        if (pictureInBars || movieMode == 0 || !pixels || width <= 0 || height < 16 ||
            (width >= height * 1.6f && !OriginalMovieSize(width, height)))
            return;

        for (int row = 0; row < 6; ++row)
        {
            int inset = height * (1 + 2 * (row / 2)) / 48;
            int y = row % 2 ? height - 1 - inset : inset;
            for (int col = 0; col < 8; ++col)
            {
                int x = width * (2 * col + 1) / 16;
                auto pixel = pixels[y * width + x];
                if ((pixel & 0xFF) > 24 || ((pixel >> 8) & 0xFF) > 24 || ((pixel >> 16) & 0xFF) > 24)
                {
                    pictureInBars = true;
                    return;
                }
            }
        }
    }

    void FitMovie(void* renderObject, MovieQuad& quad, int frameWidth, int frameHeight, const char* name, bool playing)
    {
        // Object transform in canvas units, copied to the render object by the game
        auto matrix = reinterpret_cast<const float*>(reinterpret_cast<uintptr_t>(renderObject) + 0x20);
        float objectWidth = std::fabs(matrix[0]);
        float objectHeight = std::fabs(matrix[5]);
        if (objectWidth < 1.0f || objectHeight < 1.0f || frameWidth <= 0 || frameHeight <= 0)
            return;

        // Small movie objects keep their menu layout.
        bool fullScreen = objectWidth >= 600.0f && objectHeight >= 400.0f;
        if (!fullScreen)
            return;

        bool original = OriginalMovieSize(frameWidth, frameHeight);
        bool anamorphic = original || frameWidth < frameHeight * 1.6f;
        float contentAspect = anamorphic ? 4.0f / 3.0f : float(frameWidth) / float(frameHeight);

        // Original keeps the whole movie in the game's centred 4:3 area at the height of the movie object, which leaves
        // the game's room for subtitles. Fill uses the whole screen.
        static const auto& movieMode = FixSettings().Int("MAIN.FMVWidescreenMode");
        float boxWidth = 480.0f * GetAspectRatio();
        float boxHeight = 480.0f;
        if (movieMode == 0)
        {
            boxHeight = std::min(boxHeight, objectHeight);
            boxWidth = std::min(boxWidth, boxHeight * 4.0f / 3.0f);
        }

        // Fill: a 16:9 picture between the black bars of a 4:3 movie is zoomed past the bars, as far as the screen
        // is wider than 4:3. Movies whose picture fills the frame are shown whole.
        float crop = 0.0f;
        if (movieMode != 0 && anamorphic && !pictureInBars && (!original || HasWidePicture(name, frameWidth, frameHeight)))
        {
            float visibleAspect = std::clamp(boxWidth / boxHeight, 4.0f / 3.0f, 16.0f / 9.0f);
            crop = 0.5f * (1.0f - (4.0f / 3.0f) / visibleAspect);
            contentAspect = visibleAspect;
        }

        // The movie at its own aspect, black bars around it
        float width = boxWidth;
        float height = boxWidth / contentAspect;
        if (height > boxHeight)
        {
            height = boxHeight;
            width = boxHeight * contentAspect;
        }

        float halfX = 0.5f * width / objectWidth;
        float halfY = 0.5f * height / objectHeight;
        quad.x0 = -halfX;
        quad.y0 = -halfY;
        quad.x1 = halfX;
        quad.y1 = halfY;

        // RenderMovie assumes power-of-two padding, but the texture matches the decoded frame.
        bool flipped = quad.v0 > quad.v1;
        quad.u1 = 1.0f;
        quad.v0 = flipped ? 1.0f - crop : crop;
        quad.v1 = flipped ? crop : 1.0f - crop;

        // Black bars around a playing movie. Menus also contain movie objects that aren't playing.
        if (playing)
        {
            if (auto device = Direct3DDevice.get())
                device->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
        }
    }
}

// Cutscene borders. The race intro scenes (NIS) set a letterbox height on the player's camera (+0xC8, a part of
// the screen height, 0.125 when the bars are in), animated with the scene. After the player's view the game draws
// a black bar of that height at the top and at the bottom of the screen (sub_5CBDC0), as screen quads on a canvas
// 480 high that the HUD's scale maps to the screen (its width is 480 times the aspect ratio, 640 at 4:3); the bars'
// right edge follows the screen's width. The bars were made for 4:3,
// the picture between them is 16:9. MAIN.CutsceneBorders: 0 off, 1 letterbox, 2 pillarbox, 3 both. Without the
// letterbox bars the scene fills the screen with the player view's hor+ projection. The pillarbox bars limit the
// picture to 16:9 on wider screens while the scene's letterbox is in.
namespace CutsceneBorders
{
    constexpr float FullHeight = 0.125f;
    const int* pMode = nullptr;
    const int* pAnimated = nullptr;
    float fLetterbox = 0.0f;    // the scene's letterbox height in this frame

    bool Letterbox() { return *pMode == 1 || *pMode == 3; }
    bool Pillarbox() { return *pMode == 2 || *pMode == 3; }

    // The bars' height: the scene's as it slides in and out, or the whole height at once
    float Height(float letterbox)
    {
        if (letterbox <= 0.0f)
            return 0.0f;
        return std::min(*pAnimated ? letterbox : std::max(letterbox, FullHeight), 0.45f);
    }

    // The game's screen quads (640x480 canvas, stretched over the screen) and the bars' texture
    void (__fastcall* InitQuad)(void* quad, void* edx) = nullptr;
    void (__cdecl* DrawQuad)(void* quad, void* texture, int) = nullptr;
    void** pTexture = nullptr;

    // The right edge of the letterbox bars: the canvas' width, 2 / its horizontal scale (1/320 at 4:3)
    ProtectedGameRef<float> BarRight[4];
    const float* pCanvasScaleX = nullptr;

    void UpdateBarWidth()
    {
        if (!pCanvasScaleX || !(*pCanvasScaleX > 0.0f) || !BarRight[0].is_initialized())
            return;
        float right = 2.0f / *pCanvasScaleX;
        for (auto& edge : BarRight)
        {
            if (edge.get() != right)
                edge = right;
        }
    }

    void DrawPillarbox()
    {
        float letterbox = fLetterbox;
        if (!Pillarbox() || letterbox <= 0.0f || !*pTexture)
            return;

        float aspect = GetAspectRatio();
        if (aspect <= 16.0f / 9.0f + 0.001f)
            return;

        float full = pCanvasScaleX && *pCanvasScaleX > 0.0f ? 2.0f / *pCanvasScaleX : 640.0f;
        float width = full / 2.0f * (1.0f - (16.0f / 9.0f) / aspect);
        if (*pAnimated)
            width *= std::min(letterbox / FullHeight, 1.0f);

        for (float x0 : { 0.0f, full - width })
        {
            // Corners (x, y, z, w) clockwise from the top left, then texture coordinates and colours
            alignas(16) uint8_t quad[0x80] = {};
            InitQuad(quad, nullptr);
            auto v = reinterpret_cast<float*>(quad);
            v[0] = x0;          v[1] = 0.0f;    v[2] = 0.0f;
            v[4] = x0 + width;  v[5] = 0.0f;    v[6] = 0.0f;
            v[8] = x0 + width;  v[9] = 480.0f;  v[10] = 0.0f;
            v[12] = x0;         v[13] = 480.0f; v[14] = 0.0f;
            auto colors = reinterpret_cast<uint32_t*>(quad + 0x60);
            colors[0] = colors[1] = colors[2] = colors[3] = 0x80000000;
            DrawQuad(quad, *pTexture, 0);
        }
    }
}

class Frontend
{
public:
    Frontend()
    {
        WFP::onInitEvent() += []()
        {
            fHudAspectRatioConstraint = ParseWidescreenHudOffset(FixSettings().Get("MAIN.HudAspectRatioConstraint"));

            // The 4:3 loading picture can be drawn over the last race frame. Leave the
            // world streaming indicator alone, since it is meant to overlay gameplay.
            auto loading = hook::pattern("68 ? ? ? ? E8 ? ? ? ? 83 C4 04 F6 D8 1B C0 25 ? ? ? ? C3");
            static auto PackageActive = reinterpret_cast<bool (__cdecl*)(const char*)>(injector::GetBranchDestination(loading.get_first(5)).as_int());
            WFP::onEndScene() += []()
            {
                if (!PackageActive("PC_Loading.fng"))
                    return;
                auto device = Direct3DDevice.get();
                D3DVIEWPORT9 viewport{};
                if (!device || FAILED(device->GetViewport(&viewport)))
                    return;
                LONG width = viewport.Width;
                LONG height = viewport.Height;
                // The filtered outer two units of the 640x480 picture can show
                // coloured seams inside the bars. Round the inner edges inwards.
                LONG border = (height + 239) / 240;
                LONG margin = (width * 3 - height * 4 + 5) / 6 + border;
                if (border <= 0 || 2 * border >= height || 2 * margin >= width)
                    return;
                LONG x = viewport.X;
                LONG y = viewport.Y;
                D3DRECT bars[] = {
                    { x, y, x + width, y + border },
                    { x, y + height - border, x + width, y + height },
                    { x, y + border, x + margin, y + height - border },
                    { x + width - margin, y + border, x + width, y + height - border }
                };
                device->Clear(margin > 0 ? 4 : 2, bars, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
            };

            //HUD
            {
                static ProtectedGameRef<float> fHudScaleX;
                fHudScaleX.SetAddress(*hook::pattern("D9 05 ? ? ? ? 89 7C 24 28 C7 44 24 2C 00 00 00 3F D8 C9 C7 44 24 30 00 00 00 3F").count(1).get(0).get<float*>(2));

                static std::vector<ProtectedGameRef<float>> fHudPosXArray;

                auto setHudPosRef = [&](hook::pattern pat, int offset)
                {
                    ProtectedGameRef<float> ref;
                    ref.SetAddress(pat.count(1).get(0).get<float>(offset));
                    fHudPosXArray.push_back(std::move(ref));
                };

                setHudPosRef(hook::pattern("C7 84 24 A0 00 00 00 00 00 A0 43 C7 84 24 A4 00 00 00 00 00 70 43 C7 84 24 A8 00 00 00 00 00 00 00 0F B7 48 20"), 7);
                setHudPosRef(hook::pattern("C7 44 24 74 00 00 A0 43 C7 44 24 78 00 00 70 43 C7 44 24 7C 00 00 00 00 E8 ? ? ? ? 8D 4C 24 70"), 4);
                setHudPosRef(hook::pattern("C7 84 24 84 00 00 00 00 00 A0 43 C7 84 24 88 00 00 00 00 00 70 43 C7 84 24 8C 00 00 00 00 00 00 00 E8 ? ? ? ? 8D 8C 24 80 00 00 00"), 7);
                setHudPosRef(hook::pattern("C7 84 24 94 00 00 00 00 00 A0 43 C7 84 24 98 00 00 00 00 00 70 43 C7 84 24 9C 00 00 00 00 00 00 00 E8 ? ? ? ? 8D 8C 24 90 00 00 00"), 7);
                setHudPosRef(hook::pattern("C7 44 24 74 00 00 A0 43 C7 44 24 78 00 00 70 43 C7 44 24 7C 00 00 00 00 E8 ? ? ? ? 8D 54 24 70 52"), 4);
                setHudPosRef(hook::pattern("C7 05 ? ? ? ? 00 00 A0 43 C7 05 ? ? ? ? 00 00 00 00 C7 05 ? ? ? ? 00 00 00 00 C6 05 ? ? ? ? 82"), 6);
                setHudPosRef(hook::pattern("C7 84 24 A0 01 00 00 00 00 A0 43 C7 84 24 A4 01 00 00 00 00 70 43 C7 84 24 A8 01 00 00 00 00 00 00 E8 ? ? ? ? 8D 8C 24 30 01 00 00 51 8B F0"), 7);

                ProtectedGameRef<float> temp_ref;
                temp_ref.SetAddress(*hook::pattern("D8 25 ? ? ? ? 8B 4C 24 28 6A 00 8D 54 24 48 D9 5C 24 48 89 4C 24 50 D9 44 24 28 8B 0B").count(1).get(0).get<float*>(2));
                fHudPosXArray.push_back(std::move(temp_ref));

                static ProtectedGameRef<float> fHudPosX_x2;
                fHudPosX_x2.SetAddress(*hook::pattern("D8 0D ? ? ? ? D9 5C 24 ? D9 44 24 ? D8 74 24").count(1).get(0).get<float*>(2));

                auto pattern = hook::pattern("C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? 33 D2");

                static ProtectedGameRef<float> fRearviewMirrorLeftX1;
                fRearviewMirrorLeftX1.SetAddress(pattern.get_first<float>(4));

                static ProtectedGameRef<float> fRearviewMirrorLeftX2;
                fRearviewMirrorLeftX2.SetAddress(pattern.get_first<float>(4 + 16));

                static ProtectedGameRef<float> fRearviewMirrorRightX1;
                fRearviewMirrorRightX1.SetAddress(pattern.get_first<float>(4 - 16));

                static ProtectedGameRef<float> fRearviewMirrorRightX2;
                fRearviewMirrorRightX2.SetAddress(pattern.get_first<float>(4 + 32));

                pattern = hook::pattern("C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? 7D");

                static ProtectedGameRef<float> fRadarMaskWidth1;
                fRadarMaskWidth1.SetAddress(pattern.get_first<float>(4));

                static ProtectedGameRef<float> fRadarMaskWidth2;
                fRadarMaskWidth2.SetAddress(pattern.get_first<float>(4 + 16));

                static ProtectedGameRef<float> fRadarMaskHeight1;
                fRadarMaskHeight1.SetAddress(pattern.get_first<float>(4 + 24));

                static ProtectedGameRef<float> fRadarMaskHeight2;
                fRadarMaskHeight2.SetAddress(pattern.get_first<float>(4 + 40));

                //graph of the dyno result issue #366 / #462
                pattern = hook::pattern("6A ? 68 ? ? ? ? 68 ? ? ? ? 8B C8 E8 ? ? ? ? EB ? 33 C0 8B CF");

                static ProtectedGameRef<std::array<float, 2>> fDynoResultOffset;
                fDynoResultOffset.SetAddress(*pattern.get_first<std::array<float, 2>*>(8));

                //controls screenshot aspect ratio issue #462
                static auto Width43 = 0;
                pattern = hook::pattern("DA 0D ? ? ? ? 55 56 8B F0 A1 ? ? ? ? 99"); //5C30AC
                injector::WriteMemory(pattern.get_first(2), &Width43, true);

                onResChange() += [](int Width, int Height)
                {
                    fHudScaleX = (1.0f / static_cast<float>(Width) * (static_cast<float>(Height) / 480.0f)) * 2.0f;

                    float fHudPosX = 640.0f / (640.0f * fHudScaleX);

                    for (auto& pos : fHudPosXArray)
                    {
                        pos = fHudPosX;
                    }

                    fHudPosX_x2 = fHudPosX * 2.0f;

                    float fHudOffset = ((480.0f * (static_cast<float>(Width) / static_cast<float>(Height))) - 640.0f) / 2.0f;

                    fRearviewMirrorLeftX1 = (fHudPosX - 320.0f) + 200.0f;
                    fRearviewMirrorLeftX2 = (fHudPosX - 320.0f) + 200.0f;
                    fRearviewMirrorRightX1 = (fHudPosX - 320.0f) + 440.0f;
                    fRearviewMirrorRightX2 = (fHudPosX - 320.0f) + 440.0f;

                    fRadarMaskWidth1 = static_cast<float>(Width) * 2.0f;
                    fRadarMaskWidth2 = static_cast<float>(Width) * 2.0f;
                    fRadarMaskHeight1 = static_cast<float>(Height) * 2.0f;
                    fRadarMaskHeight2 = static_cast<float>(Height) * 2.0f;

                    fDynoResultOffset = { 79.0f + fHudOffset, 60.0f };

                    Width43 = static_cast<uint32_t>(static_cast<float>(Height) * (4.0f / 3.0f));

                    {
                        std::lock_guard lock(HudLayoutMutex);
                        fHudScreenWidth = static_cast<float>(Width);
                        fHudScreenHeight = static_cast<float>(Height);
                        UpdateWidescreenHudOffset();
                    }
                };

                FixSettings().OnChange("MAIN.HudAspectRatioConstraint", []()
                {
                    HudLayoutChanged = true;
                });

                WFP::onGameProcessEvent() += []()
                {
                    if (!HudLayoutChanged.exchange(false))
                        return;

                    const auto constraint = ParseWidescreenHudOffset(FixSettings().Get("MAIN.HudAspectRatioConstraint"));
                    {
                        std::lock_guard lock(HudLayoutMutex);
                        fHudAspectRatioConstraint = constraint;
                        UpdateWidescreenHudOffset();
                    }
                    if (cFEng::pInstance && *cFEng::pInstance)
                        cFEng::MakeLoadedPackagesDirty(*cFEng::pInstance, 0);
                };

                LoadDatFile();

                static auto WidescreenHud = [](HudPos& HudPosX, HudPos& HudPosY)
                {
                    auto it = std::find_if(HudCoords.begin(), HudCoords.end(),
                                           [cc = CDatEntry(std::floor(HudPosX.fPos), std::floor(HudPosY.fPos), 0.0f, 0.0f)]
                                           (const CDatEntry& cde) -> bool
                    {
                        return (int(cc.fPosX) == int(cde.fPosX) && int(cc.fPosY) == int(cde.fPosY));
                    });

                    if (it != HudCoords.end())
                    {
                        constexpr auto fBaseOffset = (480.0f * (16.0f / 9.0f) - 640.0f) / 2.0f;
                        const float offset = fWidescreenHudOffset.load();

                        if (it->fOffsetX >= 0.0f)
                            HudPosX.fPos += offset + (it->fOffsetX - fBaseOffset);
                        else
                            HudPosX.fPos -= offset - (it->fOffsetX + fBaseOffset);

                        HudPosY.fPos += it->fOffsetY;
                    }
                };

                uint32_t* dword_51B190 = hook::pattern("89 4C 24 60 89 54 24 64 74 ? 8D 8C 24 F0 00 00 00 51").count(1).get(0).get<uint32_t>(0);
                struct HudHook
                {
                    void operator()(injector::reg_pack& regs)
                    {
                        HudPos HudPosX = regs.ecx;
                        HudPos HudPosY = regs.edx;
                        WidescreenHud(HudPosX, HudPosY);
                        *(uint32_t*)(regs.esp + 0x60) = HudPosX.dwPos;
                        *(uint32_t*)(regs.esp + 0x64) = HudPosY.dwPos;
                    }
                }; injector::MakeInline<HudHook>((uint32_t)dword_51B190, (uint32_t)dword_51B190 + 8);

                uint32_t* dword_51D64E = hook::pattern("8B 4B 1C 8B 54 24 18 89 0A 8B 43 20").count(1).get(0).get<uint32_t>(0);
                struct BlipsHook
                {
                    void operator()(injector::reg_pack& regs)
                    {
                        HudPos HudPosX = *(uint32_t*)(regs.ebx + 0x1C);
                        HudPos HudPosY = *(uint32_t*)(regs.ebx + 0x20);
                        WidescreenHud(HudPosX, HudPosY);
                        // Keep the authored position for the next draw and for the other HUD layers.
                        *(uint32_t*)(regs.edx) = HudPosX.dwPos;
                        regs.eax = HudPosY.dwPos;
                    }
                }; injector::MakeInline<BlipsHook>((uint32_t)dword_51D64E + 7);

                uint32_t* dword_4C66B3 = hook::pattern("D9 56 48 8B 4E 1C D8 2D ? ? ? ? 89 4C 24 28 8B 56 20 89 54 24 2C 8B 46 24").count(1).get(0).get<uint32_t>(0); //addresses from 1.1 exe
                struct HudHook2
                {
                    void operator()(injector::reg_pack& regs)
                    {
                        float esi48 = 0.0f;
                        _asm {fst dword ptr[esi48]}
                        *(float*)(regs.esi + 0x48) = esi48;
                        regs.ecx = *(uint32_t*)(regs.esi + 0x1C);
                        regs.edx = *(uint32_t*)(regs.esi + 0x20);
                        HudPos HudPosX = regs.ecx;
                        HudPos HudPosY = regs.edx;
                        WidescreenHud(HudPosX, HudPosY);
                        regs.ecx = HudPosX.dwPos;
                    }
                }; injector::MakeInline<HudHook2>((uint32_t)dword_4C66B3, (uint32_t)dword_4C66B3 + 6);

                uint32_t* dword_5050FB = hook::pattern("D8 02 D9 1E D9 41 04 D8 60 04 D8 4C 24 10 D8 42 04 D8 40 04 D9 5E 04 D9 41 08 D8 60 08").count(1).get(0).get<uint32_t>(0); //addresses from 1.1 exe
                struct StopSignHook
                {
                    void operator()(injector::reg_pack& regs)
                    {
                        float esi00 = 0.0f;
                        float ecx4 = *(float*)(regs.ecx + 0x04);
                        HudPos HudPosX = *(uint32_t*)(regs.edx + 0x00);
                        HudPos HudPosY = *(uint32_t*)(regs.edx + 0x04);
                        WidescreenHud(HudPosX, HudPosY);
                        _asm {fadd dword ptr[HudPosX.fPos]}
                        _asm {fstp dword ptr[esi00]}
                        *(float*)(regs.esi + 0x00) = esi00;
                        _asm fld dword ptr[ecx4]
                    }
                }; injector::MakeInline<StopSignHook>((uint32_t)dword_5050FB, (uint32_t)dword_5050FB + 7);
            }

            // Cutscene borders
            CutsceneBorders::pMode = &FixSettings().Int("MAIN.CutsceneBorders");
            CutsceneBorders::pAnimated = &FixSettings().Int("MAIN.AnimatedCutsceneBorders");
            auto pattern = hook::pattern("55 8B EC 83 E4 F0 81 EC 88 00 00 00 56 8B 35 ? ? ? ? 85 F6 57 0F 84");
            CutsceneBorders::pTexture = *pattern.get_first<void**>(15);
            CutsceneBorders::InitQuad = reinterpret_cast<decltype(CutsceneBorders::InitQuad)>(injector::GetBranchDestination(pattern.get_first(0x20)).as_int());
            CutsceneBorders::DrawQuad = reinterpret_cast<decltype(CutsceneBorders::DrawQuad)>(injector::GetBranchDestination(pattern.get_first(0xFD)).as_int());

            // The bars' right edge (640.0 in the top and the bottom quad)
            auto hudScale = hook::pattern("D9 05 ? ? ? ? 89 7C 24 28 C7 44 24 2C 00 00 00 3F D8 C9 C7 44 24 30 00 00 00 3F");
            CutsceneBorders::pCanvasScaleX = *hudScale.get_first<float*>(2);
            int i = 0;
            for (auto offset : { 0xC9, 0xE1, 0x135, 0x145 })
            {
                auto address = reinterpret_cast<uintptr_t>(pattern.get_first(offset));
                CutsceneBorders::BarRight[i++].SetAddress(hook::range_pattern(address, address + sizeof(float), "00 00 20 44").get_first<float>());
            }

            // The bars' height, read from the player's camera after the checks that the view is drawn
            static auto BarsHeightHook = safetyhook::create_mid(pattern.get_first(0x84), [](SafetyHookContext& regs)
            {
                auto& letterbox = *reinterpret_cast<float*>(regs.esp + 0x0C);
                CutsceneBorders::fLetterbox = letterbox;
                letterbox = CutsceneBorders::Letterbox() ? CutsceneBorders::Height(letterbox) : 0.0f;
            });

            // The pillarbox bars after the letterbox bars
            static SafetyHookInline shDrawBars = {};
            shDrawBars = safetyhook::create_inline(pattern.get_first(), static_cast<void(*)()>([]()
            {
                CutsceneBorders::fLetterbox = 0.0f;
                CutsceneBorders::UpdateBarWidth();
                shDrawBars.unsafe_ccall();
                CutsceneBorders::DrawPillarbox();
            }));

            // The compressed video stream must fit a complete keyframe, independently of the decoded texture.
            auto videoBuffer = hook::pattern("53 53 68 00 20 03 00 51 68 00 00 10 00 52 8B C8 E8");
            injector::WriteMemory<uint32_t>(videoBuffer.get_first(9), 4 * 1024 * 1024, true);

            // RenderMovie(FE movie object): the movie quad's corners and texture coordinates are pushed for the render
            // object setup call (render object in ebx), the movie's texture info is a local at esp+0x48; the movie
            // object holds the movie's name at +0x24
            static void** MoviePlayer = *hook::get_pattern<void**>("A1 ? ? ? ? 8A 48 ? 84 C9 DE F9", 1);
            pMoviePlayer = MoviePlayer;
            pattern = hook::pattern("68 00 00 00 3F 68 00 00 00 3F 68 00 00 00 BF 68 00 00 00 BF 8B CB E8 ? ? ? ? 8B 44 24 18 8B CB");
            static auto RenderMovieHook = safetyhook::create_mid(pattern.get_first(22), [](SafetyHookContext& regs)
            {
                auto texture = *reinterpret_cast<uintptr_t*>(regs.esp + 0x48);
                auto movieObject = *reinterpret_cast<uintptr_t*>(regs.ebp + 8);
                if (texture && regs.ebx)
                    FitMovie(reinterpret_cast<void*>(regs.ebx), *reinterpret_cast<MovieQuad*>(regs.esp), *reinterpret_cast<int16_t*>(texture + 0x44), *reinterpret_cast<int16_t*>(texture + 0x46), *reinterpret_cast<const char**>(movieObject + 0x24), *MoviePlayer != nullptr);
            });

            auto createMovie = hook::pattern("C7 07 ? ? ? ? A1 ? ? ? ? 33 ED 3B C5 89 3D ? ? ? ? 75 78");
            static auto createMovieHook = safetyhook::create_mid(createMovie.get_first(), [](SafetyHookContext&)
            {
                pictureInBars = false;
            });

            auto uploadMovie = hook::pattern("8B 48 40 8B D1 57 8B 7C 24 0C C1 E9 02 F3 A5 8B CA 83 E1 03 F3 A4 A1");
            static auto uploadMovieHook = safetyhook::create_mid(uploadMovie.get_first(), [](SafetyHookContext& regs)
            {
                auto size = reinterpret_cast<const uint16_t*>(regs.eax + 0x44);
                SampleMovie(reinterpret_cast<const uint32_t*>(regs.esi), size[0], size[1]);
            });

            // RenderMovie reads a flag of the movie player even when no movie is playing; skip it then
            pattern = hook::pattern("A1 ? ? ? ? 8A 48 ? 84 C9 DE F9");
            static auto loc_5369CC = pattern.get_first(14);
            static auto MovieStartHookCrashFix = safetyhook::create_mid(pattern.get_first(5), [](SafetyHookContext& regs)
            {
                if (!regs.eax)
                    *(void**)(regs.esp - 4) = loc_5369CC;
            });
        };
    }
} Frontend;
