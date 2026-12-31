module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>
#include <atomic>
#include <unordered_set>

export module Frontend;

import ComVars;
import Hud;


namespace FE
{
    namespace Object
    {
        void  (__cdecl* SetCenter)(void* FEObject, float X, float Y) = nullptr;
        void  (__cdecl* GetCenter)(void* FEObject, float* X, float* Y) = nullptr;
        void* (__cdecl* FindObject)(const char* pkg_name, int obj_hash) = nullptr;
    }
}

namespace cFEng
{
    std::optional<float> fHudAspectRatioConstraint;
    float fWidescreenHudOffset = 120.0f;

    void updateWidescreenOffset()
    {
        auto Height = static_cast<float>(ResY);
        auto Width = Height * ScreenAspectRatio();

        cFEng::fWidescreenHudOffset = -CalculateWidescreenOffset(static_cast<float>(Width), static_cast<float>(Height), 640.0f, 480.0f);
        if (cFEng::fHudAspectRatioConstraint.has_value() && std::isfinite(*cFEng::fHudAspectRatioConstraint))
        {
            float value = cFEng::fHudAspectRatioConstraint.value();
            value = std::min(std::clamp(value, 4.0f / 3.0f, 32.0f / 9.0f), static_cast<float>(Width) / static_cast<float>(Height));
            cFEng::fWidescreenHudOffset = -CalculateWidescreenOffset(static_cast<float>(Height) * value, static_cast<float>(Height), 640.0f, 480.0f);
        }
    };

    NFSPSHud::Positions HudPositions;
    std::unordered_set<std::string> HudPackages;
    std::atomic_bool HudAspectRatioPending = false;
    static void* s_currentLeftGroup = nullptr;
    static void* s_currentRightGroup = nullptr;
    SafetyHookInline shDestroyGroup;

    // The dimmed backdrop behind the dialogs and many menu screens: layers 1200 wide in the center of their group and a
    // darker one (887 wide) that runs off the right side. Some screens have another full-width layer outside the group.
    struct Backdrop
    {
        FEMinNode* package;

        struct Layer
        {
            FEObject* object;
            bool dark;
            float width, x, written;    // width and x as the game has them
        };
        std::vector<FEObject*> groups;  // its group and the ones around it
        std::vector<Layer> layers;
    };
    std::vector<Backdrop> Backdrops;
    bool SearchBackdrops = false;

    float& PositionX(FEObject* object)
    {
        return *reinterpret_cast<float*>(object->pData + 28);
    }

    float& SizeX(FEObject* object)
    {
        return *reinterpret_cast<float*>(object->pData + 56);
    }

    void FindBackdrop(FEMinNode* package)
    {
        constexpr uint32_t Group = 0xFCEC9630, Dark = 0xF019AE2C;
        constexpr float Width = 1200.0f;
        Backdrop backdrop{ package };
        std::vector<FEObject*> parents;
        auto visit = [&](auto& self, FEMinNode* node) -> void
        {
            for (; node; node = node->next)
            {
                auto object = static_cast<FEObject*>(node);
                if (!object->pData)
                    continue;
                if (object->Type == FE_Group)
                {
                    parents.push_back(object);
                    if (object->NameHash == Group)
                        backdrop.groups = parents;
                    self(self, reinterpret_cast<FEMinList*>(object + 1)->head);
                    parents.pop_back();
                }
                else if (object->Type == FE_Image || object->Type == FE_ColoredImage)
                {
                    bool dark = object->NameHash == Dark;
                    if (dark || SizeX(object) == Width)
                        backdrop.layers.push_back({ object, dark, SizeX(object), PositionX(object), PositionX(object) });
                }
            }
        };
        visit(visit, reinterpret_cast<FEMinList*>(reinterpret_cast<uint8_t*>(package) + 0x44)->head);
        // The loading screens and the race match-up have theirs in the center of the screen and black sides
        auto dark = std::ranges::find(backdrop.layers, true, &Backdrop::Layer::dark);
        if (!backdrop.groups.empty() && dark != backdrop.layers.end() && *reinterpret_cast<float*>(dark->object->pData + 32) != 0.0f)
            Backdrops.push_back(std::move(backdrop));
    }

