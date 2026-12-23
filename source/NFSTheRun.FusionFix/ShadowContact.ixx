module;

#include <stdafx.h>
#include <bit>

export module ShadowContact;

import ComVars;

// To keep surfaces from shadowing themselves, the game pushes everything that casts a shadow away from the light, the
// steeper the further, and the sun's shadows once more by the distance from the camera. That moves the walls of cups or
// a spoiler below the surface next to them, so their shadows start a short way off or are missing.
// Only the surface that receives the shadow needs the room, and only as much as the filtered shadow reaches along it. So
// casters stay in place, and the lights' shaders look the shadow up that far above the surface.

namespace
{
    using Tokens = std::vector<uint32_t>;

    // MD5, with the end of the data packed the way shader files have it
    std::array<uint32_t, 4> Checksum(std::span<const uint8_t> data)
    {
        static constexpr int shifts[4][4] = { { 7, 12, 17, 22 }, { 5, 9, 14, 20 }, { 4, 11, 16, 23 }, { 6, 10, 15, 21 } };
        std::array<uint32_t, 4> state{ 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476 };
        const auto addBlock = [&](const uint8_t* block)
        {
            uint32_t words[16];
            std::memcpy(words, block, sizeof(words));
            auto [a, b, c, d] = state;
            for (int i = 0; i < 64; ++i)
            {
                uint32_t mix = 0;
                int word = 0;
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
                        word = 7 * i % 16;
                        break;
                }
                mix += a + static_cast<uint32_t>(static_cast<int64_t>(std::fabs(std::sin(i + 1.0)) * 4294967296.0)) + words[word];
                a = d;
                d = c;
                c = b;
                b += std::rotl(mix, shifts[i / 16][i % 4]);
            }
            state[0] += a;
            state[1] += b;
            state[2] += c;
            state[3] += d;
        };

        const auto bits = static_cast<uint32_t>(data.size() * 8);
        const auto end = (bits >> 2) | 1;
        const auto rest = data.size() % 64;
        for (size_t at = 0; at + 64 <= data.size(); at += 64)
            addBlock(data.data() + at);

