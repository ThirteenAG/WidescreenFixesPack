#pragma once

namespace
{
    pcsx2::GameFunction<void()> flushText;
    pcsx2::GameFunction<int(const char16_t*, float, float)> lineCount;
    pcsx2::GameCallback<Print> subtitleCallback;

    pcsx2::GameFunction<Print> bottomPrint;
    pcsx2::GameCallback<Print> caption, title, counter, messagePrint;
    using Token = const char16_t*(const char16_t*, uint32_t*, uint8_t*, uint8_t*);
    pcsx2::GameFunction<Token> parseToken;

    using FontLine = void(uintptr_t, const char16_t*, const char16_t*, float, float, float);
    pcsx2::GameFunction<FontLine> queueLine;
    pcsx2::GameCallback<FontLine> outlineLine;

    void Outline(uintptr_t font, const char16_t* first, const char16_t* last, float x, float y, float spacing)
    {
        auto& offset = *reinterpret_cast<int16_t*>(0x697B30);
        const auto style = *reinterpret_cast<const uint16_t*>(0x697B28);
        const char mode = settings[23].value[0];
        if ((mode != '1' && mode != '2') || offset <= 0 || style > 1)
            return queueLine(font, first, last, x, y, spacing);

        // Match the native shadow state at 2D691C. Submit whole lines so
        // the font bank retains its token handling and capacity checks.
        auto& shadow = *reinterpret_cast<uint8_t*>(0x697B0E);
        auto& ink = *reinterpret_cast<uint32_t*>(0x697AF0);
        auto& originX = *reinterpret_cast<float*>(0x697B00);
        auto& originY = *reinterpret_cast<float*>(0x697B04);
        const auto savedOffset = offset;
        const auto savedInk = ink;
        const auto savedShadow = shadow;
        const float ox = originX, oy = originY;
        const float radius = mode == '1' ? 0.6f : 1.0f;
        constexpr int directions[][2] = {
            {1,0}, {-1,0}, {0,1}, {0,-1}, {1,1}, {1,-1}, {-1,1}, {-1,-1}
        };
        offset = 0;
        shadow = 1;
        std::memcpy(&ink, reinterpret_cast<const void*>(0x697B32), sizeof(ink));
        for (int i = 0; i < (mode == '1' ? 4 : 8); ++i)
        {
            const float dx = directions[i][0] * radius, dy = directions[i][1] * radius;
            originX = ox + dx;
            originY = oy + dy;
            queueLine(font, first, last, x + dx, y + dy, spacing);
        }
        originX = ox;
        originY = oy;
        shadow = savedShadow;
        ink = savedInk;
        queueLine(font, first, last, x, y, spacing);
        offset = savedOffset;
    }

    template<bool Bottom, bool FromBase>
    void RightText(const char16_t* message, float x, float y)
    {
        flushText();
        lowerRight = Bottom;
        upperRight = !Bottom;
        if constexpr (FromBase)
            bottomPrint(message, x, y);
        else
            print(message, x, y);
        flushText();
        lowerRight = upperRight = false;
    }

    void HudMessage(const char16_t* message, float x, float y)
    {
        // Script text can use an arbitrary origin. Read its justification
        // before the font bank breaks it into individual glyphs.
        const bool right = *reinterpret_cast<const uint8_t*>(0x697B0A);
        const bool center = *reinterpret_cast<const uint8_t*>(0x697B09);
        if (!right && !center)
            return print(message, x, y);
        // US 3.00 passes the same Y at 2D80CC and 2D81A4. Lift the
        // heading only when the second line will actually be drawn.
        const auto* big = reinterpret_cast<const char16_t (*)[128]>(0x6982B0);
        if (center && message == big[3] && !big[1][0] && big[4][0])
            y -= 24.0f;
        flushText();
        centeredHud = center;
        lowerRight = right && y >= 224;
        upperRight = right && !lowerRight;
        print(message, x, y);
        flushText();
        lowerRight = upperRight = centeredHud = false;
    }

