#include "Game.hpp"
#include "Shared/Console/PatchNotice.hpp"
#include "TextSpacing.hpp"
#include "MenuFont.hpp"
#include "MenuFrontend.hpp"
#include "ButtonGlyph.hpp"
#include <algorithm>
#include <array>
namespace lcsws {
namespace {
bool inHud = false;
// Text of the crosshair section is laid out like the rest of the centred text.
bool Centered() { return Drawing::anchor == Anchor::Center || Drawing::anchor == Anchor::Aim; }
SafetyMipsInline printHook;
int PrintText(const uint16_t* text, void* lines, float x, float y)
{
    const bool topLeft = inHud && Centered() && x <= 80.0f && y <= 64.0f;
    Drawing::Scope scope(topLeft ? Anchor::TopLeft : Drawing::anchor);
    return printHook.call<int>(text, lines, x, y);
}
template<uintptr_t Reference, Anchor Mode, class Signature=void()>
void Phase() { console::portable::StoryDrawPhase<Drawing,Reference,Mode,Signature>::Install(Address<Reference>()); }
std::array<SafetyMipsMid,6> boundaries;
SafetyMipsMid buttonGlyphHook;
void ButtonGlyph(SafetyMipsContext& regs) {
    const uintptr_t address = uintptr_t(regs.v0);
    if (address < 0x08000000u || address > 0x0DD00000u - sizeof(console::Rect) || (address & 3)) return;
    auto* rect = reinterpret_cast<console::Rect*>(address);
    // Limit narrow-screen enlargement to leave room for adjacent letters.
    const float scale = std::min((480.0f / 272.0f) / Drawing::settings.aspect, 1.15f);
    const float width = rect->right - rect->left;
    const float adjustedWidth = width * scale;
    if (adjustedWidth > width) rect->left -= (adjustedWidth - width) * 0.5f;
    rect->right = rect->left + adjustedWidth;
}
void QueuedText(SafetyMipsContext& regs) {
    // The complete 60-byte font record still lives in a0 here. Correct it once
    // before the native renderer can flush; do not transform its glyphs again.
    auto* record=reinterpret_cast<float*>(uintptr_t(regs.a0));
    // The clock and the zone/vehicle name share one CHud section; text in the
    // lower half of a right-anchored section keeps to the bottom edge.
    Drawing::Scope scope(Drawing::anchor==Anchor::TopRight && record[2]>136.0f ? Anchor::BottomRight : Drawing::anchor);
    auto transform = Centered() ? Drawing::Contained(false) :
        Drawing::TransformFor(false, record[1], record[2]);
    record[1]=transform.x(record[1]); record[2]=transform.y(record[2]);
    record[3]*=transform.scaleX; record[4]*=transform.scaleY;
    record[6]*=transform.scaleX;
    record[7]*=transform.scaleY/transform.scaleX;
    record[8]=transform.x(record[8]); record[9]=transform.y(record[9]);
}
// Frontend artwork (menu backgrounds) draws a full-screen textured rectangle
// through the untextured vertex path; contain it and fill the sides.
SafetyMipsInline menuSprite, frontendHook;
void Frontend(uintptr_t menu) {
    Drawing::Scope scope(Anchor::Center);
    frontendHook.call<void>(menu);
}
void MenuSprite(void* texture, const void* color, float x, float y, float width, float height) {
    Drawing::Scope anchorScope(Anchor::Center);
    // A paused frontend can resize without the gameplay camera callback.
    if (autoAspect) Drawing::settings.aspect = console::portable::Aspect();
    Drawing::Background(console::Rect{x, y + height, x + width, y});
    Drawing::TextureScope scope(true);
    menuSprite.call<void>(texture, color, x, y, width, height);
}
// CHud draws the weapon icon (and the centred aiming dots) with the
// translucent sprite renderer that coronas and particles also use. Correct it
// only while CHud runs; elsewhere it draws world-projected sprites.
SafetyMipsInline hudHook, spriteHook;
int Hud() {
    // Its first section draws the crosshairs and scopes.
    Drawing::Scope scope(Anchor::Aim);
    inHud = true;
    const int result = hudHook.call<int>();
    inHud = false;
    return result;
}
uint64_t TranslucentSprite(uint8_t red, uint8_t green, uint8_t blue, int16_t intensity, uint8_t alpha,
                           float x, float y, float z, float halfWidth, float halfHeight, float recipZ) {
    if (inHud) {
        const auto transform = Drawing::TransformFor(true, x, y);
        x = transform.x(x); y = transform.y(y);
        halfWidth *= transform.scaleX; halfHeight *= transform.scaleY;
    }
    return spriteHook.call<uint64_t>(red, green, blue, intensity, alpha, x, y, z, halfWidth, halfHeight, recipZ);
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
    const uintptr_t offset = regs.ra - Address<0x8869754>();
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
    if (regs.ra != Address<0x8837180>() + 8 && regs.ra != Address<0x899C1B0>() + 8)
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
    menu_font::Initialize();
    Drawing::Install({Address<0x8AD4114>(),Address<0x8AD43D4>(),Address<0x8AD45B4>(),Address<0x8AD42A4>(),Address<0x8AD3C34>(),Address<0x8AD3D10>(),
        Address<0x8AD3ABC>(),Address<0x8AD3BE4>(),Address<0x8AD3B10>(),Address<0x8AD3DD0>(),Address<0x8E4C460>(),Address<0x8B56ACC>(),Address<0x8B56AD0>(),Address<0x8B56C7C>()});
    Drawing::anchor=Anchor::None;
    if (menu_frontend::profile.initialize({pattern.text_addr,
        reinterpret_cast<const uint8_t*>(pattern.text_addr), pattern.text_size, console::portable::gameGP}))
        frontendHook=safetymips::create_inline(menu_frontend::profile.get<0x08ADF724>(),Frontend);
    else {
        Drawing::anchor=Anchor::Center;
        logger.Write("Frontend correction unavailable: unsupported drawing code.\n");
        console::portable::PatchRejected(PSP_HOOK_UNSUPPORTED_INSTRUCTION);
    }
    Phase<0x89c2b60,Anchor::Center,void()>();
    hudHook=safetymips::create_inline(Address<0x8988940>(),Hud);
    spriteHook=safetymips::create_inline(Address<0x8A26024>(),TranslucentSprite);
    screenCoorsHook=safetymips::create_inline(Address<0x8A25970>(),ScreenCoors);
    rotateSpriteHook=safetymips::create_mid<&RotateSprite>(Address<0x8A27A60>());
    lockOnTriangleHook=safetymips::create_mid<&LockOnTriangle>(Address<0x8A269CC>());
    lockOnSpriteHook=safetymips::create_mid<&LockOnSprite>(Address<0x8A263E4>());
    injector::MakeCALL(Address<0x8869754>(),MarkerScreenCoors);
    // The width is a text size or a distance here.
    injector::MakeCALL(Address<0x8A85BD0>(),SquareScreenCoors); // Pickup labels
    injector::MakeCALL(Address<0x8852368>(),SquareScreenCoors); // Laser dot
    injector::MakeCALL(Address<0x896D644>(),SquareScreenCoors); // Multiplayer name tags
    Phase<0x898e624,Anchor::Center,void()>();
    Phase<0x89870bc,Anchor::TopRight,int(int16_t)>();
    Phase<0x8987568,Anchor::TopRight,int(int16_t)>();
    Phase<0x8987B94,Anchor::TopRight,void()>(); // Money, drawn before the first section boundary
    Phase<0x8a5619c,Anchor::None,void()>();
    Phase<0x8A86330,Anchor::World,void()>(); // Projected pickup labels
    // Native CHud is one function on LCS; these are its section boundaries.
    boundaries[0]=safetymips::create_mid(Address<0x8989940>(),[](SafetyMipsContext&){Drawing::anchor=Anchor::TopRight;});
    boundaries[1]=safetymips::create_mid(Address<0x898ABDC>(),[](SafetyMipsContext&){Drawing::anchor=Anchor::TopRight;}); // Clock, zone/vehicle name
    boundaries[2]=safetymips::create_mid(Address<0x898B9A4>(),[](SafetyMipsContext&){Drawing::anchor=Anchor::TopRight;});
    boundaries[3]=safetymips::create_mid(Address<0x898C20C>(),[](SafetyMipsContext&){Drawing::anchor=Anchor::Radar;});
    boundaries[4]=safetymips::create_mid(Address<0x898C398>(),[](SafetyMipsContext&){Drawing::anchor=Anchor::Center;});
    if (menu_font::available && text_spacing::profile.initialize({pattern.text_addr,
        reinterpret_cast<const uint8_t*>(pattern.text_addr), pattern.text_size, console::portable::gameGP}))
    {
        // Keep fractional advances after scaling. Native pixel rounding would
        // otherwise accumulate a different error for every character width.
        const auto advance = text_spacing::profile.get<0x08A565D0>();
        injector::MakeNOP(advance + 0x2C);
        injector::MakeNOP(advance + 0x30);
        // The complete print call includes its background and every queued
        // line; they must share the same top-left transform.
        printHook = safetymips::create_inline(menu_font::profile.get<0x08A56AD4>(), PrintText);
        boundaries[5]=safetymips::create_mid<&QueuedText>(Address<0x8A569A0>());
    }
    else
    {
        logger.Write("Text correction disabled: unsupported glyph advance code.\n");
        console::portable::PatchRejected(PSP_HOOK_UNSUPPORTED_INSTRUCTION);
    }
    if (button_glyph::profile.initialize({pattern.text_addr,
        reinterpret_cast<const uint8_t*>(pattern.text_addr), pattern.text_size, console::portable::gameGP}))
        buttonGlyphHook=safetymips::create_mid<&ButtonGlyph>(button_glyph::profile.get<0x08A55F88>());
    else
    {
        logger.Write("Button glyph correction unavailable: unsupported font code.\n");
        console::portable::PatchRejected(PSP_HOOK_UNSUPPORTED_INSTRUCTION);
    }
    menuSprite=safetymips::create_inline(Address<0x8AD39E0>(),MenuSprite);
}
}