    // The backdrops are made for 16:9. On wider screens they grow to the screen's edges, the darker layer keeps its left edge.
    void UpdateBackdrops()
    {
        if (!mInstance || !*mInstance || !*static_cast<void**>(*mInstance))
            return;
        // The screens are only searched when one was opened or closed. DestroyGroup drops the backdrops that are gone.
        static std::vector<std::pair<FEMinNode*, FEMinNode*>> previous, packages;
        packages.clear();
        for (auto package = reinterpret_cast<FEMinList*>(*static_cast<uint8_t**>(*mInstance) + 0xD8)->head; package; package = package->next)
            packages.emplace_back(package, reinterpret_cast<FEMinList*>(reinterpret_cast<uint8_t*>(package) + 0x44)->head);
        if (packages != previous || std::exchange(SearchBackdrops, false))
        {
            for (auto& package : packages)
            {
                if (!std::ranges::contains(Backdrops, package.first, &Backdrop::package))
                    FindBackdrop(package.first);
            }
            previous = packages;
        }

        for (auto& backdrop : Backdrops)
        {
            float group = 0.0f;
            for (auto object : backdrop.groups)
                group += PositionX(object);
            group = std::clamp(group, -120.0f, 120.0f);     // further out it's on its way in
            float halfScreen = 240.0f * ScreenAspectRatio() + 40.0f;
            for (auto& layer : backdrop.layers)
            {
                auto& x = PositionX(layer.object);
                auto& size = SizeX(layer.object);
                if (x != layer.written)
                    layer.x = x;
                float width = std::max(layer.width, 2.0f * (halfScreen + std::abs(group)));
                layer.written = layer.x;
                if (layer.dark)
                {
                    float left = layer.x - layer.width / 2.0f;
                    width = std::max(layer.width, halfScreen - group - left);
                    layer.written = left + width / 2.0f;
                }
                if (x != layer.written || size != width)
                {
                    x = layer.written;
                    size = width;
                    layer.object->Flags |= 0x400000;
                }
            }
        }
    }

    // Panels wait just right of a 16:9 screen until they're shown, so their edge showed on wider ones. They wait further
    // out there. The way in grows with it: a panel ends up at its own place and still slides without a jump.
    void UpdateParkedPanels()
    {
        if (!FE::Object::FindObject || !mInstance || !*mInstance || !*static_cast<void**>(*mInstance))
            return;
        struct Panel
        {
            const char* package;
            uint32_t hash;
            float shown, parked;    // x of its group
            float edge;             // half width of the screen up to which it's out of view, in units of 480 a screen height
            float game, written;
        };
        constexpr float None = std::numeric_limits<float>::quiet_NaN();
        // The value list and the slider row of the options pages
        constexpr uint32_t Values = 0xDF4DFD48u, Slider = 0x4322CEB6u;
        static Panel panels[] =
        {
            { "FeMainMenu.fng", Values, 285.0f, 1145.0f, 680.0f, None, None },
            { "FeMainMenu.fng", Slider, 447.0f, 1307.0f, 680.0f, None, None },
            { "FePauseMain.fng", Values, 285.0f, 1145.0f, 680.0f, None, None },
            { "FePauseMain.fng", Slider, 447.0f, 1307.0f, 680.0f, None, None },
            { "FEHubOnline.fng", Values, 285.0f, 1145.0f, 680.0f, None, None },
            { "FEHubOnline.fng", Slider, 447.0f, 1307.0f, 680.0f, None, None },
            { "FePhotoMode.fng", 0x42B0F63Fu, 0.0f, 341.0f, 530.0f, None, None },           // controls of the showcase
            { "FECustomizePart_LIST.fng", 0x4A2D53E9u, 108.0f, 689.0f, 830.0f, None, None },
        };
        for (auto& panel : panels)
        {
            auto object = static_cast<FEObject*>(FE::Object::FindObject(panel.package, panel.hash));
            if (!object || !object->pData)
                continue;
            auto& x = *reinterpret_cast<float*>(object->pData + 28);    // position
            if (x != panel.written)
                panel.game = x;
            float extra = std::max(0.0f, 240.0f * ScreenAspectRatio() - panel.edge);
            float target = panel.game + extra * std::max(0.0f, (panel.game - panel.shown) / (panel.parked - panel.shown));
            if (x != target)
            {
                x = target;
                object->Flags |= 0x400000;
            }
            panel.written = target;
        }
    }

    int __fastcall DestroyGroup(void* object, void*)
    {
        HudPositions.Retire(object);
        std::erase_if(Backdrops, [&](auto& backdrop) { return std::ranges::contains(backdrop.groups, static_cast<FEObject*>(object)); });
        SearchBackdrops = true;
        if (s_currentLeftGroup == object)
            s_currentLeftGroup = nullptr;
        if (s_currentRightGroup == object)
            s_currentRightGroup = nullptr;
        return shDestroyGroup.unsafe_thiscall<int>(object);
    }

    void ApplyHudGroup(FEObject* object, bool right)
    {
        HudPositions.Apply(object, { object->pData, object->GUID }, right, fWidescreenHudOffset,
            [](void* group, float& x, float& y)
            {
                FE::Object::GetCenter(group, &x, &y);
                return true;
            }, [](void* group, float x, float y)
            {
                FE::Object::SetCenter(group, x, y);
            });
    }

    bool ApplyHudPackage(const char* packageName)
    {
        if (!packageName || !*packageName)
            return false;
        bool found = false;
        for (bool right : { false, true })
        {
            auto object = static_cast<FEObject*>(FE::Object::FindObject(packageName, right ? 0x5D0101F1 : 0x1603009E));
            if (!object || object->Type != FE_Group || !object->pData)
                continue;
            found = true;
            auto& current = right ? s_currentRightGroup : s_currentLeftGroup;
            current = object;
            ApplyHudGroup(object, right);
        }
        return found;
    }

