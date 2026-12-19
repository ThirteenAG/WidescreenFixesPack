module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Interrogation;

namespace InterrogationUI
{
    struct Vec2
    {
        float x, y;
    };

    struct UString
    {
        const wchar_t* text;
        uint16_t length;
        uint16_t capacityAndFlags;
    };

    struct TextSpan
    {
        uint8_t pad[64];
        void* font;
        Vec2 position;
        Vec2 size;
        uint8_t pad2[8];
        UString text;
        float alpha;
        float scale;
    };
    static_assert(offsetof(TextSpan, text) == 92);

    struct UIString
    {
        uint8_t pad[112];
        Vec2 position;
        Vec2 size;
        int scaleMode;
        float scale;
        uint8_t pad2[48];
        float fontScale;
        float fontScaleJ;
        uint8_t pad3[16];
        TextSpan* span;
    };
    static_assert(offsetof(UIString, span) == 208);

    struct Utterance
    {
        uint8_t pad[32];
        uint16_t speaker;
        uint8_t pad2[10];
        uint32_t id, audio, scan, animation, subtitle;
        uint8_t pad3[4];
        bool optional;
        uint8_t pad4[3];
    };
    static_assert(sizeof(Utterance) == 72);

    struct Exchange
    {
        uint8_t pad[36];
        Utterance* begin;
        Utterance* end;
        uint8_t pad2[28];
        uint16_t branches[3];
    };

    struct Element
    {
        uint16_t item;
        uint8_t pad[38];
        bool displaying;
        uint8_t pad2[3];
    };
    static_assert(sizeof(Element) == 44);

    struct Layer
    {
        uint8_t pad[208];
        Element rows[5];
        uint8_t pad2[36];
        Vec2 optionGap;
        Vec2 sectionGap;
        uint8_t pad3[17];
        bool charge;
    };
    static_assert(offsetof(Layer, charge) == 497);

