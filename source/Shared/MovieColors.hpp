#pragma once
#include <bit>
#include <d3d11.h>
#pragma comment(lib, "d3d11.lib")

// The colours of movies in Watch Dogs and Watch Dogs 2: the logos, the full-screen movies, the screens in the city, and
// the lights and particles that project a movie. The movies keep brightness and colour over the whole range of a byte,
// 0 to 255, with the coefficients of BT.601. The game's pixel shaders read them as if they kept to 16 to 235: dark
// shades turn black, bright ones white, and strong colours go out of range. The shaders get the constants of the full
// range when the game makes them.
namespace MovieColors
{
    struct Constant
    {
        float limited, full;
    };

    // Red, green and blue from Y, Cr and Cb. A shader that turns a movie into colours has all of these.
    constexpr Constant Matrix[] =
    {
        { 1.164123535f, 1.0f },        // Y
        { 1.595794678f, 1.402f },      // Cr in red
        { -0.813476563f, -0.714136f }, // Cr in green
        { -0.391448975f, -0.344136f }, // Cb in green
        { 2.017822266f, 1.772f },      // Cb in blue
    };

    // What the black level and the middle of Cr and Cb add to red, green and blue. The shaders of the world turn the
    // colours into linear light, which starts with adding 0.055: the compiler made one constant of both.
    constexpr Constant Offsets[] =
    {
        { -0.87065506f, -0.703749f },
        { 0.529705048f, 0.531211f },
        { -1.081668854f, -0.889475f },
        { -0.81565506f, -0.648749f },
        { 0.584705048f, 0.586211f },
        { -1.026668854f, -0.834475f },
    };

    constexpr uint32_t Tag(const char (&name)[5])
    {
        return uint32_t(name[0]) | uint32_t(name[1]) << 8 | uint32_t(name[2]) << 16 | uint32_t(name[3]) << 24;
    }

    // The words of a compiled shader: the tag, the checksum, the version, the size in bytes, the number of chunks and
    // where each chunk starts
    constexpr size_t ChecksumAt = 1;
    constexpr size_t CheckedFrom = 5;
    constexpr size_t ChunkCountAt = 7;
    constexpr size_t ChunksAt = 8;

    // The instructions of a compiled shader
    inline std::span<uint32_t> Instructions(std::span<uint32_t> shader)
    {
        for (auto offset : shader.subspan(ChunksAt, shader[ChunkCountAt]))
        {
            auto chunk = shader.subspan(offset / 4);
            if (chunk[0] == Tag("SHEX") || chunk[0] == Tag("SHDR"))
                return chunk.subspan(2, chunk[1] / 4);
        }
        return {};
    }

    // Direct3D refuses a shader whose checksum is wrong: MD5 with its own padding of the end
    inline void UpdateChecksum(std::span<uint32_t> shader)
    {
        constexpr int Shifts[4][4] = { { 7, 12, 17, 22 }, { 5, 9, 14, 20 }, { 4, 11, 16, 23 }, { 6, 10, 15, 21 } };
        static const auto Sines = []()
        {
            std::array<uint32_t, 64> sines;
            for (size_t i = 0; i < sines.size(); i++)
                sines[i] = uint32_t(std::floor(std::abs(std::sin(double(i + 1))) * 4294967296.0));
            return sines;
        }();

        std::array<uint32_t, 4> state = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476 };
        auto add = [&](const uint32_t* block)
        {
            auto [a, b, c, d] = state;
            for (uint32_t i = 0; i < 64; i++)
            {
                uint32_t mix, word;
                switch (i / 16)
                {
                    case 0:
                        mix = (b & c) | (~b & d);
                        word = i;
                        break;
                    case 1:
                        mix = (d & b) | (~d & c);
                        word = (5 * i + 1) % 16;
                        break;
                    case 2:
                        mix = b ^ c ^ d;
                        word = (3 * i + 5) % 16;
                        break;
                    default:
                        mix = c ^ (b | ~d);
                        word = (7 * i) % 16;
                        break;
                }
                auto next = b + std::rotl(a + mix + Sines[i] + block[word], Shifts[i / 16][i % 4]);
                a = d;
                d = c;
                c = b;
                b = next;
            }
            state = { state[0] + a, state[1] + b, state[2] + c, state[3] + d };
        };

        auto checked = shader.subspan(CheckedFrom);
        auto bits = uint32_t(checked.size_bytes() * 8);
        while (checked.size() >= 16)
        {
            add(checked.data());
            checked = checked.subspan(16);
        }

        // The last block starts with the length in bits; the rest of the shader goes before it when both don't fit
        std::array<uint32_t, 16> last = {};
        if (checked.size() >= 14)
        {
            std::ranges::copy(checked, last.begin());
            last[checked.size()] = 0x80;
            add(last.data());
            last = {};
        }
        else
        {
            std::ranges::copy(checked, last.begin() + 1);
            last[checked.size() + 1] = 0x80;
        }
        last[0] = bits;
        last[15] = bits >> 2 | 1;
        add(last.data());
        std::ranges::copy(state, shader.begin() + ChecksumAt);
    }

    // The shader with the constants of the full range, empty for a shader that shows no movie
    inline std::vector<uint32_t> Correct(std::span<const uint32_t> shader)
    {
        auto has = [](std::span<const uint32_t> words, const Constant& constant)
        {
            return std::ranges::contains(words, std::bit_cast<uint32_t>(constant.limited));
        };
        if (shader.size() <= ChunksAt || !std::ranges::all_of(Matrix, [&](const Constant& c) { return has(shader, c); }))
            return {};

        std::vector<uint32_t> corrected(shader.begin(), shader.end());
        auto instructions = Instructions(corrected);
        for (auto constants : { std::span<const Constant>(Matrix), std::span<const Constant>(Offsets) })
            for (auto& constant : constants)
                std::ranges::replace(instructions, std::bit_cast<uint32_t>(constant.limited), std::bit_cast<uint32_t>(constant.full));
        UpdateChecksum(corrected);
        return corrected;
    }

    // ID3D11Device::CreatePixelShader
    constexpr size_t CreatePixelShaderIndex = 15;

    using CreatePixelShaderFn = HRESULT(__stdcall*)(ID3D11Device* device, const void* code, SIZE_T size, ID3D11ClassLinkage* linkage, ID3D11PixelShader** shader);
    inline CreatePixelShaderFn CreatePixelShader = nullptr;

    inline HRESULT __stdcall OnCreatePixelShader(ID3D11Device* device, const void* code, SIZE_T size, ID3D11ClassLinkage* linkage, ID3D11PixelShader** shader)
    {
        auto corrected = Correct({ static_cast<const uint32_t*>(code), size / 4 });
        if (corrected.empty())
            return CreatePixelShader(device, code, size, linkage, shader);
        return CreatePixelShader(device, corrected.data(), size, linkage, shader);
    }

    // The devices of Direct3D 11 share their table of functions: one change covers the game's device. A device without
    // a driver is quick to make and leads to the table.
    inline void Hook()
    {
        ID3D11Device* device = nullptr;
        if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_NULL, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, nullptr)))
            throw std::runtime_error("MovieColors: no Direct3D device");
        auto table = *reinterpret_cast<void***>(device);
        CreatePixelShader = reinterpret_cast<CreatePixelShaderFn>(table[CreatePixelShaderIndex]);
        injector::WriteMemory(&table[CreatePixelShaderIndex], reinterpret_cast<void*>(OnCreatePixelShader), true);
        device->Release();
    }
}
