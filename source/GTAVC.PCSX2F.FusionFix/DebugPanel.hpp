#pragma once

// Standalone Debug builds can run on a host without a DebugLink consumer.
// Prefer the shared developer overlay whenever a host is connected.
namespace vc::debug
{
    namespace panel
    {
        bool installed, visible;
        int tab, line;
        constexpr const char* tabs[] = { "Player", "Vehicles", "World", "Missions" };
        constexpr int lengths[] = { 7, 8, 8, 3 };
        constexpr const char* skies[] = { "Sunny", "Extra sunny", "Cloudy", "Rain", "Fog" };
        constexpr const char* world[] = { "Clock", "Weather", "Game speed", "Hide HUD",
            "Store position", "Return to position", "Free camera", "Move to camera" };
        Vector saved{};
        bool haveSaved;
        Controller previous{};
        console::Input keys;
        pcsx2::GameCallback<void()> hook;
        float yaw, pitch;
        const char* feedback = "";

        void Fly()
        {
            localCamera = !localCamera;
            if (!localCamera) return;
            freeView = *reinterpret_cast<const Matrix*>(0x5BAF10);
            const auto v = freeView.up.v; // RW camera forward is the second axis in VC.
            yaw = std::atan2(v.y, v.x);
            pitch = std::asin(camera::orbit.clamp(v.z, -1, 1));
        }

        void MoveView()
        {
            yaw -= keys.mouse.x * 0.002f;
            pitch = camera::orbit.clamp(pitch - keys.mouse.y * 0.002f, -1.54f, 1.54f);
            float c = std::cos(yaw), s = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
            freeView.right.v = { -s, c, 0 };
            freeView.up.v = { c*cp, s*cp, sp };
            freeView.forward.v = { -c*sp, -s*sp, cp };
            const float speed = keys.held(16) ? 0.9f : 0.18f;
            const float along = keys.axis('S','W',1) * speed;
            const float side = keys.axis('A','D',1) * speed;
            auto& p = freeView.position.v;
            p.x += along*c*cp - side*s;
            p.y += along*s*cp + side*c;
            p.z += along*sp + keys.axis('Q','E',1)*speed;
        }

        bool Change(int delta, bool confirm)
        {
            auto& g = WFPDebugLink.guest;
            if (tab < 2)
            {
                if (!confirm) return false;
                return Dispatch({tab && line ? 13u + unsigned(line) : g.rows[tab ? 7 : line].id, 0, {}});
            }
            if (tab == 3)
            {
                if (!launchRow) return false;
                if (line == 2) return confirm && Dispatch({111, 0, {}});
                int n = (int(selection) + (line ? 1 : 8)*delta + int(missionCount)) % int(missionCount);
                return MissionCommand({120u + unsigned(n / 8), float(n % 8), {}});
            }
            switch (line)
            {
            case 0:
            {
                int t = int(g.hours*60 + .5f) + (keys.held(16) ? 60 : 1)*delta;
                return Dispatch({SetTime, ((t + 1440) % 1440 + .1f)/60, {}});
            }
            case 1: return Dispatch({SetWeather, float((int(g.weather) + delta + 5)%5), {}});
            case 2: return Dispatch({SetSpeed, camera::orbit.clamp(g.speed + delta*.25f, .25f, 4), {}});
            case 3: return MissionCommand({110, hideHud ? 0.f : 1.f, {}});
            case 4:
                if (!confirm || !g.havePlayer) return false;
                saved = g.player;
                return haveSaved = true;
            case 5: return confirm && haveSaved && Dispatch({Move, 0, saved});
            case 6:
                if (!confirm) return false;
                Fly();
                visible = false;
                return true;
            case 7: return confirm && localCamera && Dispatch({Move, 0, freeView.position.v});
            }
            return false;
        }

        void Text(const char* label, float x, float y, uint32_t color, float size)
        {
            char16_t wide[80]{};
            for (int i = 0; i < 79 && label[i]; ++i)
                wide[i] = label[i] >= 32 && label[i] <= 126 ? label[i] : ' ';
            *reinterpret_cast<uint32_t*>(0x697AF0) = color;
            fontScale(size, size * 1.35f);
            print(wide, x, y);
        }

