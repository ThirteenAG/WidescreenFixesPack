#pragma once

namespace WaterReflections
{
    using Address = uintptr_t;
    using Context = SafetyHookContext;

    template<typename T = Address>
    T& Field(Address base, size_t offset = 0)
    {
        return *reinterpret_cast<T*>(base + offset);
    }

    template<typename Result, typename... Args>
    Result Call(Address object, size_t offset, Args... args)
    {
        auto method = Field<Result(__thiscall*)(Address, Args...)>(Field(object), offset);
        return method(object, args...);
    }

    struct Output
    {
        unsigned index, pass;
        Address commands;
    };

    struct Module
    {
        unsigned count;
        Output* outputs;
    };

    struct Pass
    {
        const char* name;
        unsigned count;
        Address* commands;
        uint8_t pad0C[8];
        Address color;
        uint8_t pad18[12];
        Address shaderState;
        uint8_t pad28[56];
        Address depth;
        uint8_t pad64[12];
    };
    static_assert(sizeof(Pass) == 112);

    constexpr size_t Planar = 0x1200;
    constexpr size_t PlaneHeight = 86884;
    constexpr size_t ColorTarget = 35632;
    constexpr unsigned PlanarPass = 5;
    constexpr uint8_t PlanarList = 0x20;

    // One extra view for the main camera. Keep its description alive through the draw jobs.
    alignas(16) uint8_t view[87520];
    const auto mirror = reinterpret_cast<Address>(view);
    Address root, shaderState, originalState;
    unsigned viewIndex, commandCount;
    Address commands[128], prepared[64];
    uint8_t savedTransform[64];
    Address preparePlanar, buildState, renderPlanar;
    constexpr float NoPlane = std::numeric_limits<float>::quiet_NaN();
    std::atomic<float> surfaceHeight{ NoPlane };

    std::atomic<bool> enabled;
    std::array<SafetyHookMid, 10> viewHooks;

    struct TargetDesc
    {
        uint32_t flags, width, height;
        uint8_t rest[96];
    };
    TargetDesc desc;
    Address device, allocator, target;
    unsigned outputHeight;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> texture;

    Microsoft::WRL::ComPtr<ID3D11CommandList> filterPass;

    SafetyHookInline drawHook;
    SafetyHookMid bindHook;
    int slot = -1;
    Microsoft::WRL::ComPtr<ID3D11Buffer> pending, sample;

    void ReleaseTarget()
    {
        filterPass.Reset();
        texture.Reset();
        if (target)
            Call<void>(std::exchange(target, 0), 8);
    }

    void Reset(Context&)
    {
        ReleaseTarget();
        slot = -1;
        pending.Reset();
        sample.Reset();
        shader.Reset();
        context.Reset();
        device = root = 0;
        surfaceHeight = NoPlane;
    }

    void RememberTarget(Context& regs)
    {
        // Keep the renderer's format, depth buffer and allocation policy.
        desc = *Field<TargetDesc*>(regs.esp);
        allocator = regs.eax;
        device = regs.ecx;
    }

    bool EnsureTarget()
    {
        if (!device || !context || !outputHeight)
            return false;
        const unsigned height = (outputHeight + 127) & ~127u;
        const unsigned width = (height * 8 / 9 + 63) & ~63u;
        if (target && (desc.height != height / 2 || desc.width != width))
            ReleaseTarget();
        if (!target)
        {
            desc.height = height / 2;
            desc.width = width;
            target = Call<Address>(device, 152, allocator, &desc);
            if (target)
                Call<void>(target, 4);
        }
        return target != 0;
    }

    uint32_t Dimensions()
    {
        return desc.width | (desc.height << 16);
    }

