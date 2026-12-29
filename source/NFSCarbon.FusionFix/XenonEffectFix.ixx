module;

#include <stdafx.h>
#include <d3d9.h>

export module XenonEffectFix;

import ComVars;

injector::hook_back<void(__fastcall*)(void*, void*, void*)> hb_sub_723380;
void __fastcall sub_723380(void* _this, void* edx, void* a2)
{
    hb_sub_723380.fun(_this, edx, a2);
    Direct3DDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
}

namespace
{
    void** CarShader;
    void** CarNormalMap;
    int** RenderTarget;
    int (__thiscall* DrawMesh)(void*, int, int, int, uint32_t*);

    int __fastcall DrawCarMesh(void* effect, void*, int vertices, int first, int triangles, uint32_t* flags)
    {
        if ((effect != *CarShader && effect != *CarNormalMap) || nGameState != GameStateRacing ||
            !*RenderTarget || (*RenderTarget)[1] != 1 || (*flags & 0x200000))
            return DrawMesh(effect, vertices, first, triangles, flags);

        // The world stores its bloom mask in alpha. Opaque cars cover that mask as well as RGB.
        auto device = Direct3DDevice.get();
        DWORD mask{}, blend{}, depth{};
        if (FAILED(device->GetRenderState(D3DRS_COLORWRITEENABLE, &mask)) || mask != 7 ||
            FAILED(device->GetRenderState(D3DRS_ALPHABLENDENABLE, &blend)) || blend ||
            FAILED(device->GetRenderState(D3DRS_ZWRITEENABLE, &depth)) || !depth)
            return DrawMesh(effect, vertices, first, triangles, flags);

        // Car shaders also output material alpha, which must not become bloom on the wheels or trim.
        constexpr struct State
        {
            D3DRENDERSTATETYPE key;
            DWORD value;
        } states[] = {
            { D3DRS_COLORWRITEENABLE, 7 | D3DCOLORWRITEENABLE_ALPHA },
            { D3DRS_ALPHABLENDENABLE, TRUE },
            { D3DRS_BLENDOP, D3DBLENDOP_ADD },
            { D3DRS_BLENDOPALPHA, D3DBLENDOP_ADD },
            { D3DRS_SRCBLEND, D3DBLEND_ONE },
            { D3DRS_DESTBLEND, D3DBLEND_ZERO },
            { D3DRS_SRCBLENDALPHA, D3DBLEND_ZERO },
            { D3DRS_DESTBLENDALPHA, D3DBLEND_ZERO },
            { D3DRS_SEPARATEALPHABLENDENABLE, TRUE }
        };
        // Reuse the two states checked above. Only change and restore differing values.
        DWORD saved[std::size(states)]{ mask, blend };
        size_t changed = 0;
        for (size_t i = 0; i < std::size(states); ++i)
        {
            if (i >= 2 && FAILED(device->GetRenderState(states[i].key, &saved[i])))
                return DrawMesh(effect, vertices, first, triangles, flags);
        }
        for (auto state : states)
        {
            if (saved[changed] != state.value && FAILED(device->SetRenderState(state.key, state.value)))
                break;
            ++changed;
        }
        bool ready = changed == std::size(states);
        auto result = ready ? DrawMesh(effect, vertices, first, triangles, flags) : 0;
        while (changed)
        {
            --changed;
            if (saved[changed] != states[changed].value)
                device->SetRenderState(states[changed].key, saved[changed]);
        }
        return ready ? result : DrawMesh(effect, vertices, first, triangles, flags);
    }
}

class XenonEffectFix
{
public:
    XenonEffectFix()
    {
        WFP::onInitEventAsync() += []()
        {
            auto shaders = hook::pattern("56 8B 74 24 08 56 E8 ? ? ? ? 8B 0D ? ? ? ? 56 E8 ? ? ? ? 8B 0D ? ? ? ? 56 E8 ? ? ? ? 8B 0D ? ? ? ? 56 E8");
            CarShader = *shaders.get_first<void**>(25);
            CarNormalMap = *shaders.get_first<void**>(37);
            RenderTarget = *hook::pattern("A1 ? ? ? ? 8B 70 04 8B 45 0C 8B 08 8B 50 04 89 4C 24 20").get_first<int**>(1);
            auto mesh = hook::pattern("8B 4F 64 8B 57 78 56 50 51 8B 4E 2C 52 E8").count(2);
            DrawMesh = reinterpret_cast<decltype(DrawMesh)>(injector::GetBranchDestination(mesh.get(0).get<void>(13)).as_int());
            for (size_t i = 0; i < 2; ++i)
                injector::MakeCALL(mesh.get(i).get<void>(13), DrawCarMesh, true);

            // The alpha blending of sparks and contrails
            auto pattern = hook::pattern("E8 ? ? ? ? 8B CE E8 ? ? ? ? 8B 5B");
            hb_sub_723380.fun = injector::MakeCALL(pattern.get_first(), sub_723380, true).get();

        };
    }
} XenonEffectFix;
