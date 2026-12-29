#include "Game.hpp"

// A new area is unpacked and copied into place between two frames. These are
// faster versions of the routines that take most of that time. The game calls
// them directly: they use no floating point registers and no global pointer.
namespace shsm
{
    namespace
    {
        // The console needs many refreshes for a new area, the computer only a
        // fraction of that. The limit is lifted until the frame is done.
        bool liftLimit;
        unsigned loaded;
        volatile unsigned refreshes;
        safetymips::GameInline<int64_t(int64_t)> refreshHook;

        inline void CountLoaded(unsigned size)
        {
            constexpr unsigned newArea = 256 * 1024;
            loaded += size;
            if (loaded >= newArea && liftLimit)
                FrameLimitUnthrottle = 1;
        }
        int64_t Refresh(int64_t cause)
        {
            // Far below any frame rate the game is played at.
            constexpr unsigned stalled = 5;
            refreshes = refreshes + 1;
            if (refreshes >= stalled && liftLimit)
                FrameLimitUnthrottle = 1;
            return refreshHook.call(cause);
        }

        struct __attribute__((packed, may_alias)) Word64
        {
            uint64_t value;
        };
        struct __attribute__((may_alias)) Aligned64
        {
            uint64_t value;
        };

        inline uint64_t Load(const uint8_t* from)
        {
            return reinterpret_cast<const Word64*>(from)->value;
        }
        inline void Store(uint8_t* to, uint64_t value)
        {
            reinterpret_cast<Word64*>(to)->value = value;
        }

        // The game's copies byte by byte unless both sides start at a multiple of 16.
        void* Copy(void* target, const void* source, unsigned size)
        {
            auto to = static_cast<uint8_t*>(target);
            auto from = static_cast<const uint8_t*>(source);
            CountLoaded(size);
            // A copy onto its own end repeats the bytes in between.
            if (size >= 16 && uintptr_t(to) - uintptr_t(from) >= size)
            {
                if (!((uintptr_t(to) | uintptr_t(from)) & 15))
                {
                    for (; size >= 64; size -= 64, to += 64, from += 64)
                        __asm__ __volatile__("lq $8, 0(%1)\n lq $9, 16(%1)\n lq $10, 32(%1)\n lq $11, 48(%1)\n"
                                             "sq $8, 0(%0)\n sq $9, 16(%0)\n sq $10, 32(%0)\n sq $11, 48(%0)\n"
                                             : : "r"(to), "r"(from) : "$8", "$9", "$10", "$11", "memory");
                }
                for (; uintptr_t(to) & 7; --size)
                    *to++ = *from++;
                for (; size >= 32; size -= 32, to += 32, from += 32)
                {
                    const uint64_t a = Load(from), b = Load(from + 8), c = Load(from + 16), d = Load(from + 24);
                    const auto words = reinterpret_cast<Aligned64*>(to);
                    words[0].value = a;
                    words[1].value = b;
                    words[2].value = c;
                    words[3].value = d;
                }
                for (; size >= 8; size -= 8, to += 8, from += 8)
                    reinterpret_cast<Aligned64*>(to)->value = Load(from);
            }
            for (; size; --size)
                *to++ = *from++;
            return target;
        }

        // zlib 1.2.3 as the game was built with it.
        struct Code
        {
            uint8_t operation, bits;
            uint16_t value;
        };
        struct __attribute__((may_alias)) CodeWord
        {
            uint32_t value;
        };
        struct State
        {
            int mode;
            uint8_t unused0[44];
            unsigned windowSize, windowUsed, windowNext;
            const uint8_t* window;
            uint64_t hold;
            unsigned bits;
            uint8_t unused1[12];
            const Code *lengths, *distances;
            unsigned lengthBits, distanceBits;
        };
        struct Stream
        {
            const uint8_t* input;
            unsigned inputLeft;
            uint64_t inputTotal;
            uint8_t* output;
            unsigned outputLeft;
            uint64_t outputTotal;
            const char* message;
            State* state;
        };
        static_assert(offsetof(State, windowSize) == 48 && offsetof(State, window) == 60 && offsetof(State, hold) == 64 &&
                      offsetof(State, bits) == 72 && offsetof(State, lengths) == 88 && offsetof(State, distanceBits) == 100);
        static_assert(offsetof(Stream, output) == 16 && offsetof(Stream, message) == 32 && offsetof(Stream, state) == 36);