    void ServiceHud()
    {
        UpdateBackdrops();
        UpdateParkedPanels();
        bool changed = HudAspectRatioPending.exchange(false);
        if (changed)
            fHudAspectRatioConstraint = ParseWidescreenHudOffset(FixSettings().String("MAIN.HudAspectRatioConstraint"));
        auto previous = fWidescreenHudOffset;
        updateWidescreenOffset();
        if (!changed && previous == fWidescreenHudOffset)
        {
            // The shown HUD groups stay where the fix put them when the game's scripts move them
            for (bool right : { false, true })
            {
                if (auto group = static_cast<FEObject*>(right ? s_currentRightGroup : s_currentLeftGroup); group && group->pData)
                    ApplyHudGroup(group, right);
            }
            return;
        }
        for (auto package = HudPackages.begin(); package != HudPackages.end();)
        {
            if (ApplyHudPackage(package->c_str()))
                ++package;
            else
                package = HudPackages.erase(package);
        }
    }

    SafetyHookInline shHudFrame;
    void __cdecl HudFrame()
    {
        shHudFrame.unsafe_ccall();
        ServiceHud();
    }

    injector::hook_back<void(__fastcall*)(void*, void*, int, char const*, int)> hbQueuePackageMessage;
    void __fastcall QueuePackageMessage(void* instance, void* edx, int messageHash, const char* packageName, int argument)
    {
        hbQueuePackageMessage.fun(instance, edx, messageHash, packageName, argument);
        updateWidescreenOffset();
        if (ApplyHudPackage(packageName))
            HudPackages.emplace(packageName);
    }

}

class Frontend
{
public:
    Frontend()
    {
        WFP::onInitEvent() += []()
        {
            cFEng::fHudAspectRatioConstraint = ParseWidescreenHudOffset(FixSettings().String("MAIN.HudAspectRatioConstraint"));

            // A settings callback can run on the live-link thread; native HUD work stays on the game thread.
            FixSettings().OnChange("MAIN.HudAspectRatioConstraint", []()
            {
                cFEng::HudAspectRatioPending = true;
            });

            auto destroyGroup = hook::pattern("6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 51 56 A1 ? ? ? ? 33 C4 50 8D 44 24 0C 64 A3 00 00 00 00 8B F1 89 74 24 08 8D 4E 5C C7 44 24 14 00 00 00 00 C7 01 ? ? ? ? E8 ? ? ? ? 8B CE");
            auto hudFrame = hook::pattern("83 EC 0C 56 8B 35 ? ? ? ? 8D 44 24 08 50 FF 15 ? ? ? ? 8B 44 24 08 8B 54 24 0C 8B 0D ? ? ? ? E8 ? ? ? ? 50 56 E8 ? ? ? ? D9 1D ? ? ? ? 8B 0D ? ? ? ? 83 C4 08 83 F9 01");
            auto setCenter = hook::pattern("E8 ? ? ? ? 83 C4 ? 5E C2 ? ? 8B 51");
            auto getCenter = hook::pattern("E8 ? ? ? ? ? ? ? ? 83 C4 ? ? ? ? ? ? ? ? ? ? ? ? 56 E8 ? ? ? ? 83 C4 ? 5E C2");
            auto findObject = hook::pattern("E8 ? ? ? ? 83 C4 ? 50 57 68 ? ? ? ? 8B CD E8 ? ? ? ? ? ? 8B 50");
            auto queue = hook::pattern("E8 ? ? ? ? 5E 59 C3 8B 96");
            auto hudMessage = hook::pattern("52 68 ? ? ? ? E8 ? ? ? ? 5E 59");
            FE::Object::SetCenter = reinterpret_cast<decltype(FE::Object::SetCenter)>(injector::GetBranchDestination(setCenter.get_first()).as_int());
            FE::Object::GetCenter = reinterpret_cast<decltype(FE::Object::GetCenter)>(injector::GetBranchDestination(getCenter.get_first()).as_int());
            FE::Object::FindObject = reinterpret_cast<decltype(FE::Object::FindObject)>(injector::GetBranchDestination(findObject.get_first()).as_int());
            cFEng::shDestroyGroup = safetyhook::create_inline(destroyGroup.get_first(), cFEng::DestroyGroup);
            cFEng::shHudFrame = safetyhook::create_inline(hudFrame.get_first(), cFEng::HudFrame);
            cFEng::mInstance.SetAddress(*queue.get_first<void**>(-9));
            cFEng::hbQueuePackageMessage.fun = injector::MakeCALL(queue.get_first(), cFEng::QueuePackageMessage, true).get();
            injector::MakeCALL(hudMessage.get_first(6), cFEng::QueuePackageMessage, true);
        };
    }
} Frontend;
