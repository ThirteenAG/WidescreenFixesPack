module;

#include <stdafx.h>
#include "overlay/OverlayD3D9.hpp"

export module PartnerMoves;

// The moves of GroundMoves between the two players of an online session.
//
// The game's packets begin with a dword: the sender's member number in bits 4-6 and a category in bits 7-11. The game
// knows categories 1 to 8 and drops a packet of any other one after reading that dword. The messages here have a
// category of their own and go through the game's own send function, in order with its other packets, so a game
// without the fix passes over them.
//
// Moves are only sent, played and allowed while both sides have announced that they can show them: each hello carries
// a number of its sender's choice, and the other side gives it back in everything it sends. A side that hears nothing
// after a few hellos stays silent until the other one says hello. Not in versus matches and with more than two players.
//
// Everything received is checked before use: length, sender, version, the returned number, ranges and order.

export namespace PartnerMoves
{
    struct Step
    {
        uint8_t state = 0;  // 0: no move
        uint8_t move = 0;
        bool aim = false;   // the arms aim
        float frame = 0.0f;
        float rate = 1.0f;
        float direction = 0.0f;
        float yaw = 0.0f;
        float position[3] = {};
    };
}

namespace
{
    using PartnerMoves::Step;

    constexpr uint32_t NetOwn = 0x58;       // the member number of this machine
    constexpr uint32_t NetMembers = 0x60;   // 16 entries, their first dword is 1 for a member
    constexpr uint32_t NetMemberSize = 0x70;
    constexpr uint32_t NetMemberCount = 16;
    constexpr uint32_t StateMode = 0x58;
    constexpr uint32_t StateOnline = 0x56C;
    constexpr uint32_t ModeVersus = 1;

    constexpr uint32_t Category = 27;
    constexpr uint32_t Magic = 0x564D4646;
    constexpr uint8_t Version = 1;
    constexpr double HelloInterval = 3.0;
    constexpr double HelloTimeout = 12.0;
    constexpr int HelloTries = 5;

    enum Kind : uint8_t { Hello, Move };

    struct Packet
    {
        uint32_t header;
        uint32_t magic;
        uint8_t version;
        uint8_t kind;
        uint16_t sequence;
        uint32_t token;     // the sender's
        uint32_t echo;      // the receiver's, 0 while it isn't known
        uint8_t ready;
        uint8_t state;
        uint8_t move;
        uint8_t aim;
        float frame, rate, direction, yaw;
        float position[3];
    };
    static_assert(sizeof(Packet) == 52);

    template<typename T> T& Field(uintptr_t base, uint32_t offset) { return *reinterpret_cast<T*>(base + offset); }

    GameRef<uintptr_t> Session;
    GameRef<uintptr_t> Net;
    using SendFn = void(__fastcall*)(uintptr_t net, void* edx, const void* data, int size);
    SendFn SendPacket = nullptr;

    double Now()
    {
        static LARGE_INTEGER freq{};
        if (!freq.QuadPart)
            QueryPerformanceFrequency(&freq);
        LARGE_INTEGER c;
        QueryPerformanceCounter(&c);
        return double(c.QuadPart) / double(freq.QuadPart);
    }

    // Packets arrive in the session's update and wait here for the players'
    struct Arrived
    {
        Packet packet;
        double time;
    };
    std::mutex InboxMutex;
    std::vector<Arrived> Inbox;
    std::atomic<bool> Listening{ false };

    struct Link
    {
        int own = -1, partner = -1;
        bool ready = false;         // what this side last said
        bool partnerReady = false;
        uint32_t token = 0, partnerToken = 0;
        bool known = false;         // the partner gave our number back
        int tries = 0;
        double helloSent = -100.0, helloHeard = -100.0;
        uint16_t sent = 0, received = 0;
        bool anyReceived = false;
        Step step;
        double stepTime = -100.0;
        uint32_t stepCount = 0;
        uint32_t dropped = 0;
    };
    Link Partner;
    double LastTick = -100.0;

