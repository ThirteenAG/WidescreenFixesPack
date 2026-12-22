#pragma once
#include "Memory.hpp"
#include "Dolphin.hpp"
#include <format>
#include <overlay/DebugPage.hpp>

namespace emulator
{
using CameraControl = asi_debug::FreeCamera;
using Controls = asi_debug::Menu;
using Point = asi_debug::Vector;
inline Point point(Vector p) { return {p.x, p.y, p.z}; }
inline Vector vector(Point p) { return {p.x, p.y, p.z}; }

inline bool safe(const Guest& g)
{
    if (!std::isfinite(g.hours) || !std::isfinite(g.weather) || !std::isfinite(g.speed) ||
        !std::isfinite(g.view.fov) || g.weather < -1 || g.weather > 7) return false;
    if (!g.generation || !g.frame || g.count > capacity || !g.game[0] || g.game[sizeof(g.game)-1] ||
        !pointValid(g.view.position) || !pointValid(g.view.forward) || !pointValid(g.view.up) ||
        !pointValid(g.view.right) || (g.havePlayer && !pointValid(g.player))) return false;
    for (Word i = 0; i < g.count; ++i)
    {
        const auto& r = g.rows[i];
        if (r.kind > Value || r.count > 8 || r.section[sizeof(r.section) - 1] || r.name[sizeof(r.name) - 1] || r.help[sizeof(r.help) - 1] ||
            !std::isfinite(r.value) || !std::isfinite(r.step) || std::abs(r.value) > 1.e8f || !std::isfinite(r.minimum) || !std::isfinite(r.maximum)) return false;
        for (Word j = 0; j < r.count; ++j)
            if (r.choices[j][sizeof(r.choices[j]) - 1]) return false;
    }
    return true;
}

struct Bridge
{
    Link* link{};
    Guest game{};
    Host output{};
    Word read{};
    ULONGLONG discovery{}, lastFrame{}, previous{};
    bool overflow{}, connected{};
    float rollCos{1}, rollSin{}, sign{1};

    void send(Word id, float value = 0, Vector p = {})
    {
        overflow = !push(output, read, {id, value, p});
    }

    void providers()
    {
        const Word caps = game.capabilities;
        Controls::SetTeleport({});
        Controls::SetTime({});
        Controls::SetWeather({});
        Controls::SetSpeed({});
        if (caps & Teleport)
            Controls::SetTeleport({[this](Point& p) { p = point(game.player); return game.havePlayer != 0; },
                [this](const Point& p) { send(Move, 0, vector(p)); }});
        if (caps & Time)
            Controls::SetTime({[this] { return game.hours; }, [this](float h) { send(SetTime, h); }});
        if (caps & Weather)
            Controls::SetWeather({{"Sunny", "Extra sunny", "Cloudy", "Rain", "Fog"},
                [this] { return int(game.weather); }, [this](int i) { send(SetWeather, float(i)); }});
        if (caps & Speed)
            Controls::SetSpeed({[this] { return game.speed; }, [this](float v) { send(SetSpeed, v); }, .25f});
    }

    void rows(asi_overlay::OverlayUI& ui)
    {
        if (dolphin::enabled)
        {
            if (!dolphin::selected)
            {
                ui.Value("Dolphin", "No supported game running");
                return;
            }
            ui.Value("Game", game.game);
        }
        // Fixed views have no camera to replace
        if (dolphin::enabled) CameraControl::available = (game.capabilities & Camera) != 0;
        asi_debug::DrawMenu(ui);
        std::string section;
        bool shown = true;
        for (Word i = 0; i < game.count; ++i)
        {
            auto& row = game.rows[i];
            if (section != row.section)
            {
                section = row.section;
                shown = ui.Section(section.c_str());
            }
            if (!shown) continue;
            auto value = row.value;
            switch (row.kind)
            {
                case Button:
                    if (ui.Button(row.name, row.help, "Apply")) send(row.id);
                    break;
                case Toggle:
                {
                    bool state = value != 0;
                    if (ui.Toggle(row.name, state, row.help)) send(row.id, state ? 1.f : 0.f);
                    break;
                }
                case Slider:
                    // Dolphin pages give a slider its own text, such as a count
                    if (dolphin::enabled && row.count ? ui.Slider(row.name, value, row.minimum, row.maximum, row.step, row.choices[0], row.help)
                                                      : ui.Percent(row.name, value, row.minimum, row.maximum, row.help))
                        send(row.id, row.step > 0 ? std::round(value / row.step) * row.step : value);
                    break;
                case Choice:
                {
                    std::vector<std::string> choices;
                    for (Word j = 0; j < row.count; ++j) choices.emplace_back(row.choices[j]);
                    int index = int(value);
                    if (ui.Combo(row.name, index, choices, row.help)) send(row.id, float(index));
                    break;
                }
                case Value:
                    if (dolphin::enabled && row.count)
                        ui.Value(row.name, row.choices[0], row.help, row.choices[0]);
                    else
                        ui.Value(row.name, std::format("{:g}", value), row.help);
                    break;
            }
        }
        if (overflow) ui.Value("Commands", "Queue full");
    }

