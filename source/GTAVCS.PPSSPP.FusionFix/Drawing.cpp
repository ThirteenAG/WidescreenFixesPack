#include "Game.hpp"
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

// World sprites: CSprite::CalcScreenCoors gives a width for the original 480x272 display.
SafetyMipsInline screenCoorsHook;
SafetyMipsMid rotateSpriteHook;
float SpriteRatio() { return (480.0f / 272.0f) / Drawing::settings.aspect; }
int NativeScreenCoors(const float* position, float* screen, float* width, float* height, uint8_t farClip)
{
    return screenCoorsHook.call<int>(position, screen, width, height, farClip);
}
int ScreenCoors(const float* position, float* screen, float* width, float* height, uint8_t farClip)
{
    const int visible = NativeScreenCoors(position, screen, width, height, farClip);
    if (visible)
    {
        *width *= SpriteRatio();
    }
    return visible;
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
void InstallDrawing() {
    Drawing::Install({Address<0x8AF47C0>(),Address<0x8AF4B70>(),Address<0x8AF4EE4>(),Address<0x8AF49B4>(),Address<0x8AF4D64>(),Address<0x8AF4E54>(),
        Address<0x8AF4650>(),Address<0x8AF4770>(),Address<0x8AF46A4>(),Address<0x8AF5130>(),Address<0x8BDDFB0>(),Address<0x8BAFB38>(),Address<0x8BAFB3C>(),Address<0x8BB01B8>(),Address<0x8974960>(),
        Address<0x8861824>(),Address<0x8AA8C8C>(),Address<0x8AF51FC>()});
    Drawing::anchor=Anchor::None;
    imageHook=safetymips::create_inline(Address<0x8904384>(),DrawImage);
    focusedImageHook=safetymips::create_inline(Address<0x890441C>(),DrawFocusedImage);
    screenCoorsHook=safetymips::create_inline(Address<0x8AA82D4>(),ScreenCoors);
    rotateSpriteHook=safetymips::create_mid<&RotateSprite>(Address<0x8AAA530>());
    // The lock-on marker is corrected where it is drawn.
    injector::MakeCALL(Address<0x8A185C8>(),NativeScreenCoors);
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
}
}
