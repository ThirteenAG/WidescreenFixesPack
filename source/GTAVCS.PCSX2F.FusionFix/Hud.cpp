#include "Game.hpp"
extern "C" {
#include "ps2/pcsx2f_api.h"
}

namespace vcs {
namespace {
// Each phase uses the original game routine, with one allocation-free scope.
// Buffered font vertices are transformed when appended, so later buffer flushes
// do not need to infer which HUD element originally produced a glyph.
template<uintptr_t Address, DrawMode Mode, class Signature> struct HudPhase;
template<uintptr_t Address, DrawMode Mode, class Return, class... Args>
struct HudPhase<Address, Mode, Return(Args...)> {
    inline static safetymips::GameInline<Return(Args...)> hook;
    static Return Draw(Args... args) {
        DrawScope scope(Mode);
        return hook.call(args...);
    }
    static void Install() { hook = safetymips::create_inline_game(Address, Draw); }
};
template<uintptr_t Address, DrawMode Mode, class Signature = uint64_t(void*)>
void Phase() { HudPhase<Address, Mode, Signature>::Install(); }

safetymips::GameInline<void(const char*, const char*, const char*, bool)> loadingScreen;
safetymips::GameInline<uint64_t()> islandLoadingScreen;

// Both screens are drawn only before a blocking load, which no game frame
// interrupts. Fades to black for interiors and cutscenes don't draw them.
void LoadingScreen(const char* title, const char* step, const char* splash, bool fewerSteps)
{
    FrameLimitUnthrottle = settings.unthrottle != 0;
    DrawScope scope(DrawMode::Center);
    loadingScreen.call(title, step, splash, fewerSteps);
}

uint64_t IslandLoadingScreen()
{
    FrameLimitUnthrottle = settings.unthrottle != 0;
    return islandLoadingScreen.call();
}

// CHud::DrawSubtitles lays the subtitles out at their new size, so lines wrap in the
// original width. They grow downwards from their first line and move up only when they
// would pass the screen's bottom margin, or the original bottom when that was lower already.
safetymips::GameInline<uint64_t(void*)> drawSubtitles;
safetymips::GameInline<uint64_t(const uint16_t*, int, int)> printString;
pcsx2::GameFunction<Rect*()> fontRect;
pcsx2::GameFunction<int()> fontWrap;
pcsx2::GameFunction<void(float)> setFontScale;
pcsx2::GameFunction<float()> fontScale, fontHeight;
pcsx2::GameFunction<int(const uint16_t*, int*, int, const Rect*, int)> stringWidth;
pcsx2::GameFunction<int(const uint16_t*, int, const Rect*, int)> wrappedLines;
bool inSubtitles = false;

float SubtitleBottom(const uint16_t* text, const Rect& rect, int wrap)
{
    // The subtitles are centred: the first line starts where the game centres it.
    int characters = 0;
    const int width = stringWidth(text, &characters, int(rect.left), &rect, wrap);
    const int left = int((rect.right - rect.left) * 0.5f - float(width / 2) + rect.left);
    return rect.top + float(wrappedLines(text, left, &rect, wrap)) * fontHeight();
}

uint64_t PrintString(const uint16_t* text, int x, int y)
{
    if (!inSubtitles || settings.subtitlesScale == 1.0f)
        return printString.call(text, x, y);
    auto& rect = *fontRect();
    const Rect savedRect = rect;
    const int wrap = fontWrap() & 0xFF;
    const float scale = fontScale();
    const float originalBottom = SubtitleBottom(text, rect, wrap);
    setFontScale(scale * settings.subtitlesScale);
    const float bottom = SubtitleBottom(text, rect, wrap);
    const float limit = originalBottom > 268.0f ? originalBottom : 268.0f;
    if (bottom > limit)
    {
        rect.top -= bottom - limit;
    }
    // The rectangle also clips the letters.
    const float shown = (bottom < limit ? bottom : limit) + 4.0f;
    if (rect.bottom < shown)
    {
        rect.bottom = shown;
    }
    const auto result = printString.call(text, x, y);
    setFontScale(scale);
    rect = savedRect;
    return result;
}

uint64_t DrawSubtitles(void* hud)
{
    inSubtitles = true;
    const auto result = drawSubtitles.call(hud);
    inSubtitles = false;
    return result;
}
}
void InstallHud() {
    Phase<0x21F348, DrawMode::Center, uint64_t()>(); // Render2DStuff: scripts, empire UI, messages
    Phase<0x21F900, DrawMode::Center, void()>(); // Text rendered after the fade
    Phase<0x272E78, DrawMode::Center, uint64_t()>(); // Credits
    Phase<0x31C628, DrawMode::Center>(); // CHud::Draw
    Phase<0x31CA80, DrawMode::Center>(); // CHud::DrawAfterFade
    Phase<0x31DB20, DrawMode::RightTop, uint64_t(void*, int16_t)>(); // Health value is passed in a1
    Phase<0x31E168, DrawMode::RightTop>(); // Stamina
    Phase<0x31E3F8, DrawMode::RightTop>(); // Armour
    Phase<0x31EB18, DrawMode::RightTop>(); // Cash
    Phase<0x31ED10, DrawMode::RightTop>(); // Time
    Phase<0x31F478, DrawMode::RightTop>(); // Weapon and ammunition
    Phase<0x31FDF0, DrawMode::RightTop>(); // Wanted level
    Phase<0x31FFF0, DrawMode::RightTop, uint64_t()>(); // Media level
    Phase<0x320338, DrawMode::RightBottom>(); // Zone name
    Phase<0x320710, DrawMode::RightBottom>(); // Vehicle name
    Phase<0x3209D0, DrawMode::RightTop>(); // Counter labels
    Phase<0x320C08, DrawMode::RightTop>(); // Mission clock
    Phase<0x320F28, DrawMode::RightTop>(); // Mission counters and bars
    Phase<0x321500, DrawMode::LeftBottom>(); // Radar map, disc, mask and blips
    Phase<0x323018, DrawMode::Aim>(); // Screen-space crosshairs
    Phase<0x113D50, DrawMode::World>(); // Keep projected world marker centers
    Phase<0x1E10E8, DrawMode::World, uint64_t()>(); // Pickup labels stay at their projected position

    // The widescreen weapon icon is 45.5 wide, 12% wider than the 4:3 one (54) looks.
    // 40.5 has the same proportions; the center stays at 442.25.
    injector::WriteMemory<uint16_t>(0x31F5CC, 0x43E7); // Right edge 462.5
    injector::WriteMemory<uint16_t>(0x31F5D0, 0x4000);
    injector::WriteMemory<uint16_t>(0x31F620, 0x4222); // Width 40.5

    loadingScreen = safetymips::create_inline_game(0x21E170, LoadingScreen);
    islandLoadingScreen = safetymips::create_inline_game(0x21E590, IslandLoadingScreen);

    fontRect.bind(0x3F4080); // CFont::GetRect
    fontWrap.bind(0x3F40A0); // CFont::GetWrap
    setFontScale.bind(0x3F40B0); // CFont::SetScale
    fontScale.bind(0x3F4100); // CFont::GetScale
    fontHeight.bind(0x3F4138); // CFont::GetHeight
    stringWidth.bind(0x3F4280); // CFont::GetStringWidth
    wrappedLines.bind(0x3F4308); // CFont::GetNumberLines
    printString = safetymips::create_inline_game(0x3F3D10, PrintString); // CFont::PrintString
    drawSubtitles = safetymips::create_inline_game(0x3219E0, DrawSubtitles); // CHud::DrawSubtitles
}
}