    // The other one of exactly two members, outside versus; -1 without one
    int PartnerMember(int& own)
    {
        const auto session = Session.get(), net = Net.get();
        const auto state = session ? Field<uintptr_t>(session, 0x1042C) : 0;
        if (!state || !net || !Field<uint8_t>(state, StateOnline) || Field<uint32_t>(state, StateMode) == ModeVersus)
            return -1;
        own = Field<int8_t>(net, NetOwn);
        int partner = -1;
        for (int i = 0; i < int(NetMemberCount); i++)
        {
            if (i == own || Field<uint32_t>(net, NetMembers + i * NetMemberSize) != 1)
                continue;
            if (partner >= 0)
                return -1;
            partner = i;
        }
        return own >= 0 && own < 8 && partner < 8 ? partner : -1;
    }

    void Send(Kind kind, const Step& step)
    {
        Packet p{};
        p.header = Category << 7 | uint32_t(Partner.own & 7) << 4;
        p.magic = Magic;
        p.version = Version;
        p.kind = kind;
        p.sequence = ++Partner.sent;
        p.token = Partner.token;
        p.echo = Partner.partnerToken;
        p.ready = Partner.ready;
        p.state = step.state;
        p.move = step.move;
        p.aim = step.aim;
        p.frame = step.frame;
        p.rate = step.rate;
        p.direction = step.direction;
        p.yaw = step.yaw;
        std::copy(std::begin(step.position), std::end(step.position), p.position);
        SendPacket(Net.get(), nullptr, &p, sizeof(p));
    }

    void SayHello(double now)
    {
        Partner.helloSent = now;
        Send(Kind::Hello, {});
    }

    bool InRange(float value, float low, float high)
    {
        return value >= low && value <= high; // false for a NaN
    }

    bool Valid(const Packet& p)
    {
        return InRange(p.frame, 0.0f, 2000.0f) && InRange(p.rate, 0.1f, 4.0f) && InRange(p.direction, -7.0f, 7.0f) &&
            InRange(p.yaw, -7.0f, 7.0f) && InRange(p.position[0], -1e6f, 1e6f) && InRange(p.position[1], -1e6f, 1e6f) &&
            InRange(p.position[2], -1e6f, 1e6f) && p.aim <= 1;
    }

    void Take(const Arrived& arrived, double now)
    {
        const auto& p = arrived.packet;
        auto& l = Partner;
        const bool order = !l.anyReceived || p.token != l.partnerToken || int16_t(p.sequence - l.received) > 0;
        if (int(p.header >> 4 & 7) != l.partner || p.version != Version || p.kind > Kind::Move || !p.token || p.ready > 1 || !order)
        {
            l.dropped++;
            return;
        }
        if (p.kind == Kind::Move)
        {
            if (!l.known || p.token != l.partnerToken || p.echo != l.token || !Valid(p))
            {
                l.dropped++;
                return;
            }
            l.received = p.sequence;
            l.step = { p.state, p.move, p.aim != 0, p.frame, p.rate, p.direction, p.yaw, { p.position[0], p.position[1], p.position[2] } };
            l.stepTime = arrived.time;
            l.stepCount++;
            return;
        }

        const bool news = p.token != l.partnerToken || (p.ready != 0) != l.partnerReady;
        if (p.token != l.partnerToken)
            l.step = {};
        l.anyReceived = true;
        l.received = p.sequence;
        l.partnerToken = p.token;
        l.partnerReady = p.ready != 0;
        l.known = p.echo == l.token;
        l.helloHeard = now;
        if (l.ready && l.partnerReady && (news || !l.known))
            SayHello(now);
    }
}