    void stop(asi_overlay::Overlay& ui)
    {
        if (connected)
        {
            CameraControl::Set(false);
            if (ui.IsOpen()) ui.SetOpen(false);
        }
        connected = false;
        link = nullptr;
    }

    bool update(asi_overlay::Overlay& ui)
    {
        const auto now = GetTickCount64();
        if (dolphin::enabled)
        {
            auto previousPlugin = dolphin::selected;
            auto found = dolphin::poll(now);
            if (found != link || previousPlugin != dolphin::selected) stop(ui);
            link = found;
        }
        else if (now >= discovery)
        {
            auto found = locate();
            discovery = now + (found ? 250 : 400);
            if (found != link) stop(ui);
            link = found;
        }
        if (!link || !accessible(uintptr_t(link), sizeof(Link)))
        {
            stop(ui);
            return false;
        }
        Guest sample;
        Word beat{};
        if (!readGuest(link, sample, read, beat))
        {
            if (now - lastFrame >= 500) stop(ui);
            return false;
        }
        if (!safe(sample))
        {
            stop(ui);
            return false;
        }
        if (sample.frame != game.frame || (dolphin::enabled && !connected)) lastFrame = now;
        if (!connected || sample.generation != game.generation || sample.frame < game.frame || beat != output.heartbeat ||
            std::strcmp(sample.game, game.game))
        {
            CameraControl::Set(false);
            if (connected && ui.IsOpen()) ui.SetOpen(false);
            if (std::strcmp(sample.game, game.game))
            {
                Controls::Spots().clear();
                if (dolphin::enabled) CameraControl::fov = 0;
            }
            output = {};
            output.write = read;
            output.generation = sample.generation;
            output.heartbeat = beat + 1;
            game = sample;
            providers();
            connected = true;
        }
        if (now - lastFrame >= 500)
        {
            stop(ui);
            return false;
        }
        game = sample;
        if (dolphin::enabled)
        {
            dolphin::camera = (game.capabilities & Camera) != 0;
            if (!dolphin::camera) CameraControl::Set(false);
        }
        const float dt = ui.IsOpen() ? 0.f : std::min(.05f, float(now - previous) * .001f);
        previous = now;
        const auto& pose = game.view;
        Point position = point(pose.position), forward = point(pose.forward);
        Point up = game.capabilities & YUp ? Point{0, 1, 0} : Point{0, 0, 1};
        if (!CameraControl::Active() || !(output.flags & Flying))
        {
            const auto f = forward.Normalized();
            const auto r = f.Cross(up).Normalized();
            const auto u = r.Cross(f);
            const auto native = point(pose.up).Normalized();
            sign = f.Cross(native).Dot(point(pose.right)) < 0 ? -1.f : 1.f;
            rollCos = native.Dot(u);
            rollSin = native.Dot(r);
        }
        output.flags = 0;
        float fov = pose.fov;
        if ((game.capabilities & Camera) &&
            CameraControl::Update(dt, position, forward, up, game.capabilities & Lens ? &fov : nullptr))
        {
            const auto level = forward.Cross(up).Normalized();
            up = (up * rollCos + level * rollSin).Normalized();
            auto right = forward.Cross(up).Normalized() * sign;
            output.view = {vector(position), vector(forward), vector(up), vector(right), fov};
            output.flags |= Flying;
        }
        return true;
    }

    void publish(asi_overlay::Overlay& ui)
    {
        if (!link) return;
        if (ui.IsOpen()) output.flags |= Menu;
        if (ui.BlocksInput() || CameraControl::BlocksGameInput()) output.flags |= Block;
        ++output.heartbeat;
        if (dolphin::enabled && dolphin::selected)
        {
            if (!dolphin::exchange(dolphin::selected, nullptr, &output)) stop(ui);
        }
        else if (!writeHost(link, output)) stop(ui);
    }
};
inline Bridge bridge;
}