        // The inner loop of the decoder. It is entered with at least 6 bytes of input
        // and room for 258, and stops when there is less. `start` is the room the
        // caller began with.
        void Inflate(Stream* stream, unsigned start)
        {
            constexpr int typeMode = 11, badMode = 27;
            constexpr unsigned longestCopy = 258, wordSlack = 8;
            // A length and a distance with their extra bits, and one code alone.
            constexpr unsigned pairBits = 48, codeBits = 15;
            State& state = *stream->state;
            const uint8_t* in = stream->input;
            const uint8_t* const inEnd = in + stream->inputLeft;
            uint8_t* out = stream->output;
            uint8_t* const outEnd = out + stream->outputLeft;
            const uint8_t* const begin = outEnd - start;
            uint64_t hold = state.hold;
            unsigned bits = state.bits;
            const Code *const lengths = state.lengths, *const distances = state.distances;
            const unsigned lengthMask = (1u << state.lengthBits) - 1, distanceMask = (1u << state.distanceBits) - 1;
            const auto take = [&](unsigned count) { hold >>= count; bits -= count; };
            const auto low = [&](unsigned count) { return unsigned(hold) & ((1u << count) - 1); };

            for (;;)
            {
                if (bits < pairBits)
                {
                    if (inEnd - in >= 8)
                    {
                        hold |= Load(in) << bits;
                        in += (63 - bits) >> 3;
                        bits |= 56;
                    }
                    else
                        for (; bits <= 56 && in < inEnd; bits += 8)
                            hold |= uint64_t(*in++) << bits;
                }
                if (bits < pairBits || unsigned(outEnd - out) < longestCopy)
                    break;

                // Plain bytes come in runs: as many as the bits at hand hold.
                const unsigned enough = bits;
                uint32_t word;
                while (!((word = reinterpret_cast<const CodeWord*>(lengths)[unsigned(hold) & lengthMask].value) & 0xFF))
                {
                    hold >>= (word >> 8) & 63;
                    bits -= (word >> 8) & 63;
                    *out++ = uint8_t(word >> 16);
                    if (bits < codeBits)
                        break;
                }
                if (bits < pairBits || (bits != enough && unsigned(outEnd - out) < longestCopy))
                    continue;

                Code code = lengths[unsigned(hold) & lengthMask];
                if (code.operation && !(code.operation & 0x50))
                {
                    take(code.bits);
                    code = lengths[code.value + low(code.operation)];
                }
                take(code.bits);
                if (!code.operation)
                {
                    *out++ = uint8_t(code.value);
                    continue;
                }
                if (!(code.operation & 0x10))
                {
                    const bool end = code.operation & 0x20;
                    state.mode = end ? typeMode : badMode;
                    if (!end)
                        stream->message = "invalid literal/length code";
                    break;
                }
                unsigned length = code.value + low(code.operation & 15);
                take(code.operation & 15);

                code = distances[unsigned(hold) & distanceMask];
                if (!(code.operation & 0x50))
                {
                    take(code.bits);
                    code = distances[code.value + low(code.operation)];
                }
                take(code.bits);
                if (!(code.operation & 0x10))
                {
                    stream->message = "invalid distance code";
                    state.mode = badMode;
                    break;
                }
                const unsigned distance = code.value + low(code.operation & 15);
                take(code.operation & 15);

                const unsigned written = unsigned(out - begin);
                if (distance > written)
                {
                    // Starts in the window kept from earlier calls, which is a ring.
                    unsigned back = distance - written;
                    if (back > state.windowUsed)
                    {
                        stream->message = "invalid distance too far back";
                        state.mode = badMode;
                        break;
                    }
                    unsigned position = state.windowNext >= back ? state.windowNext - back : state.windowNext + state.windowSize - back;
                    while (back && length)
                    {
                        unsigned count = back < length ? back : length;
                        if (count > state.windowSize - position)
                            count = state.windowSize - position;
                        Copy(out, state.window + position, count);
                        out += count;
                        back -= count;
                        length -= count;
                        position = 0;
                    }
                }
                const uint8_t* from = out - distance;
                if (length && distance >= 8 && unsigned(outEnd - out) >= length + wordSlack)
                {
                    uint8_t* const last = out + length;
                    do
                    {
                        Store(out, Load(from));
                        out += 8;
                        from += 8;
                    } while (out < last);
                    out = last;
                }
                else
                    for (; length; --length)
                        *out++ = *from++;
            }

            // Whole bytes that were not used go back.
            in -= bits >> 3;
            bits &= 7;
            state.hold = hold & ((1u << bits) - 1);
            state.bits = bits;
            stream->input = in;
            stream->inputLeft = unsigned(inEnd - in);
            stream->output = out;
            stream->outputLeft = unsigned(outEnd - out);
            CountLoaded(unsigned(out - begin));
        }
    } // namespace

    void FrameStarts(bool unthrottle)
    {
        liftLimit = unthrottle;
        loaded = 0;
        refreshes = 0;
    }

    bool InstallLoading()
    {
        const auto copy = pattern.get(0, "2D 40 80 00 20 00 C2 2C 1C 00 40 14", 0);
        const auto inflate = pattern.get(0, "50 FF BD 27 2D C0 80 00 A0 00 B0 7F", 0);
        const auto blockSize = pattern.get(0, "14 01 02 8E 21 18 44 00 01 40 62 2C 00 00 00 00 FB FF 40 14 14 01 03 AE", 0);
        const auto refresh = pattern.get(0, "C0 FF BD 27 ? ? 02 3C ? ? 42 24 30 00 B0 7F 20 00 B1 7F 10 00 B2 7F 00 00 BF FF 24 90 9C 03", 0);
        if (!copy || !inflate || !blockSize || !refresh)
            return false;
        injector::MakeJMP(copy, reinterpret_cast<uintptr_t>(&Copy));
        injector::MakeJMP(inflate, reinterpret_cast<uintptr_t>(&Inflate));
        // For every sound the first multiple of a0 above 0x4000 is counted up to.
        constexpr uint32_t multiple[] = {
            0x34024000, // ori   v0, zero, 0x4000
            0x0044001B, // divu  v0, a0
            0x00001812, // mflo  v1
            0x24630001, // addiu v1, v1, 1
            0x00641818, // mult  v1, v1, a0
            0xAE030114, // sw    v1, 0x114(s0)
        };
        injector::WriteMemoryRaw(blockSize, multiple, sizeof(multiple));
        refreshHook = safetymips::create_inline_game(refresh, Refresh);
        return true;
    }
} // namespace shsm
