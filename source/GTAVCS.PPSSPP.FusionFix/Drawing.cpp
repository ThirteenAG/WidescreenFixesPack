#include "Game.hpp"
#include "SubtitleText.hpp"
#include <algorithm>
#include <array>
namespace vcsws {
namespace {
// Frontend images: fill the sides of contained full-screen artwork before the
// image binds its raster.
SafetyMipsInline imageHook, focusedImageHook;
void ImageBackground(const void* item) {
    const auto* rect = reinterpret_cast<const int*>(static_cast<const char*>(item) + 0xC);
    Drawing::Background(console::Rect{float(rect[0]), float(rect[1] + rect[3]), float(rect[0] + rect[2]), float(rect[1])});
}
void DrawImage(void* item) { ImageBackground(item); imageHook.call<void>(item); }
void DrawFocusedImage(void* item) { ImageBackground(item); focusedImageHook.call<void>(item); }
template<uintptr_t Reference, Anchor Mode, class Signature=void()>
void Phase() { console::portable::StoryDrawPhase<Drawing,Reference,Mode,Signature>::Install(Address<Reference>()); }

// Subtitles are laid out by the game at their new size, so lines wrap in the original width.
// They grow downwards from their first line and move up only when they would pass the screen's
// bottom margin, or the original bottom when that was lower already.
injector::hook_back<void(const uint16_t*, int, int)> printSubtitleHooks[2];
template<class Signature, class... Args> auto Font(uintptr_t function, Args... args)
{
    return injector::cstd<Signature>::call(function, args...);
}
float SubtitleBottom(const uint16_t* text, const console::Rect& rect, int wrap)
{
    using namespace subtitle_text;
    // The first line starts where CHud centres it, as in cFontSystem::PrintText.
    int characters = 0;
    const int width = Font<int(const uint16_t*, int*, int, const console::Rect*, bool)>(profile.get<0x08B0C660>(), text, &characters, int(rect.left), &rect, wrap != 0);
    const int left = int((rect.right - rect.left) * 0.5f - float(width / 2) + rect.left);
    const int lines = Font<int(const uint16_t*, int, const console::Rect*, uint8_t)>(profile.get<0x08B0C6DC>(), text, left, &rect, uint8_t(wrap));
    return rect.top + float(lines) * Font<float()>(profile.get<0x08B0C580>());
}
template<unsigned Site> void PrintSubtitles(const uint16_t* text, int x, int y)
{
    using namespace subtitle_text;
    if (settings.subtitles == 1.0f)
    {
        printSubtitleHooks[Site].fun(text, x, y);
        return;
    }
    auto& rect = *Font<console::Rect*()>(profile.get<0x08B0C508>());
    const console::Rect original = rect;
    const int wrap = Font<uint8_t()>(profile.get<0x08B0C518>());
    const float scale = Font<float()>(profile.get<0x08B0C554>());
    const float originalBottom = SubtitleBottom(text, rect, wrap);
    Font<void(float)>(profile.get<0x08B0C520>(), scale * settings.subtitles);
    const float bottom = SubtitleBottom(text, rect, wrap);
    const float limit = std::max(originalBottom, 268.0f);
    if (bottom > limit)
        rect.top -= bottom - limit;
    // The rectangle also clips the letters.
    rect.bottom = std::max(rect.bottom, std::min(bottom, limit) + 4.0f);
    printSubtitleHooks[Site].fun(text, x, y);
    Font<void(float)>(profile.get<0x08B0C520>(), scale);
    rect = original;
}
// World sprites: CSprite::CalcScreenCoors gives a width for the original 480x272 display.
SafetyMipsInline screenCoorsHook;
SafetyMipsMid rotateSpriteHook, lockOnTriangleHook, lockOnSpriteHook;
float spriteScale = 1.0f;
float SpriteRatio() { return (480.0f / 272.0f) / Drawing::settings.aspect; }
// The game scales sprites by 70 / FOV. The FOV is the widened one here, so undo the widening:
// a sprite keeps its size against the world, and zooming still enlarges it.
int SquareScreenCoors(const float* position, float* screen, float* width, float* height, uint8_t farClip)
{
    const int visible = screenCoorsHook.call<int>(position, screen, width, height, farClip);
    if (visible)
    {
        *width *= spriteScale;
        *height *= spriteScale;
    }
    return visible;
}
int ScreenCoors(const float* position, float* screen, float* width, float* height, uint8_t farClip)
{
    const int visible = SquareScreenCoors(position, screen, width, height, farClip);
    if (visible)
    {
        *width *= SpriteRatio();
    }
    return visible;
}
// The lock-on marker places its parts by the width and sizes them in screen pixels.
// Both are narrowed around the centre of the marker.
float markerX;
int MarkerScreenCoors(const float* position, float* screen, float* width, float* height, uint8_t farClip)
{
    const int visible = SquareScreenCoors(position, screen, width, height, farClip);
    markerX = screen[0];
    return visible;
}
float MarkerPartX(float x)
{
    return markerX + (x - markerX) * SpriteRatio();
}
// f17 and f0 are the horizontal parts of the turned half width and half height.
void LockOnTriangle(SafetyMipsContext& regs)
{
    regs.f12 = MarkerPartX(regs.f12);
    regs.f17 *= SpriteRatio();
    regs.f0 *= SpriteRatio();
    regs.f2 = regs.f12 - regs.f17;
}
void LockOnSprite(SafetyMipsContext& regs)
{
    const uintptr_t offset = regs.ra - Address<0x8A185C8>();
    if (offset > 0x230)
    {
        return;
    }
    // The first one is the free-aim crosshair, which stays in its place on the screen.
    if (offset > 0x100)
    {
        regs.f12 = MarkerPartX(regs.f12);
    }
    regs.f15 *= SpriteRatio();
}
// Clouds and rotating particles are turned in screen pixels, after their width was
// corrected. Turn them as if pixels were square, so that their shape stays the same at
// every angle. Trails get their angle from the screen and keep it.
void RotateSprite(SafetyMipsContext& regs)
{
    if (regs.ra != Address<0x888D8A8>() + 8 && regs.ra != Address<0x8902DF0>() + 8)
    {
        return;
    }
    regs.f0 *= SpriteRatio();
    regs.f15 /= SpriteRatio();
}
}
void SetSpriteScale(float gameFov, float usedFov)
{
    constexpr float halfRadians = 0.01745329251994329577f * 0.5f;
    // The first part gives the size of the game's own FOV, the second one is the height of the
    // world against the game's: 1 at any window shape, less when FOVFactor widens the view.
    const float world = std::tan(gameFov * halfRadians) / (std::tan(usedFov * halfRadians) * SpriteRatio());
    spriteScale = usedFov / gameFov * world;
}
void InstallDrawing() {
    Drawing::Install({Address<0x8AF47C0>(),Address<0x8AF4B70>(),Address<0x8AF4EE4>(),Address<0x8AF49B4>(),Address<0x8AF4D64>(),Address<0x8AF4E54>(),
        Address<0x8AF4650>(),Address<0x8AF4770>(),Address<0x8AF46A4>(),Address<0x8AF5130>(),Address<0x8BDDFB0>(),Address<0x8BAFB38>(),Address<0x8BAFB3C>(),Address<0x8BB01B8>(),Address<0x8974960>(),
        Address<0x8861824>(),Address<0x8AA8C8C>(),Address<0x8AF51FC>()});
    Drawing::anchor=Anchor::None;
    imageHook=safetymips::create_inline(Address<0x8904384>(),DrawImage);
    focusedImageHook=safetymips::create_inline(Address<0x890441C>(),DrawFocusedImage);
    screenCoorsHook=safetymips::create_inline(Address<0x8AA82D4>(),ScreenCoors);
    rotateSpriteHook=safetymips::create_mid<&RotateSprite>(Address<0x8AAA530>());
    lockOnTriangleHook=safetymips::create_mid<&LockOnTriangle>(Address<0x8AA96A4>());
    lockOnSpriteHook=safetymips::create_mid<&LockOnSprite>(Address<0x8AA9084>());
    injector::MakeCALL(Address<0x8A185C8>(),MarkerScreenCoors);
    // The width is a text size or a distance here.
    injector::MakeCALL(Address<0x8A41F08>(),SquareScreenCoors); // Laser dot
    injector::MakeCALL(Address<0x88136B4>(),SquareScreenCoors); // Multiplayer name tags
    Phase<0x893570C,Anchor::Center,void(const char*,const char*,const char*,bool)>();
    Phase<0x8935AA4,Anchor::Center,void()>();
    Phase<0x89372C0,Anchor::Center,void()>();
    Phase<0x8936250,Anchor::Center,void()>();
    Phase<0x89ba6ec,Anchor::Center,void(void*)>();
    Phase<0x89bdf2c,Anchor::Center,void(void*)>();
    Phase<0x89bb3e0,Anchor::TopRight,void(void*)>();
    Phase<0x89bb5cc,Anchor::TopRight,void(void*)>();
    Phase<0x89bb9ec,Anchor::TopRight,void(void*)>();
    Phase<0x89bcf8c,Anchor::TopRight,void(void*)>();
    Phase<0x89bd108,Anchor::TopRight,void(void*)>();
    Phase<0x89bd59c,Anchor::TopRight,void(void*)>();
    Phase<0x89bda30,Anchor::TopRight,void(void*)>();
    Phase<0x89bdd20,Anchor::TopRight,int(void*)>(); // Stamina: the armour bar is drawn when it returns 0
    Phase<0x89bf4f0,Anchor::TopRight,void(void*)>();
    Phase<0x89bff80,Anchor::TopRight,void(void*)>();
    Phase<0x89c4858,Anchor::TopRight,void(void*)>();
    Phase<0x89c4f8c,Anchor::TopRight,void(void*)>();
    Phase<0x89c4b68,Anchor::BottomRight,void(void*)>();
    Phase<0x89c57b4,Anchor::BottomRight,void(void*)>();
    Phase<0x89bd32c,Anchor::Radar,void(void*)>();
    Phase<0x89C0468,Anchor::Aim,void(void*)>(); // Crosshairs and scopes
    // The help box and the pager sit at the top-left corner.
    Phase<0x89C15C4,Anchor::TopLeft,void(void*)>();
    Phase<0x89BC858,Anchor::TopLeft,void(void*)>();
    Phase<0x8810484,Anchor::World,int(void*,float)>();
    Phase<0x88F6E68,Anchor::World,void()>();
    Phase<0x8A18294,Anchor::World,void()>();
    Phase<0x89c5cfc,Anchor::None,void(void*)>();
    if (subtitle_text::profile.initialize({pattern.text_addr,
        reinterpret_cast<const uint8_t*>(pattern.text_addr), pattern.text_size, console::portable::gameGP}))
    {
        printSubtitleHooks[0].fun = injector::MakeCALL(subtitle_text::profile.get<0x089BC688>(), PrintSubtitles<0>).get();
        printSubtitleHooks[1].fun = injector::MakeCALL(subtitle_text::profile.get<0x089BC800>(), PrintSubtitles<1>).get();
    }
    else
    {
        logger.Write("Subtitle size unavailable: unsupported subtitle drawing code.\n");
    }
}
}