        void Draw()
        {
            flushText();
            if (!visible || !playing) return;
            const auto& g = WFPDebugLink.guest;
            uint8_t font[0x50];
            auto* state = reinterpret_cast<uint8_t*>(0x697AF0);
            std::memcpy(font, state, sizeof(font));
            dialogue = true;
            const console::Rect box{ 70, 386, 570, 54 };
            const uint32_t backdrop = 0xEE271626;
            rectangle(&box, &backdrop);
            *reinterpret_cast<float*>(0x697AFC) = 0;
            *reinterpret_cast<float*>(0x697B1C) = 620;
            std::memset(state + 0x18, 0, 7);
            state[0x1D] = 1;
            *reinterpret_cast<uint16_t*>(0x697B28) = 1;
            state[0x3A] = 0;
            *reinterpret_cast<uint16_t*>(0x697B30) = 0;
            constexpr uint32_t pink = 0xFFCC83FF, blue = 0xFFFFE078, white = 0xFFFFFFFF;
            char buf[80];
            std::snprintf(buf, sizeof(buf), "DEBUG    %s    %d / 4", tabs[tab], tab + 1);
            Text(buf, 92, 63, pink, .73f);
            for (int i = 0; i < lengths[tab]; ++i)
            {
                const float y = 104 + i*25;
                const auto color = line == i ? blue : white;
                if (line == i) Text(">", 87, y, blue, .5f);
                if (tab < 2)
                    Text(tab && i ? vehicles[i-1].name : g.rows[tab ? 7 : i].name, 109, y, color, .53f);
                else if (tab == 2)
                {
                    Text(world[i], 109, y, color, .53f);
                    const int t = int(g.hours*60 + .5f);
                    buf[0] = 0;
                    if (i == 0) std::snprintf(buf, sizeof(buf), "%02d:%02d", t/60, t%60);
                    if (i == 1 && g.weather >= 0 && g.weather < 5) label(buf, skies[int(g.weather)]);
                    if (i == 2) std::snprintf(buf, sizeof(buf), "%d%%", int(g.speed*100));
                    if (i == 3) label(buf, hideHud ? "On" : "Off");
                    if (i == 5) label(buf, haveSaved ? "Stored" : "Empty");
                    if (i == 6) label(buf, localCamera ? "On" : "Off");
                    if (*buf) Text(buf, 374, y, color, .53f);
                }
                else
                {
                    if (i == 0) std::snprintf(buf, sizeof(buf), "Group %u / 9", selection / 8 + 1);
                    if (i == 1) std::snprintf(buf, sizeof(buf), "%u   %s", selection + 1, missions[selection].title);
                    if (i == 2) label(buf, launchRow ? "Start mission" : "Unavailable");
                    Text(buf, 109, y, color, .53f);
                }
            }
            if (tab == 3 && launchRow) Text(g.rows[launchRow].help, 93, 220, pink, .40f);
            Text(feedback, 93, 307, blue, .46f);
            Text("Tab   Next page      Arrows   Select      Enter   Apply", 93, 333, white, .39f);
            Text("Ctrl F10   Close      Ctrl B   Free camera", 93, 355, pink, .39f);
            flushText();
            dialogue = false;
            std::memcpy(state, font, sizeof(font));
        }
    }

    bool LocalInput(bool reset)
    {
        using namespace panel;
        const bool captured = visible || localCamera;
        const auto now = *reinterpret_cast<const Controller*>(pad);
        const auto old = previous;
        previous = now;
        if (!installed || !playing || receiver.live || reset)
        {
            visible = localCamera = false;
            return captured;
        }
        // Only consume legacy mouse deltas once the guest owns input.
        if (captured)
            keys.sample(KeyboardState[0], reinterpret_cast<console::Mouse&>(MouseState[0]), MouseStateV2, MouseStateV3);
        else
            keys.sampleKeys(KeyboardState[0]);
        if (keys.held(17) && keys.pressed(121))
        {
            visible = !visible;
            feedback = "";
            return true;
        }
        if (keys.held(17) && keys.pressed('B'))
        {
            Fly();
            visible = false;
            return true;
        }
        if (!visible)
        {
            if (localCamera) MoveView();
            return localCamera;
        }
        if (keys.pressed(27) || (now.triangle && !old.triangle)) visible = false;
        else if (keys.pressed(9) || (now.r1 && !old.r1) || (now.l1 && !old.l1))
        {
            tab = (tab + (now.l1 || keys.held(16) ? 3 : 1)) % 4;
            line = 0;
            feedback = "";
        }
        else
        {
            const bool down = keys.pressed(40) || (now.down && !old.down) || keys.mouse.wheelDown;
            const bool up = keys.pressed(38) || (now.up && !old.up) || keys.mouse.wheelUp;
            const bool enter = keys.pressed(13) || (now.cross && !old.cross) || (keys.mouse.left && !keys.previousMouse.left);
            const bool next = keys.pressed(39) || (now.right && !old.right);
            const bool prev = keys.pressed(37) || (now.left && !old.left);
            if (up || down)
            {
                line = (line + (down ? 1 : -1) + lengths[tab]) % lengths[tab];
                feedback = "";
            }
            else if (enter || next || prev)
                feedback = Change(prev ? -1 : 1, enter) ? "Applied" : "Unavailable";
        }
        return true;
    }

    void InstallPanel()
    {
        if (print && fontScale && rectangle && flushText && Calls(0x277B58, 0x2D5310) &&
            panel::hook.bind(panel::Draw) == PCSX2_HOOK_OK)
        {
            injector::MakeCALL(0x277B58, panel::hook.address());
            panel::installed = true;
        }
    }
}