    void AddMesh(Context& regs, Address draw, bool proxy)
    {
        const auto item = Field(regs.esp);
        auto& lists = Field<uint8_t>(item, 22);
        const bool main = proxy && lists == 7;
        if (!main && (!(lists & PlanarList) || Field(draw, 4) != mirror + Planar))
            return;

        const auto layout = Field(Field(item), 16);
        const auto name = Field<const char*>(layout, 88);
        if (!name)
            return;
        // The rigid asset has one material, river_Chicago. Its local water plane is Y = 0.
        const bool river = std::strcmp(name, "_c4/worldobjects/_objects/lots/chicago/lot_chicagoriver_a_mesh") == 0;
        if (main)
        {
            if (river)
                surfaceHeight = Field<float>(Field(item, 24), 52);
            return;
        }
        constexpr char Objects[] = "_c4/worldobjects/_objects/";
        if (!river && !(Field(layout, 4) & 8) && !std::strncmp(name, Objects, sizeof(Objects) - 1))
            lists = 1;
    }

    void Prepare(Context& regs)
    {
        const auto renderer = Field(regs.esp, 20);
        if (regs.ebx == mirror)
        {
            std::memcpy(reinterpret_cast<void*>(renderer + 35648), savedTransform, sizeof(savedTransform));
            Field(mirror, Planar + 20) = Dimensions();
            regs.ebx = root;
            return;
        }
        if (Field(regs.ebx))
            return;
        root = 0;
        const float height = surfaceHeight.exchange(NoPlane);
        if (!enabled || !std::isfinite(height) || regs.eax >= 31 || !EnsureTarget())
            return;

        // Run the same reflection and frustum calculations for the next view slot.
        root = regs.ebx;
        viewIndex = regs.eax;
        std::memcpy(view, reinterpret_cast<void*>(root), sizeof(view));
        std::memcpy(savedTransform, reinterpret_cast<void*>(renderer + 35648), sizeof(savedTransform));
        Field(mirror, 86880) = Field(mirror, 86892) = 0;
        Field<float>(mirror, PlaneHeight) = height;
        Field<float>(mirror, 86888) = 3500.0f;
        Field(mirror, 86904) = 0x01010101; // sky, vehicles, terrain, enabled
        Field(regs.esp, 48) = viewIndex;
        regs.edi = renderer;
        regs.ebx = mirror;
        regs.eip = preparePlanar;
    }

    void Gather(Context& regs)
    {
        if (regs.ebx != root)
            return;
        commandCount = 0;
        prepared[26] = 0;
        // The game otherwise merges every planar list into the road pass.
        for (auto& module : Field<Module[8]>(root, 84416))
        {
            for (unsigned i = 0; i < module.count; ++i)
            {
                auto& output = module.outputs[i];
                if (output.index == viewIndex && output.pass == PlanarPass && output.commands)
                {
                    if (commandCount < std::size(commands))
                        commands[commandCount++] = output.commands;
                    output.commands = 0;
                }
            }
        }
    }

    void BuildState(Context& regs)
    {
        if (regs.esi == root)
        {
            originalState = regs.eax;
            regs.esi = mirror;
            regs.eip = buildState;
        }
        else if (regs.esi == mirror)
        {
            shaderState = regs.eax;
            regs.esi = root;
            regs.eax = originalState;
        }
    }

    void Viewport(Context& regs)
    {
        if (regs.esi == mirror)
            Field(Field(regs.esp), 4) = Dimensions();
    }

    void Append(Context& regs)
    {
        if (Field(regs.esp, 24) != root)
            return;
        auto& next = Field<Pass*>(regs.esp, 0x2E64);
        auto& output = Field<Address**>(regs.esp, 0x11C);
        *next = next[-1];
        next->name = "WaterReflection";
        next->count = commandCount;
        next->commands = commands;
        next->color = target;
        next->shaderState = shaderState;
        next->depth = Call<Address>(target, 44);
        ++next;
        *output++ = &prepared[26];
    }