export namespace PartnerMoves
{
    // Every frame: keeps the agreement with the partner's side. "ready": this side can show the moves
    void Tick(bool ready)
    {
        if (!ready && !Partner.ready)
            return;
        const double now = Now();
        int own = -1;
        const int partner = PartnerMember(own);
        if (partner != Partner.partner || own != Partner.own)
        {
            Partner = {};
            Partner.own = own;
            Partner.partner = partner;
            LARGE_INTEGER c;
            QueryPerformanceCounter(&c);
            Partner.token = uint32_t(c.QuadPart) | 1;
            std::lock_guard lock(InboxMutex);
            Inbox.clear();
        }
        // After a loading screen the other side may only now be able to answer
        if (now - LastTick > 2.0)
            Partner.tries = 0;
        LastTick = now;
        Listening = ready && partner >= 0;
        if (partner < 0)
        {
            Partner.ready = false;
            return;
        }

        if (ready != Partner.ready)
        {
            Partner.ready = ready;
            Partner.tries = 0;
            Partner.step = {};
            // The setting was switched off: only a side that knows of the fix hears of it
            if (ready || Partner.partnerToken)
                SayHello(now);
            if (!ready)
            {
                const int member = Partner.partner, self = Partner.own;
                Partner = {};
                Partner.partner = member;
                Partner.own = self;
                Partner.token = uint32_t(now * 1000.0) | 1;
                return;
            }
        }

        std::vector<Arrived> arrived;
        {
            std::lock_guard lock(InboxMutex);
            arrived.swap(Inbox);
        }
        for (auto& a : arrived)
            Take(a, now);

        if (now - Partner.helloHeard > HelloTimeout)
        {
            Partner.known = Partner.partnerReady = false;
            Partner.step = {};
        }
        if (now - Partner.helloSent > HelloInterval && (Partner.partnerReady || Partner.tries < HelloTries))
        {
            Partner.tries++;
            SayHello(now);
        }
    }

    // Both sides show the moves
    bool Connected()
    {
        return Partner.partner >= 0 && Partner.ready && Partner.partnerReady && Partner.known;
    }

    void SendStep(const Step& step)
    {
        if (Connected())
            Send(Kind::Move, step);
    }

    // The partner's side knows of this one: it hears of it when the setting is switched off
    bool Announced()
    {
        return Partner.ready;
    }

    // The partner's last step, with a number that changes with each one; nothing when none came for a second
    const Step* Received(uint32_t& count)
    {
        if (!Connected() || !Partner.stepCount || Now() - Partner.stepTime > 1.0)
            return nullptr;
        count = Partner.stepCount;
        return &Partner.step;
    }

    void Init()
    {
        Session.SetAddress(*hook::pattern("33 FF 8B F1 89 BE EC 2D 00 00 A1 ? ? ? ?").get_first<uintptr_t*>(11));
        Net.SetAddress(*hook::pattern("6A 00 6A 05 51 8B 0D ? ? ? ? E8").get_first<uintptr_t*>(7));
        SendPacket = (SendFn)hook::pattern("56 8B F1 E8 ? ? ? ? 84 C0 74 51 80 7E 1C 00 75 09").get_first();

        // A packet of the session, on its way to the game's own handling (ebx = data; on the stack: member, size)
        static auto PacketHook = safetyhook::create_mid(hook::pattern("0F BE 44 24 28 53 50 8B CE E8").get_first(), [](SafetyHookContext& regs)
        {
            if (!Listening || Field<int32_t>(regs.esp, 0x30) != int32_t(sizeof(Packet)))
                return;
            Arrived a{};
            std::memcpy(&a.packet, reinterpret_cast<void*>(regs.ebx), sizeof(Packet));
            if ((a.packet.header >> 7 & 0x1F) != Category || a.packet.magic != Magic || Field<uint8_t>(regs.esp, 0x28) != (a.packet.header >> 4 & 7))
                return;
            a.time = Now();
            std::lock_guard lock(InboxMutex);
            if (Inbox.size() < 64)
                Inbox.push_back(a);
        });

        if constexpr (WFP::DeveloperOverlay)
        {
            asi_overlay::Overlay::AddPage("Debug", "Partner's moves", [](asi_overlay::OverlayUI& ui)
            {
                const auto& l = Partner;
                ui.Value("Partner", l.partner < 0 ? "None" : Connected() ? "Moves on" : l.partnerToken ? "Waiting" : "No answer");
                ui.Value("Hellos sent", std::to_string(l.tries));
                ui.Value("Steps received", std::to_string(l.stepCount));
                ui.Value("Messages dropped", std::to_string(l.dropped));
                ui.Value("Last step", std::to_string(l.step.state) + " / " + std::to_string(l.step.move) + " at frame " + std::to_string(int(l.step.frame)));
            });
        }
    }
}
