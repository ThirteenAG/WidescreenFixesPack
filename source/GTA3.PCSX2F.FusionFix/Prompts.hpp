#pragma once
#include "Icons.hpp"

namespace controls
{
    // This build stores button names and single-character pad glyphs directly in the text.
    enum Button { Cross, Square, Triangle, Circle, L1, R1, L2, R2, L3, R3, Select, Start, ButtonCount };
    constexpr const char* padNames[][ButtonCount] = {
        { "/", "^", "\"", "|", "L1", "R1", "L2", "R2", "L3", "R3", "SELECT", "START" },
        { "A", "X", "Y", "B", "LB", "RB", "LT", "RT", "LS", "RS", "BACK", "START" },
        { "B", "Y", "X", "A", "L", "R", "ZL", "ZR", "LS", "RS", "MINUS", "PLUS" }
    };
    constexpr Button layout[][ButtonCount] = {
        { Cross, Square, Triangle, R2, Circle, L2, L1, R1, L3, R3, Select, Start },
        { R2, L2, Triangle, Circle, Square, Cross, L1, R1, L3, R3, Select, Start }
    };
    constexpr Action prompts[][ButtonCount] = {
        { Action::Sprint, Action::Jump, Action::EnterVehicle, Action::Attack, Action::ActionCount,
          Action::Aim, Action::PrevWeapon, Action::NextWeapon, Action::ActionCount, Action::LookBehind, Action::Camera, Action::ActionCount },
        { Action::Accelerate, Action::Brake, Action::EnterVehicle, Action::VehicleFire, Action::NextRadio,
          Action::Handbrake, Action::LookLeft, Action::LookRight, Action::Horn, Action::Mission, Action::Camera, Action::ActionCount }
    };
    int family;

    using Setup = void(uintptr_t, int);
    pcsx2::GameFunction<Setup> vehicleLabels, footLabels;
    pcsx2::GameCallback<Setup> vehicleCallback, footCallback;
    const uint16_t* labels[2][16];

    template<bool car>
    void Diagram(uintptr_t page, int config)
    {
        if constexpr (car)
            vehicleLabels(page, config);
        else
            footLabels(page, config);
        if (!page || config || *reinterpret_cast<unsigned*>(page + 0x118) != (car ? 16 : 15))
            return;

        // CMenuPictureAndText stores a text pointer in each 32-byte callout.
        // Reorder only those pointers, leaving the diagram's endpoints intact.
        constexpr unsigned remap[][16] = {
            { 7, 0, 2, 3, 4, 5, 10, 6, 8, 9, 1, 11, 12, 13, 14 },
            { 10, 0, 2, 3, 4, 5, 6, 7, 13, 8, 1, 11, 12, 9, 14, 15 }
        };
        auto row = [page](unsigned i) -> const uint16_t*&
        {
            return *reinterpret_cast<const uint16_t**>(page + 0x128 + i * 32);
        };
        for (unsigned i = 0; i < (car ? 16 : 15); ++i)
            labels[car][i] = row(i);
        if (modern)
        {
            for (unsigned i = 0; i < (car ? 16 : 15); ++i)
                row(i) = labels[car][remap[car][i]];
        }
    }

    bool Starts(const uint16_t* text, const char* token)
    {
        while (*token)
            if (*text++ != *token++)
                return false;
        return true;
    }

    const uint16_t* Prompt(const uint16_t* text, bool menu)
    {
        icons::count = icons::next = 0;
        if (icons::bindingKey)
        {
            auto key = icons::bindingKey;
            icons::bindingKey = 0;
            if (icons::Key(key))
            {
                static const uint16_t placeholder[] = { '_', 0 };
                return placeholder;
            }
        }
        if (!text || (!menu && text != *reinterpret_cast<const uint16_t**>(0x416BC4)))
            return text;
        static uint16_t buffer[512];
        unsigned used = 0;
        bool mapped = !menu && !*reinterpret_cast<uint16_t*>(pad + 0x52);
        unsigned type = family == 2 ? 0 : family == 3 ? 2 : 1;
        if (menu && !*reinterpret_cast<uint16_t*>(pad + 0x52))
        {
            constexpr Button callouts[][16] = {
                { L2, L1, ButtonCount, ButtonCount, Select, ButtonCount, R2, R1, Square, Triangle, Circle, Cross, ButtonCount, R3, ButtonCount, ButtonCount },
                { L2, L1, ButtonCount, ButtonCount, L3, Select, ButtonCount, ButtonCount, R2, R1, Square, Triangle, Circle, Cross, ButtonCount, R3 }
            };
            for (unsigned car = 0; car < 2 && !used; ++car)
            {
                for (unsigned j = 0; j < 16; ++j)
                {
                    if (text != labels[car][j] || callouts[car][j] == ButtonCount)
                        continue;
                    auto b = callouts[car][j];
                    if (icons::Pad(type, modern ? layout[car][b] : b))
                    {
                        buffer[used++] = '_';
                        buffer[used++] = ' ';
                    }
                }
            }
        }
        for (auto current = text; *current; ++current)
        {
            unsigned i = 0;
            for (; i < ButtonCount; ++i)
            {
                const char* token = padNames[0][i];
                if (!Starts(current, token))
                    continue;
                auto end = current + std::strlen(token);
                // FEC callouts put the button in parentheses. FEDS uses
                // "L1,R1-CHANGE ..." without spaces between the labels.
                const bool compact = menu && ((i == L1 && current == text && Starts(end, ",R1-")) ||
                    (i == R1 && current - text == 3 && Starts(text, "L1,") && *end == '-'));
                const bool boundary = current == text || current[-1] == ' ' || current[-1] == '~' ||
                    (menu && current[-1] == '(');
                if (compact || (boundary && (Starts(end, " button") || Starts(end, " BUTTON") ||
                    Starts(end, "~w~") || (menu && current == text && *end == ' '))))
                    break;
            }
            if (used >= 480)
                return text;
            if (i == ButtonCount)
            {
                buffer[used++] = *current;
                continue;
            }
            const char* result = padNames[type][mapped && modern ? layout[inVehicle][i] : i];
            char key[24];
            bool picture = false;
            if (mapped && pc && keyboard && prompts[inVehicle][i] != Action::ActionCount)
            {
                auto action = prompts[inVehicle][i];
                if (sniper && (i == Cross || i == Square))
                    action = i == Cross ? Action::ZoomOut : Action::ZoomIn;
                picture = icons::Key(bindings.primary(action));
                keys::KeyText(bindings.primary(action), key);
                if (*key)
                    result = key;
            }
            else
                picture = icons::Pad(type, mapped && modern ? layout[inVehicle][i] : i);
            if (picture)
                result = "_";
            current += std::strlen(padNames[0][i]) - 1;
            while (*result)
                buffer[used++] = *result++;
        }
        buffer[used] = 0;
        return buffer;
    }
}