    void Subtitle(const char16_t* message, float x, float y)
    {
        if (!message || !*message)
            return;
        // Submit earlier HUD text first so wrapping and anchoring a line of
        // dialogue never moves the radar, clock, weapon name or help text.
        flushText();
        const float sx = *reinterpret_cast<float*>(0x697AF4);
        const float sy = *reinterpret_cast<float*>(0x697AF8);
        fontScale(sx * subtitleScale, sy * subtitleScale);
        // Resolve an initial colour before the font engine splits the
        // string into lines. A tag on line one otherwise affects later lines.
        auto& ink = *reinterpret_cast<uint32_t*>(0x697AF0);
        const auto saved = ink;
        if (parseToken && message[0] == '~' && message[1] && message[2] == '~' &&
            (message[1] == 'g' || message[1] == 'r' || message[1] == 'b' ||
             message[1] == 'w' || message[1] == 'y' || message[1] == 'p'))
        {
            uint8_t flash = 0, newline = 0;
            uint32_t color = saved;
            parseToken(message, &color, &flash, &newline);
            ink = color;
            message += 3;
        }
        const int lines = lineCount(message, x, y);
        const float height = 18 * sy * subtitleScale * (lines > 0 ? lines : 1);
        const float bottom = Letterbox() ? 423 : 408;
        if (y + height > bottom)
            y = bottom - height;
        dialogue = true;
        print(message, x, y);
        flushText();
        dialogue = false;
        ink = saved;
        fontScale(sx, sy);
    }

    void InstallSubtitles()
    {
        if (Calls(0x2D64A0, 0x2D6880) && Calls(0x2D663C, 0x2D6880) &&
            Calls(0x2D6AC0, 0x2D6CC0) && queueLine.bind(0x2D6880) == PCSX2_HOOK_OK &&
            outlineLine.bind(Outline) == PCSX2_HOOK_OK)
        {
            injector::MakeCALL(0x2D64A0, outlineLine.address());
            injector::MakeCALL(0x2D663C, outlineLine.address());
        }
        if (!Calls(0x2DC134, 0x2D6250) || !Calls(0x2DC1CC, 0x2D6250) ||
            !Calls(0x2D67CC, 0x2D5F70) || !Calls(0x2DC154, 0x2D5310))
            return;
        if (lineCount.bind(0x2D5F70) != PCSX2_HOOK_OK || subtitleCallback.bind(Subtitle) != PCSX2_HOOK_OK)
            return;
        if (flushText.bind(0x2D5310) != PCSX2_HOOK_OK)
            return;
        if (Calls(0x2D6FE0, 0x2D56E0))
            parseToken.bind(0x2D56E0);
        if (Calls(0x2DAD84, 0x2D67B0) && Calls(0x2DB31C, 0x2D67B0) &&
            bottomPrint.bind(0x2D67B0) == PCSX2_HOOK_OK &&
            caption.bind(RightText<true, true>) == PCSX2_HOOK_OK)
        {
            injector::MakeCALL(0x2DAD84, caption.address());
            injector::MakeCALL(0x2DB31C, caption.address());
        }
        if (Calls(0x2DCF90, 0x2D6250) && Calls(0x2D89E0, 0x2D6250) &&
            title.bind(RightText<true, false>) == PCSX2_HOOK_OK)
        {
            injector::MakeCALL(0x2DCF90, title.address());
            injector::MakeCALL(0x2D89E0, title.address());
        }
        if (messagePrint.bind(HudMessage) == PCSX2_HOOK_OK)
        {
            constexpr uintptr_t sites[] = { 0x2D7F1C, 0x2D80CC, 0x2D81A4, 0x2D84F4, 0x2DBF14, 0x2DCCFC };
            for (auto site : sites)
                if (Calls(site, 0x2D6250))
                    injector::MakeCALL(site, messagePrint.address());
        }
        if (counter.bind(RightText<false, false>) == PCSX2_HOOK_OK)
        {
            constexpr uintptr_t sites[] = { 0x2DB5F0, 0x2DB67C, 0x2DB85C, 0x2DBAFC };
            for (auto site : sites)
                if (Calls(site, 0x2D6250))
                    injector::MakeCALL(site, counter.address());
        }
        injector::MakeCALL(0x2DC134, subtitleCallback.address());
        injector::MakeCALL(0x2DC1CC, subtitleCallback.address());
    }
}
