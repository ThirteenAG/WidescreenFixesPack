#include "stdafx.h"

import Engine;

namespace SkyLighting
{
    // The sky lighting compute shader reduces 256 samples in a UAV. Each step reads
    // the preceding step's writes from other threads in the same group.
    constexpr uint32_t shaderId[]{ 0x10680CE9, 0x269786A4, 0x98F7B691, 0xE0B0E2B5 };
    constexpr uint32_t synchronizedId[]{ 0x578861B8, 0x87D1D146, 0xC2EA2A58, 0x83B9DE28 };

    auto Synchronize(const uint32_t* code)
    {
        constexpr size_t words = 57852 / sizeof(uint32_t);
        constexpr size_t program = 1205;
        // Word offsets of the eight reduction branches and the final thread-zero read.
        constexpr size_t branches[]{ 5114, 5904, 6958, 8012, 9075, 10129, 11183, 12237, 13343 };
        constexpr uint32_t syncThreadsAndDeviceMemory = 0x010048BE;
        constexpr uint32_t addedBytes = sizeof(uint32_t) * std::size(branches);
        std::vector<uint32_t> result;
        result.reserve(words + std::size(branches));
        size_t first{};
        for (auto offset : branches)
        {
            result.insert(result.end(), code + first, code + offset);
            result.push_back(syncThreadsAndDeviceMemory);
            first = offset;
        }
        result.insert(result.end(), code + first, code + words);

        // Update the DXBC checksum, container size, chunk offsets and shader length.
        std::copy_n(synchronizedId, std::size(synchronizedId), result.data() + 1);
        result[6] += addedBytes;
        for (size_t i = 0; i < result[7]; ++i)
        {
            if (result[8 + i] > program * sizeof(uint32_t))
                result[8 + i] += addedBytes;
        }
        result[program + 1] += addedBytes;
        result[program + 3] += std::size(branches);
        return result;
    }

    void CreateComputeShader(SafetyHookContext& ctx)
    {
        auto code = reinterpret_cast<const uint32_t*>(ctx.rdx);
        if (ctx.r8 == 57852 && std::equal(std::begin(shaderId), std::end(shaderId), code + 1))
        {
            static const auto shader = Synchronize(code);
            ctx.rdx = reinterpret_cast<uintptr_t>(shader.data());
            ctx.r8 = shader.size() * sizeof(uint32_t);
        }
    }
}

class SkyLightingInit
{
public:
    SkyLightingInit()
    {
        WFP::onInitEventAsync() += []()
        {
            auto create = Engine::Pattern("49 8D 14 83 41 83 E8 04 45 31 C9 48 89 5C 24 30 41 FF 92 90 00 00 00 89 C1 89 C3");
            static auto hook = safetyhook::create_mid(create.get_first(16), SkyLighting::CreateComputeShader);
        };
    }
} SkyLightingInit;