    // Record both passes once per target. The command list owns the intermediate views
    // and restores the engine's pipeline, including its currently bound planar target.
    void PrepareFilter()
    {
        using Microsoft::WRL::ComPtr;
        ComPtr<ID3D11RenderTargetView> color;
        context->OMGetRenderTargets(1, &color, nullptr);
        if (!color)
            return;

        ComPtr<ID3D11Device> graphics;
        context->GetDevice(&graphics);
        ComPtr<ID3D11Resource> source;
        color->GetResource(&source);
        ComPtr<ID3D11ShaderResourceView> input;
        ComPtr<ID3D11DeviceContext> recorder;
        if (FAILED(graphics->CreateShaderResourceView(source.Get(), nullptr, &input)) ||
            FAILED(graphics->CreateDeferredContext(0, &recorder)))
            return;

        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&PrepareFilter), &module);
        const auto vertex = FindResourceW(module, MAKEINTRESOURCEW(IDR_SUNSHAFTS_VS), RT_RCDATA);
        ComPtr<ID3D11VertexShader> vs;
        if (FAILED(graphics->CreateVertexShader(LockResource(LoadResource(module, vertex)),
            SizeofResource(module, vertex), nullptr, &vs)))
            return;

        D3D11_TEXTURE2D_DESC image{};
        image.Width = desc.width;
        image.Height = desc.height;
        image.MipLevels = image.ArraySize = image.SampleDesc.Count = 1;
        image.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        image.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        D3D11_VIEWPORT viewport{ 0, 0, float(desc.width), float(desc.height), 0, 1 };
        recorder->RSSetViewports(1, &viewport);
        recorder->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        recorder->VSSetShader(vs.Get(), nullptr, 0);
        for (auto name : { L"WATER_VERTICAL_PS", L"WATER_HORIZONTAL_PS" })
        {
            const auto code = FindResourceW(module, name, RT_RCDATA);
            ComPtr<ID3D11PixelShader> ps;
            ComPtr<ID3D11Texture2D> output;
            ComPtr<ID3D11RenderTargetView> viewTarget;
            if (FAILED(graphics->CreatePixelShader(LockResource(LoadResource(module, code)),
                    SizeofResource(module, code), nullptr, &ps)) ||
                FAILED(graphics->CreateTexture2D(&image, nullptr, &output)) ||
                FAILED(graphics->CreateRenderTargetView(output.Get(), nullptr, &viewTarget)))
                return;

            recorder->OMSetRenderTargets(1, viewTarget.GetAddressOf(), nullptr);
            recorder->PSSetShader(ps.Get(), nullptr, 0);
            recorder->PSSetShaderResources(0, 1, input.GetAddressOf());
            recorder->Draw(3, 0);
            if (FAILED(graphics->CreateShaderResourceView(output.Get(), nullptr, &input)))
                return;
        }
        if (SUCCEEDED(recorder->FinishCommandList(FALSE, &filterPass)))
            texture = std::move(input);
    }

    void Render(Context& regs)
    {
        if (regs.edi != root || !target)
            return;
        // Render before the road view, which binds its own target and shader state next.
        auto& current = Field(regs.ebx, ColorTarget);
        const auto road = std::exchange(current, target);
        reinterpret_cast<void(__thiscall*)(Address, Address, Address*)>(renderPlanar)(regs.ebx, mirror, prepared);
        current = road;
        if (!filterPass)
            PrepareFilter();
        if (filterPass)
            context->ExecuteCommandList(filterPass.Get(), TRUE);
    }

    void Present(IDXGISwapChain* swapChain)
    {
        root = 0;
        if (!enabled)
        {
            if (target)
                ReleaseTarget();
            return;
        }
        DXGI_SWAP_CHAIN_DESC swap{};
        if (SUCCEEDED(swapChain->GetDesc(&swap)))
            outputHeight = swap.BufferDesc.Height;
        if (context)
            return;
        Microsoft::WRL::ComPtr<ID3D11Device> graphics;
        if (FAILED(swapChain->GetDevice(IID_PPV_ARGS(&graphics))))
            return;
        graphics->GetImmediateContext(&context);
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Present), &module);
        const auto info = FindResourceW(module, L"RIVER_PS", RT_RCDATA);
        graphics->CreatePixelShader(LockResource(LoadResource(module, info)), SizeofResource(module, info), nullptr, &shader);
    }

    // The terrain materials have a single planar input. The road materials bind two.
    // Negative slots identify an unhandled shader (-1) or the other river variants (-2).
    int WaterSlot(uint32_t checksum, uint32_t length)
    {
        switch (checksum)
        {
        case 0x8DC468CEu: return length == 3900 ? 3 : -1;
        case 0xE3BF7021u: return length == 4360 ? 3 : -1;
        case 0x252E0BD0u: return length == 5100 ? 5 : -1;
        case 0x3B50B3D8u: return length == 5608 ? 5 : -1;
        case 0xDDEE856Eu: return length == 5760 ? 5 : -1;
        case 0xBF8CE09Fu: return length == 6340 ? 5 : -1;
        case 0x1387A444u: return length == 3900 ? 3 : -1;
        case 0x25BA83C3u: return length == 4360 ? 3 : -1;
        case 0xE755C47Bu: return length == 5100 ? 5 : -1;
        case 0xF89BB69Bu: return length == 5608 ? 5 : -1;
        case 0xF26C1AF2u: return length == 5760 ? 5 : -1;
        case 0x55CF81BFu: return length == 6340 ? 5 : -1;
        case 0x86502A35u: return length == 3056 ? -2 : -1;
        case 0x5C2462DFu: return length == 3056 ? -2 : -1;
        case 0xE8694DF1u: return length == 3428 ? -2 : -1;
        case 0xBCA7B731u: return length == 3428 ? -2 : -1;
        case 0xCA31FC0Cu: return length == 4068 ? -2 : -1;
        case 0x70554F24u: return length == 4444 ? -2 : -1;
        case 0x863B76BAu: return length == 4456 ? -2 : -1;
        case 0x119E56DDu: return length == 4460 ? -2 : -1;
        case 0x305F0CF1u: return length == 4568 ? -2 : -1;
        case 0x963FEEF7u: return length == 4848 ? -2 : -1;
        case 0xEDD0DADEu: return length == 4896 ? -2 : -1;
        case 0x4640A866u: return length == 3292 ? 2 : -1;
        case 0xCF3F61EBu: return length == 3292 ? 2 : -1;
        case 0x89E72F5Au: return length == 3656 ? 2 : -1;
        case 0x6083D00Fu: return length == 3656 ? 2 : -1;
        case 0x6E5C479Bu: return length == 3844 ? 2 : -1;
        case 0xB7209294u: return length == 4156 ? 2 : -1;
        case 0x0C3C9043u: return length == 4208 ? 2 : -1;
        case 0xDE362307u: return length == 4296 ? 7 : -1;
        case 0xE5D2F953u: return length == 4296 ? 7 : -1;
        case 0x40B6A7B9u: return length == 4316 ? 2 : -1;
        case 0x80DD955Du: return length == 4584 ? 2 : -1;
        case 0xF2E49DC8u: return length == 4684 ? 7 : -1;
        case 0x75E460DBu: return length == 4684 ? 7 : -1;
        case 0xABF0ECC6u: return length == 4744 ? 2 : -1;
        case 0x7F8EDB0Au: return length == 5400 ? 7 : -1;
        case 0x41B45618u: return length == 5712 ? 7 : -1;
        case 0x7BC874A7u: return length == 5812 ? 7 : -1;
        case 0x6BE4358Cu: return length == 5860 ? 7 : -1;
        case 0xB4815101u: return length == 6188 ? 7 : -1;
        case 0x511FE759u: return length == 6336 ? 7 : -1;
        case 0xF11B9AECu: return length == 3248 ? 3 : -1;
        case 0xD046485Fu: return length == 3248 ? 3 : -1;
        case 0x6725C8B3u: return length == 3612 ? 3 : -1;
        case 0xAFD475A4u: return length == 3612 ? 3 : -1;
        case 0x27BEC0A7u: return length == 4372 ? 3 : -1;
        case 0xDA7BF696u: return length == 4656 ? 3 : -1;
        case 0x2E138382u: return length == 4776 ? 3 : -1;
        case 0xF631864Du: return length == 4832 ? 3 : -1;
        case 0xA5458CD8u: return length == 5124 ? 3 : -1;
        case 0x3CCC54A2u: return length == 5300 ? 3 : -1;
        case 0x7737D101u: return length == 4988 ? 5 : -1;
        case 0xF9D0D8A7u: return length == 5464 ? 5 : -1;
        case 0x5D855AE5u: return length == 6664 ? 7 : -1;
        case 0x5D932D0Au: return length == 7188 ? 7 : -1;
        case 0x2C0D112Bu: return length == 7344 ? 7 : -1;
        case 0x278AC04Du: return length == 7940 ? 7 : -1;
        default:
            return -1;
        }
    }

    // Terrain water uses world-space half4 positions. Read one vertex once per
    // vertex buffer, without waiting for the GPU, then cache the plane on that buffer.
    void TerrainHeight(ID3D11DeviceContext* dc)
    {
        constexpr GUID key{ 0x62aceba9, 0x96a6, 0x470b, { 0x92, 0x9b, 0x1d, 0x56, 0x48, 0x57, 0x9b, 0xac } };
        if (pending)
        {
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (FAILED(dc->Map(sample.Get(), 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped)))
                return;
            auto position = static_cast<const uint16_t*>(mapped.pData);
            float height = DirectX::PackedVector::XMConvertHalfToFloat(position[1]);
            if (position[3] != 0x3C00 || !std::isfinite(height))
                height = NoPlane;
            dc->Unmap(sample.Get(), 0);
            pending->SetPrivateData(key, sizeof(height), &height);
            pending.Reset();
        }

        Microsoft::WRL::ComPtr<ID3D11Buffer> vertices;
        UINT stride = 0, offset = 0;
        dc->IAGetVertexBuffers(0, 1, &vertices, &stride, &offset);
        if (!vertices || stride != 36)
            return;
        float height = 0;
        UINT size = sizeof(height);
        if (SUCCEEDED(vertices->GetPrivateData(key, &size, &height)))
        {
            if (std::isfinite(height))
                surfaceHeight = height;
            return;
        }
        if (!sample)
        {
            D3D11_BUFFER_DESC staging{};
            staging.ByteWidth = 8;
            staging.Usage = D3D11_USAGE_STAGING;
            staging.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            Microsoft::WRL::ComPtr<ID3D11Device> graphics;
            dc->GetDevice(&graphics);
            if (FAILED(graphics->CreateBuffer(&staging, nullptr, &sample)))
                return;
        }
        D3D11_BOX first{ offset, 0, 0, offset + 8, 1, 1 };
        dc->CopySubresourceRegion(sample.Get(), 0, 0, 0, 0, vertices.Get(), 0, &first);
        pending = vertices;
    }

    void __fastcall Draw(Address renderer, void*, Address item, Address layout, unsigned instanced, unsigned count)
    {
        if (slot == -1)
            return drawHook.unsafe_thiscall<void>(renderer, item, layout, instanced, count);

        auto dc = Field<ID3D11DeviceContext*>(renderer, 24);
        if (slot >= 0 && slot != 12)
            TerrainHeight(dc);
        if (!root || !texture)
            return drawHook.unsafe_thiscall<void>(renderer, item, layout, instanced, count);

        const UINT inputSlot = slot == -2 ? 2 : slot;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> old;
        dc->PSGetShaderResources(inputSlot, 1, &old);
        auto input = texture.Get();
        dc->PSSetShaderResources(inputSlot, 1, &input);
        drawHook.unsafe_thiscall<void>(renderer, item, layout, instanced, count);
        dc->PSSetShaderResources(inputSlot, 1, old.GetAddressOf());
    }

    void Bind(Context& regs)
    {
        slot = -1;
        const auto permutation = Field(regs.edi, 32);
        const auto code = Field(permutation, 36);
        const auto length = Field(permutation, 40);
        if (!code || length < 20)
            return;
        const auto checksum = Field(code, 4);
        if (checksum == 0xA499D6CC && length == 5020)
        {
            if (root && texture && shader)
            {
                regs.ecx = reinterpret_cast<Address>(shader.Get());
                slot = 12;
            }
        }
        else
            slot = WaterSlot(checksum, length);
    }

    void Apply()
    {
        enabled = FixSettings().Bool("GRAPHICS.WaterReflections");
        slot = -1;
        surfaceHeight = NoPlane;
        (void)(enabled ? drawHook.enable() : drawHook.disable());
        (void)(enabled ? bindHook.enable() : bindHook.disable());
        for (auto& hook : viewHooks)
            (void)(enabled ? hook.enable() : hook.disable());
    }

    void Install()
    {
        using namespace safetyhook;
        constexpr auto disabled = SafetyHookMid::StartDisabled;
        auto mesh = [](Context& regs) { AddMesh(regs, regs.edi, false); };
        viewHooks[0] = create_mid(hook::pattern("E8 ? ? ? ? 8B 7D 08 E9 ? ? ? ? 83 F8 01").get_first(),
            [](Context& regs) { AddMesh(regs, regs.esi, true); }, disabled);
        viewHooks[1] = create_mid(hook::pattern("E8 ? ? ? ? 8B 54 24 1C 80 BA 94 00 00 00 00 74 1D").get_first(), mesh, disabled);
        viewHooks[2] = create_mid(hook::pattern("E8 ? ? ? ? 83 7F 08 00 75 71 8B 4C 24 14").get_first(), mesh, disabled);
        viewHooks[3] = create_mid(hook::pattern("E8 ? ? ? ? 8B 44 24 18 8B 88 B4 00 00 00 85 C9").get_first(), mesh, disabled);

        static auto reset = create_mid(hook::pattern("8B 8E 30 8B 00 00 8D BE 30 8B 00 00 85 C9").get_first(), Reset);
        static auto resize = create_mid(hook::pattern("8B 8E 30 8B 00 00 3B CB 74 0D 8B 11").get_first(), Reset);
        static auto create = create_mid(hook::pattern("50 FF D2 8B 8E 30 8B 00 00 8B F8 3B F9").get_first(), RememberTarget);

        preparePlanar = reinterpret_cast<Address>(hook::pattern("8B 7C 24 14 80 7C 24 3A 00 0F 84 ? ? ? ? 0F 57 C9").get_first(15));
        buildState = reinterpret_cast<Address>(hook::pattern("8D 8C 24 E0 02 00 00 E8 ? ? ? ? 8D 96 70 1B 00 00").get_first());
        viewHooks[4] = create_mid(hook::pattern("8B 7C 24 14 89 44 24 30 8B 74 24 4C 8B 8F 80 8A").get_first(), Prepare, disabled);
        viewHooks[5] = create_mid(hook::pattern("89 5C 24 24 89 44 24 30 E8 ? ? ? ? 8D 94 24 2C 03 00 00").get_first(), Gather, disabled);
        viewHooks[6] = create_mid(hook::pattern("8B 4D 0C 89 41 3C 8D 8C 24 E0 02 00 00").get_first(), BuildState, disabled);
        viewHooks[7] = create_mid(hook::pattern("E8 ? ? ? ? 8B 84 24 40 07 00 00 81 08 00 80 00 00").get_first(), Viewport, disabled);
        viewHooks[8] = create_mid(hook::pattern("8B 74 24 18 80 BE C5 54 01 00 00 0F 84").get_first(), Append, disabled);
        auto draw = hook::pattern("80 BF C6 54 01 00 00 74 09 56 57 8B CB E8");
        renderPlanar = reinterpret_cast<Address>(draw.get_first(18)) + *draw.get_first<int32_t>(14);
        viewHooks[9] = create_mid(draw.get_first(), Render, disabled);

        auto drawItem = hook::pattern("80 7C 24 0C 00 56 8B 74 24 08 57 8B F9 B8 01 00 00 00");
        drawHook = create_inline(drawItem.get_first(), Draw, SafetyHookInline::StartDisabled);
        bindHook = create_mid(hook::pattern("8B 52 24 6A 00 6A 00 51 50 FF D2 8B 47 20 89 86 50 01 00 00").get_first(), Bind, disabled);
        Apply();
        FixSettings().OnChange("GRAPHICS.WaterReflections", []() { Apply(); });
    }
}
