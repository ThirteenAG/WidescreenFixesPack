#pragma once
#include "Shared/Console/Ps2TypedCheats.hpp"

extern "C"
{
    char CheatString[CheatStringLen] = { 1 };
    console::CheatEvents CheatStringV2{};
}

namespace sa::cheats
{
    struct Code
    {
        const char* text;
        unsigned index;
    };

    inline constexpr Code codes[] = {
        { "LXGIWYL", 0 }, { "KJKSZPJ", 1 }, { "UZUMYMW", 2 }, { "HESOYAM", 3 },
        { "OSRBLHH", 4 }, { "ASNAEB", 5 }, { "AFZLLQLL", 6 }, { "ICIKPYH", 7 },
        { "ALNSFMZO", 8 }, { "AUIFRVQS", 9 }, { "CFVFGMJ", 10 },
        { "YSOHNUL", 11 }, { "PPGWJHT", 12 }, { "LIYOAAY", 13 },
        { "AJLOJYQY", 14 }, { "BAGOWPG", 15 }, { "FOOOXFT", 16 },
        { "AIWPRTON", 17 }, { "CQZIJMB", 18 }, { "JQNTDMH", 19 },
        { "PDNEJOH", 20 }, { "VPJTQWV", 21 }, { "KRIJEBR", 22 },
        { "CELEBRITYSTATUS", 23 }, { "UBHYZHQ", 24 }, { "RZHSUEW", 25 },
        { "CPKTNWT", 26 }, { "XICWMD", 27 }, { "PGGOMOY", 28 },
        { "SZCMAWO", 29 }, { "ZEIIVG", 30 }, { "YLTEICZ", 31 },
        { "LLQPFBN", 32 }, { "IOWDLAC", 33 }, { "AFSNMSMW", 35 },
        { "BTCDBCB", 36 }, { "JYSDSOD", 37 }, { "KVGYZQK", 38 },
        { "ASBHGRB", 39 }, { "BGLUAWML", 40 }, { "CIKGCGX", 41 },
        { "MROEMZH", 42 }, { "BIFBUZZ", 43 }, { "AFPHULTL", 44 },
        { "BEKKNQV", 45 }, { "BGKGTJH", 46 }, { "GUSNHDE", 47 },
        { "RIPAZHA", 48 }, { "JHJOECW", 49 }, { "JUMPJET", 50 },
        { "KGGGDKP", 51 }, { "JCNRUAD", 52 }, { "COXEFGU", 53 },
        { "BSXSGGC", 54 }, { "XJVSNAJ", 55 }, { "OFVIAC", 56 },
        { "MGHXYRM", 57 }, { "CWJXUOC", 58 }, { "LFGMHAL", 60 },
        { "BAGUVIX", 61 }, { "CVWKXAM", 62 }, { "AIYPWZQP", 63 },
        { "YECGAA", 64 }, { "ROCKETMAN", 64 }, { "AEZAKMI", 65 },
        { "LJSPQK", 66 }, { "IAVENJQ", 67 }, { "AEDUWNV", 68 },
        { "IOJUFZN", 69 }, { "PRIEBJ", 70 }, { "MUNASEF", 71 },
        { "WANRLTW", 72 }, { "OUIQDMW", 73 }, { "THGLOJ", 74 },
        { "FVTMNBZ", 75 }, { "SJMAHPE", 76 }, { "OGXSDAG", 79 },
        { "EHIBXQS", 80 }, { "VQIMAHA", 83 }, { "NCSGDAG", 82 },
        { "OHDUDE", 84 }, { "AKJJYGLC", 85 }, { "AMOMHRER", 86 }, { "EEGCYXT", 87 },
        { "URKQSRK", 88 }, { "AGBDLCID", 89 }
    };

    inline console::TypedCheats typed;

    inline pcsx2::GameFunction<void(int, float)> increment;

    inline bool Apply(unsigned index, bool playerInput)
    {
        if (index >= 92 || !*reinterpret_cast<const uintptr_t*>(0x70A160))
            return false;

        using Handler = void (*)();
        const auto handler = reinterpret_cast<const Handler*>(0x64AC50)[index];
        auto& active = reinterpret_cast<uint8_t*>(0x88E280)[index];

        if (playerInput)
        {
            // Preserve the game's cheat notification, statistics and save warning.
            const auto text = reinterpret_cast<const char* (*)(uintptr_t, const char*)>(0x18ED90);
            const auto help = reinterpret_cast<void (*)(const char*, int, int, int)>(0x2A9280);
            help(text(0x69FA10, active ? "CHEAT8" : "CHEAT1"), 1, 0, 0);
            increment(137, 1.0f);
            *reinterpret_cast<uint8_t*>(0x66D288) = 1;
        }
        if (handler)
            handler();
        else
            active = !active;
        return true;
    }

    inline void Update(bool playing)
    {
        typed.tick(playing, CheatString, CheatStringV2, [](const char* history)
        {
            for (const auto& code : codes)
                if (console::TypedCheats::matches(history, code.text))
                    return Apply(code.index, true);
            return false;
        });
    }
}