        uint8_t last[128]{};
        const auto lastBlock = rest >= 56 ? 64 : 0;
        const auto tail = lastBlock ? 0 : 4;
        std::memcpy(last + tail, data.data() + data.size() - rest, rest);
        last[tail + rest] = 0x80;
        std::memcpy(last + lastBlock, &bits, sizeof(bits));
        std::memcpy(last + lastBlock + 60, &end, sizeof(end));
        if (lastBlock)
            addBlock(last);
        addBlock(last + lastBlock);
        return state;
    }

    // Shader instructions and their operands
    enum Opcode : uint32_t
    {
        Add = 0,
        Div = 14,
        Dp3 = 16,
        Dp4 = 17,
        Mad = 50,
        CustomData = 53,
        Mov = 54,
        Mul = 56,
        Nop = 58,
        ResInfo = 61,
        DeclareTemps = 104
    };

    enum OperandType : uint32_t
    {
        Temp = 0,
        Input = 1,
        Immediate = 4,
        ConstantBuffer = 8
    };

    constexpr uint32_t Extended = 0x80000000;

    constexpr uint32_t Swizzle(uint32_t x, uint32_t y, uint32_t z, uint32_t w)
    {
        return x | y << 2 | z << 4 | w << 6;
    }
    constexpr uint32_t X = Swizzle(0, 0, 0, 0), Y = Swizzle(1, 1, 1, 1), Z = Swizzle(2, 2, 2, 2);
    constexpr uint32_t XYZ = Swizzle(0, 1, 2, 0), XYZW = Swizzle(0, 1, 2, 3);
    constexpr uint32_t WriteX = 1, WriteY = 2, WriteZ = 4, WriteW = 8, WriteXYZ = 7;

    struct Operand
    {
        uint32_t type;
        uint32_t components;
        uint32_t index[2];
        uint32_t length;

        explicit Operand(const uint32_t* token) : type{ *token >> 12 & 0xFF }, components{ *token >> 4 & 0xFF }, index{}, length{ 1 }
        {
            if (*token & Extended)
                ++length;
            if (type == Immediate)
            {
                length += (*token & 3) == 2 ? 4 : 1;
                return;
            }
            for (uint32_t i = 0; i < (*token >> 20 & 3); ++i)
                index[i] = token[length++];
        }
    };

    Tokens To(uint32_t temp, uint32_t mask) { return { 0x00100002 | mask << 4, temp }; }
    Tokens From(uint32_t temp, uint32_t swizzle) { return { 0x00100006 | swizzle << 4, temp }; }
    Tokens FromInput(uint32_t input, uint32_t swizzle) { return { 0x00101006 | swizzle << 4, input }; }
    Tokens FromConstant(uint32_t row, uint32_t swizzle) { return { 0x00208006 | swizzle << 4, 0, row }; }
    Tokens Magnitude(uint32_t temp, uint32_t swizzle) { return { 0x00100006 | swizzle << 4 | Extended, 0x81, temp }; }
    Tokens Number(float value) { return { 0x00004001, std::bit_cast<uint32_t>(value) }; }

    void Emit(Tokens& code, Opcode opcode, std::initializer_list<Tokens> operands)
    {
        const auto start = code.size();
        code.push_back(0);
        for (const auto& operand : operands)
            code.insert(code.end(), operand.begin(), operand.end());
        code[start] = opcode | static_cast<uint32_t>(code.size() - start) << 24;
    }

    // What a light's shader names
    struct ShadowNames
    {
        std::optional<uint32_t> map;        // slot of the shadow map
        std::optional<uint32_t> sunMatrix;  // first row in the constants. Lamps have it in their inputs instead.
    };

    ShadowNames FindNames(const uint8_t* definitions)
    {
        const auto read = [&](uint32_t at) { return *reinterpret_cast<const uint32_t*>(definitions + at); };
        const auto name = [&](uint32_t at) { return std::string_view(reinterpret_cast<const char*>(definitions + read(at))); };
        ShadowNames names;
        for (uint32_t i = 0; i < read(8); ++i)
        {
            const auto resource = read(12) + i * 32;
            if (name(resource) == "g_shadowmapTexture")
                names.map = read(resource + 20);
        }
        // Variables have a longer entry from shader model 5 on
        const uint32_t variableSize = definitions[17] >= 5 ? 40 : 24;
        for (uint32_t i = 0; i < read(0); ++i)
        {
            const auto buffer = read(4) + i * 24;
            for (uint32_t j = 0; j < read(buffer + 4); ++j)
            {
                const auto variable = read(buffer + 8) + j * variableSize;
                if (name(variable) == "g_shadowmapTransform")
                    names.sunMatrix = read(variable + 4) / 16;
            }
        }
        return names;
    }

    uint32_t Length(const uint32_t* instruction)
    {
        return (*instruction & 0x7FF) == CustomData ? instruction[1] : *instruction >> 24 & 0x7F;
    }

    Tokens RaiseReceiver(std::span<const uint32_t> code, uint32_t map, std::optional<uint32_t> sunMatrix)
    {
        constexpr uint32_t LampMatrix = 7;

        bool filtered = false;
        for (size_t at = 2; at < code.size(); at += Length(&code[at]))
            filtered |= (code[at] & 0x7FF) == ResInfo;
        // How far the shadow is filtered, in texels: seven across, which takes the map's size, or the four around the point
        const float radius = filtered ? 3.5f : 1.0f;

        const auto row = [&](uint32_t i, uint32_t swizzle)
        {
            return sunMatrix ? FromConstant(*sunMatrix + i, swizzle) : FromInput(LampMatrix + i, swizzle);
        };
        const auto isFirstRow = [&](const Operand& operand)
        {
            return sunMatrix ? operand.type == ConstantBuffer && operand.index[1] == *sunMatrix : operand.type == Input && operand.index[0] == LampMatrix;
        };

        Tokens out(code.begin(), code.begin() + 2);
        uint32_t raised = 0, work = 0, normal = 0;      // the added registers
        std::optional<uint32_t> packedNormal;
        uint32_t rowsLeft = 0;
        for (size_t at = 2; at < code.size();)
        {
            const auto* instruction = &code[at];
            const auto length = Length(instruction);
            const auto opcode = *instruction & 0x7FF;
            at += length;
            const auto copy = [&]() { out.insert(out.end(), instruction, instruction + length); };

            if (opcode == DeclareTemps)
            {
                raised = instruction[1];
                work = raised + 1;
                normal = raised + 2;
                out.insert(out.end(), { *instruction, raised + 3 });
                continue;
            }

            if (opcode == Mad)
            {
                // normal * 2 - 1
                const Operand to(instruction + 1);
                const Operand from(instruction + 1 + to.length);
                const auto* factor = instruction + 1 + to.length + from.length;
                constexpr uint32_t Two = std::bit_cast<uint32_t>(2.0f);
                if ((to.components & 0xF) == WriteXYZ && Operand(factor).type == Immediate && factor[1] == Two && factor[2] == Two && factor[3] == Two)
                    packedNormal = to.index[0];
            }
            else if (opcode == Mul && packedNormal)
            {
                // The normal at length 1. The shader reuses its register, so it is kept in another one.
                const Operand to(instruction + 1);
                if ((to.components & 0xF) == WriteXYZ && to.index[0] == *packedNormal)
                {
                    copy();
                    Emit(out, Mov, { To(normal, WriteXYZ), From(*packedNormal, XYZ) });
                    packedNormal.reset();
                    continue;
                }
            }
            else if (opcode == Dp4)
            {
                const Operand to(instruction + 1);
                const Operand position(instruction + 1 + to.length);
                if (isFirstRow(Operand(instruction + 1 + to.length + position.length)))
                {
                    // raised = position + normal * radius * texel * (|normal along the map's x| + |normal along its y|)
                    if ((code[0] >> 4 & 0xF) >= 5)
                        out.insert(out.end(), { ResInfo | 9 << 24 | Extended, 0x800000C2, 0x00155543 });
                    else
                        out.push_back(ResInfo | 7 << 24);
                    out.insert(out.end(), { 0x00100012, raised, 0x00004001, 0, 0x00107E46, map });
                    Emit(out, Dp3, { To(work, WriteX), From(normal, XYZ), row(0, XYZ) });
                    Emit(out, Dp3, { To(work, WriteY), From(normal, XYZ), row(1, XYZ) });
                    Emit(out, Dp3, { To(work, WriteZ), row(0, XYZ), row(0, XYZ) });
                    Emit(out, Mul, { To(work, WriteZ), From(work, Z), From(raised, X) });
                    Emit(out, Add, { To(work, WriteX), Magnitude(work, X), Magnitude(work, Y) });
                    if (sunMatrix)
                    {
                        Emit(out, Mul, { To(work, WriteX), From(work, X), Number(radius) });
                    }
                    else
                    {
                        // From -1 to 1 across the map, and wider with the distance from the lamp
                        Emit(out, Mul, { To(work, WriteX), From(work, X), Number(radius * 2.0f) });
                        Emit(out, Dp4, { To(work, WriteY), From(position.index[0], XYZW), row(3, XYZW) });
                        Emit(out, Mul, { To(work, WriteX), From(work, X), From(work, Y) });
                    }
                    Emit(out, Div, { To(work, WriteX), From(work, X), From(work, Z) });
                    Emit(out, Mad, { To(raised, WriteXYZ), From(normal, XYZ), From(work, X), From(position.index[0], XYZ) });
                    Emit(out, Mov, { To(raised, WriteW), Number(1.0f) });
                    rowsLeft = sunMatrix ? 3 : 4;
                }
                if (rowsLeft)
                {
                    copy();
                    out[out.size() - length + 1 + to.length + 1] = raised;
                    if (--rowsLeft == 0 && sunMatrix)
                    {
                        // The next instruction gets the share of the allowance that grows with the distance
                        const auto* share = &code[at];
                        Emit(out, Mov, { { share[1], share[2] }, Number(0.0f) });
                        out.insert(out.end(), Length(share) - 5, Nop | 1 << 24);
                        at += Length(share);
                    }
                    continue;
                }
            }
            copy();
        }
        out[1] = static_cast<uint32_t>(out.size());
        return out;
    }

    // The file with the shader changed, or nothing when it doesn't use a shadow map
    std::vector<uint8_t> ChangeShader(std::span<const uint8_t> file)
    {
        constexpr uint32_t Definitions = 'FEDR', Code = 'XEHS', Code4 = 'RDHS';
        constexpr size_t SizeAt = 24, CountAt = 28, OffsetsAt = 32, ChecksumAt = 4, ChecksumStart = 20, ChunkHeader = 8;

        const auto read = [&](size_t at) { return *reinterpret_cast<const uint32_t*>(file.data() + at); };
        size_t definitions = 0, code = 0;
        for (uint32_t i = 0; i < read(CountAt); ++i)
        {
            const auto chunk = read(OffsetsAt + i * 4);
            if (read(chunk) == Definitions)
                definitions = chunk;
            else if (read(chunk) == Code || read(chunk) == Code4)
                code = chunk;
        }
        if (!definitions || !code)
            return {};
        const auto names = FindNames(file.data() + definitions + ChunkHeader);
        if (!names.map)
            return {};

        const auto start = code + ChunkHeader;
        const std::span before(reinterpret_cast<const uint32_t*>(file.data() + start), read(code + 4) / 4);
        const auto after = RaiseReceiver(before, *names.map, names.sunMatrix);

        std::vector<uint8_t> out(file.begin(), file.begin() + start);
        const auto bytes = std::as_bytes(std::span(after));
        out.insert(out.end(), reinterpret_cast<const uint8_t*>(bytes.data()), reinterpret_cast<const uint8_t*>(bytes.data()) + bytes.size());
        out.insert(out.end(), file.begin() + start + before.size_bytes(), file.end());

        const auto write = [&](size_t at, size_t value) { *reinterpret_cast<uint32_t*>(out.data() + at) = static_cast<uint32_t>(value); };
        write(SizeAt, out.size());
        write(code + 4, bytes.size());
        for (uint32_t i = 0; i < read(CountAt); ++i)
        {
            const auto chunk = read(OffsetsAt + i * 4);
            if (chunk > code)
                write(OffsetsAt + i * 4, chunk + bytes.size() - before.size_bytes());
        }
        const auto checksum = Checksum(std::span<const uint8_t>(out).subspan(ChecksumStart));
        std::memcpy(out.data() + ChecksumAt, checksum.data(), sizeof(checksum));
        return out;
    }

    // Creating a pixel shader: ecx = its file, eax = the size
    void CreatePixelShader(SafetyHookContext& regs)
    {
        static thread_local std::vector<uint8_t> changed;
        changed = ChangeShader({ reinterpret_cast<const uint8_t*>(regs.ecx), regs.eax });
        if (!changed.empty())
        {
            regs.ecx = reinterpret_cast<uintptr_t>(changed.data());
            regs.eax = changed.size();
        }
    }
}

class ShadowContact
{
public:
    ShadowContact()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("8B 46 08 2B 46 04 8B 4E 04 8B 17 56 6A 00 50 8B 42 3C 51 57 FF D0");
            static auto CreatePixelShaderHook = safetyhook::create_mid(pattern.get_first(9), CreatePixelShader);

            // How far casters are pushed away, by the kind of drawing: always, and with the slope
            constexpr int ShadowMap16Bit = 6, ShadowMap24Bit = 7;
            pattern = hook::pattern("8B 14 85 ? ? ? ? F3 0F 10 04 85 ? ? ? ? 8B 86 A8 04 00 00");
            auto* always = *pattern.get_first<int*>(3);
            auto* slope = *pattern.get_first<float*>(12);
            injector::WriteMemory(always + ShadowMap24Bit, 100, true);      // a few millimetres
            injector::WriteMemory(slope + ShadowMap16Bit, 0.0f, true);
            injector::WriteMemory(slope + ShadowMap24Bit, 0.0f, true);
        };
    }
} ShadowContact;
