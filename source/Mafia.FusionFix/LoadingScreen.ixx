module;

#include <stdafx.h>
#include <span>
#include <string>

export module LoadingScreen;

import ComVars;

// The loading screen is a menu page, 4:3 and made for the game's own pictures, which are square. The picture is as high as
// the page and on its right. A skyline with the logo and the progress bar covers the rest and the picture's left edge.
// A picture of another shape keeps the proportions of its image, and the page becomes as wide as it needs.
namespace LoadingScreen
{
    enum Id : uint32_t { Window = 1, Background = 99, Picture = 101, MissionName = 200, SavedGame = 400, SavedGameDate = 401 };
    struct Point
    {
        float x, y;
    };
    // The page's list of controls, and a control's place in the page, size and place on the screen
    struct Layout
    {
        size_t controls, place, size, screen;
        // Only the window has a place on the screen
        bool windowOnly;
    } layout;
    SafetyHookMid pictureHook;
    int(__stdcall* GetImageInfo)(void* graph, const char* file, uint16_t* width, uint16_t* height, uint8_t* bits, char flags, int* handle);

    // The proportions of the image in its file. The engine enlarges the texture to powers of two.
    float Aspect(const std::string& name)
    {
        const auto file = name.contains('\\') ? name : "maps\\" + name;
        uint16_t width = 0, height = 0;
        uint8_t bits = 0;
        // Fails without the file, and the game shows no picture then
        if (GetImageInfo(nullptr, file.c_str(), &width, &height, &bits, 0, nullptr) < 0 || !width || !height)
            return 1.0f;
        return static_cast<float>(width) / height;
    }

    void Arrange(uintptr_t page, float aspect)
    {
        const std::span controls(Field<uintptr_t*>(page, layout.controls), Field<uintptr_t*>(page, layout.controls + sizeof(uintptr_t)));
        const auto id = [](uintptr_t control) { return Field<uint32_t>(control, 4); };
        const auto place = [](uintptr_t control) -> Point& { return Field<Point>(control, layout.place); };
        const auto size = [](uintptr_t control) -> Point& { return Field<Point>(control, layout.size); };
        const auto window = *std::ranges::find(controls, Window, id), picture = *std::ranges::find(controls, Picture, id);

        // A picture up to 4:3 is beside the skyline as the game's own ones are. A wider one reaches under it.
        const float pageWidth = size(window).x, pageHeight = size(picture).y, width = pageHeight * aspect;
        const float newWidth = std::max(width, std::min(width, pageWidth) + place(picture).x);
        const float fit = std::min(1.0f, Screen.fWidth / newWidth);
        const Point corner{ (Screen.fWidth - newWidth * fit) * 0.5f, (Screen.fHeight - pageHeight * fit) * 0.5f };
        for (const auto control : controls)
        {
            switch (id(control))
            {
                case Window:
                case Background:
                    size(control).x = newWidth;
                    break;
                case Picture:
                    place(control).x = newWidth - width;
                    size(control).x = width;
                    break;
                case MissionName:
                case SavedGame:
                case SavedGameDate:
                    place(control).x += newWidth - pageWidth;
                    break;
            }
            place(control) = control == window ? corner : Point{ place(control).x * fit, place(control).y * fit };
            size(control) = { size(control).x * fit, size(control).y * fit };
            if (control == window)
                Field<Point>(control, layout.screen) = corner;
            else if (!layout.windowOnly)
                Field<Point>(control, layout.screen) = { corner.x + place(control).x, corner.y + place(control).y };
        }
    }
}

export void InitLoadingScreen()
{
    using namespace LoadingScreen;
    auto imageInfo = hook::module_pattern(GetLS3DF(), "8A 44 24 18 83 EC 3C A8 01 53 56 57 0F 85");
    GetImageInfo = reinterpret_cast<decltype(GetImageInfo)>(imageInfo.get_first());

    // After the page got the picture of the mission, whose entry of load.def is in edi
    auto current = hook::pattern("8D 47 20 50 6A 65 E8 ? ? ? ? 8B 7F 40 85 FF");
    uintptr_t arranged;
    if (!current.empty()) // 1.1/1.2 menu layout
    {
        arranged = reinterpret_cast<uintptr_t>(current.get_first(11));
        layout = { 0x14, 0x24, 0x1C, 0x14, false };
    }
    else // 1.0 menu layout
    {
        arranged = reinterpret_cast<uintptr_t>(hook::get_pattern("52 8B CE 6A 65 E8 ? ? ? ? 8B 7F 40 85 FF", 10));
        layout = { 0x20, 0x10, 0x18, 0x38, true };
    }
    pictureHook = safetyhook::create_mid(arranged, [](SafetyHookContext& regs)
    {
        constexpr size_t name = 32;
        const float aspect = Aspect(&Field<char>(regs.edi, name));
        if (aspect != 1.0f)
            Arrange(regs.esi, aspect);
    });
}