    template<typename T>
    T& Field(void* object, size_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    GameRef<void*> references, systems, cases, tables, engine;
    const UString* (__stdcall* GetString)(void*, uint32_t);
    void* getExtents;
    SafetyHookInline RenderHook;

    // UIString::GetExtents takes the result in EAX and the string in ECX.
    __declspec(naked) void __fastcall Measure(UIString*, Vec2*)
    {
        __asm
        {
            mov eax, edx
            jmp dword ptr [getExtents]
        }
    }

    void* Resolve(uint16_t index)
    {
        if (index == 0xFFFF)
            return nullptr;

        return Field<void*>(Field<void*>(references, 8), 8 * index + 4);
    }

    bool AppendLine(std::wstring& text, std::wstring_view value)
    {
        const auto start = text.size();
        bool separate = false;
        for (size_t i = 0; i < value.size(); i++)
        {
            if (value[i] == L'[')
            {
                auto end = value.find(L']', i + 1);
                if (end == std::wstring_view::npos)
                    return false;

                auto tag = value.substr(i + 1, end - i - 1);
                if (tag != L"BR")
                {
                    if (!tag.ends_with(L"s"))
                        return false;

                    tag.remove_suffix(1);
                    if (tag.empty() || tag.front() == L'.' || tag.back() == L'.' ||
                        tag.find_first_not_of(L"0123456789.") != std::wstring_view::npos || tag.find(L'.') != tag.rfind(L'.'))
                        return false;
                }
                separate = true;
                i = end;
                continue;
            }

            if (value[i] == L']' || !value[i])
                return false;

            if (separate && text.size() > start && text.back() != L' ' && value[i] != L' ' && value[i] < 0x3000)
                text += L' ';
            separate = false;
            text += value[i];
        }
        return text.find_first_not_of(L" \r\n\t", start) != std::wstring::npos;
    }

    struct Row
    {
        UIString* item = nullptr;
        Vec2 position{}, size{};
        float scale{}, scaleJ{};
        UString original{};
        Vec2 spanPosition{}, spanSize{};
        void* font{};
        float spanScale{};
        std::wstring text;

        void Save(UIString* label)
        {
            item = label;
            position = item->position;
            size = item->size;
            scale = item->fontScale;
            scaleJ = item->fontScaleJ;
            original = item->span->text;
            spanPosition = item->span->position;
            spanSize = item->span->size;
            font = item->span->font;
            spanScale = item->span->scale;
        }

        void Restore()
        {
            item->position = position;
            item->size = size;
            item->fontScale = scale;
            item->fontScaleJ = scaleJ;
            item->span->text = original;
            item->span->position = spanPosition;
            item->span->size = spanSize;
            item->span->font = font;
            item->span->scale = spanScale;
            item = nullptr;
        }

        bool Preview(Exchange* next, void* actor, void* speech)
        {
            if (!next || next->begin == next->end)
                return false;

            const auto& line = *next->begin;
            if (!line.id || !line.subtitle || line.optional || Resolve(line.speaker) != actor)
                return false;

            // Generic speech uses the speech system's own utterance and a separate subtitle ID.
            if (speech && (&line == &Field<Utterance>(speech, 172) ||
                (Field<Utterance*>(speech, 164) == &line && Field<uint32_t>(speech, 244))))
                return false;

            auto subtitle = GetString(tables, line.subtitle);
            if (!subtitle || !subtitle->text || subtitle == &Field<UString>(tables, 16) || !subtitle->length || original.length + subtitle->length > 1000)
                return false;

            text.assign(original.text, original.length);
            text += L"  ";
            if (!AppendLine(text, { subtitle->text, subtitle->length }))
                return false;

            item->span->text = { text.c_str(), uint16_t(text.size()), uint16_t(text.size() * 2 + 1) };
            return true;
        }

        ~Row()
        {
            if (item)
                Restore();
        }
    };

    bool Arrange(Layer* ui, Row (&rows)[5])
    {
        if (ui->charge || !systems || !cases || !tables || !Field<int>(cases, 696))
            return false;

        auto instance = Field<void*>(systems, 416 + 720);
        auto user = Field<void*>(systems, 416 + 736);
        if (!instance || !user || !Field<bool>(instance, 52))
            return false;

        auto actor = Field<void*>(user, 200);
        auto speech = Field<void*>(user, 5736);
        if (!actor)
            return false;

        auto conversation = Resolve(Field<uint16_t>(instance, 12));
        if (!conversation)
            return false;

        auto current = static_cast<Exchange*>(Resolve(Field<uint16_t>(conversation, 150)));
        if (!current)
            return false;

        for (int i = 0; i < 5; i++)
        {
            if (!ui->rows[i].displaying)
                continue;

            auto item = static_cast<UIString*>(Resolve(ui->rows[i].item));
            if (!item || !item->span || !item->span->text.length)
                return false;
            rows[i].Save(item);
        }

        bool any = false;
        for (int i = 0; i < 3; i++)
        {
            auto next = static_cast<Exchange*>(Resolve(current->branches[i]));
            if (i == 2 && next == Field<Exchange*>(instance, 20))
                continue;
            if (rows[i].item && rows[i].Preview(next, actor, speech))
                any = true;
        }
        if (!any)
            return false;

        struct Screen
        {
            int width, height, flags;
        } screen{};
        auto vtable = Field<void**>(engine, 0);
        reinterpret_cast<void(__thiscall*)(void*, Screen*)>(vtable[100])(engine, &screen);

        // Stay in the left third of the active HUD, even when the viewport is wider.
        auto first = rows[0].item ? rows[0].item : rows[1].item;
        if (!first || screen.width <= 0 || screen.height <= 0)
            return false;

        const float unit = first->scaleMode == 1 ? 1.0f : first->scale;
        const float hudWidth = std::min(float(screen.width), 1600.0f * unit);
        const float right = std::min(screen.width / 3.0f, first->position.x + hudWidth * 0.28f);
        const float bottom = screen.height * 0.82f;
        const float top = first->position.y;
        if (unit <= 0.0f || top >= bottom)
            return false;

        for (float factor : { 0.88f, 0.8f, 0.72f, 0.64f })
        {
            float y = top;
            float lastBottom = top;
            bool fits = true;
            for (int i = 0; i < 5; i++)
            {
                auto& row = rows[i];
                auto item = row.item;
                if (!item)
                    continue;

                if (i == 3)
                    y += ui->sectionGap.y * unit;
                item->position.y = y;
                if (i < 3)
                {
                    item->size.x = right - item->position.x - 24.0f * unit;
                    if (item->size.x < 160.0f * unit)
                        return false;
                    item->fontScale = row.scale * factor;
                    item->fontScaleJ = row.scaleJ * factor;
                }

                item->size.y = float(screen.height);
                item->span->size = item->size;
                Vec2 extent{};
                Measure(item, &extent);
                if (!(extent.y > 0.0f) || (i < 3 && item->position.x + extent.x > right))
                {
                    fits = false;
                    break;
                }
                item->size.y = std::ceil(extent.y + 3.0f * unit);
                lastBottom = y + item->size.y;
                y += std::max(ui->optionGap.y * unit, item->size.y + 7.0f * unit);
            }
            if (fits && lastBottom <= bottom)
                return true;
        }
        return false;
    }

    void __fastcall Render(Layer* ui)
    {
        // The engine generates the glyphs synchronously. Borrow the processed labels only for this draw.
        Row rows[5];
        if (!Arrange(ui, rows))
        {
            for (auto& row : rows)
            {
                if (row.item)
                    row.Restore();
            }
        }
        RenderHook.thiscall(ui);
    }
}

class Interrogation
{
public:
    Interrogation()
    {
        WFP::onInitEvent() += []()
        {
            if (!FixSettings().Bool("MAIN.InterrogationLines"))
                return;

            using namespace InterrogationUI;
            auto pattern = hook::pattern("8B 0D ? ? ? ? 8B 3D ? ? ? ? 8B 71 64 81 C7 A0 01 00 00 80 BE 84 03 00 00 00");
            systems.SetAddress(*pattern.get_first<void**>(8));
            pattern = hook::pattern("0F B7 00 B9 FF FF 00 00 66 3B C1 75 03 33 C0 C3 0F B7 D0 A1 ? ? ? ? 8B 48 08 8B 44 D1 04");
            references.SetAddress(*pattern.get_first<void**>(20));
            pattern = hook::pattern("8B 15 ? ? ? ? 83 BA B8 02 00 00 00 75 6B 80 BE F8 00 00 00 00");
            cases.SetAddress(*pattern.get_first<void**>(2));
            pattern = hook::pattern("8B 0D ? ? ? ? 33 C0 89 04 24 89 44 24 04 88 44 24 08 8B 01 8B 80 90 01 00 00 8D 14 24 52 FF D0 0F 57 C0 0F 2F 46 58");
            engine.SetAddress(*pattern.get_first<void**>(2));
            pattern = hook::pattern("8B 8F AC 01 00 00 8B 15 ? ? ? ? 6A 01 51 52 E8 ? ? ? ? 50 8B C3");
            tables.SetAddress(*pattern.get_first<void**>(8));
            GetString = reinterpret_cast<decltype(GetString)>(injector::GetBranchDestination(pattern.get_first(16)).get<void>());
            getExtents = hook::pattern("51 53 8B 99 D0 00 00 00 55 56 57 8B F0 85 DB 75 1F F3").get_first();
            pattern = hook::pattern("56 8B F1 8B 0D ? ? ? ? 8B 41 74 8B 49 78 3B C1 73 18 8B 15 ? ? ? ? 8D A4 24 00 00 00 00 39 10 74 38");
            RenderHook = safetyhook::create_inline(pattern.get_first(), Render);
        };
    }
} Interrogation;
