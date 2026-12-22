#pragma once

// The plugin's page in the developer overlay (Emulator.DebugOverlay), Debug builds only (ASI_OVERLAY). A thread reads the
// running game's values from the emulated memory into the mailbox the overlay polls, and applies what the overlay sends:
// moving the player, the free camera, the rows' buttons and choices. The overlay draws the page from that.
#ifdef ASI_OVERLAY
#include <dolphin/dolphin.h>
#include "Shared/Console/Debug/DolphinLink.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <thread>

namespace DolphinOverlay
{
    using namespace emu_debug;

    inline DolphinMailbox mailbox;
    // The module is loaded also when none of the plugin's settings needs it
    inline std::atomic<bool> moduleWanted;
    // The emulation runs without its speed limit
    inline std::atomic<bool> unlimited;

    // The rows every page ends with
    enum CommonRow : Word
    {
        EmulationSpeedRow = 900,
        LastDoorRow,
    };

    // The rest of the text stays zero: the overlay refuses text without its end in the field
    template <size_t Size>
    void Copy(char (&field)[Size], const char* text)
    {
        std::memset(field, 0, Size);
        for (size_t i = 0; i + 1 < Size && text[i]; ++i)
            field[i] = text[i];
    }

    inline Row& AddRow(Guest& guest, Word id, Kind kind, const char* section, const char* name, const char* help = "")
    {
        auto& row = guest.rows[guest.count < capacity ? guest.count++ : capacity - 1];
        row = {};
        row.id = id;
        row.kind = kind;
        Copy(row.section, section);
        Copy(row.name, name);
        Copy(row.help, help);
        return row;
    }

    // A value shown as text, at most 19 characters, which can be copied
    inline void AddText(Guest& guest, Word id, const char* section, const char* name, const std::string& text, const char* help = "")
    {
        auto& row = AddRow(guest, id, Value, section, name, help);
        row.count = 1;
        Copy(row.choices[0], text.c_str());
    }

    inline void AddButton(Guest& guest, Word id, const char* section, const char* name, const char* help = "")
    {
        AddRow(guest, id, Button, section, name, help);
    }

    inline void AddChoice(Guest& guest, Word id, const char* section, const char* name, std::initializer_list<const char*> names, int index,
        const char* help = "")
    {
        auto& row = AddRow(guest, id, Choice, section, name, help);
        for (auto choice : names)
        {
            if (row.count < 8)
                Copy(row.choices[row.count++], choice);
        }
        row.value = float(index);
        row.maximum = float(row.count - 1);
        row.step = 1.0f;
    }

    // A whole number the overlay changes with a slider, shown as the number
    inline void AddCount(Guest& guest, Word id, const char* section, const char* name, int value, int maximum, const char* help = "")
    {
        auto& row = AddRow(guest, id, Slider, section, name, help);
        row.value = float(value);
        row.maximum = float(maximum);
        row.step = 1.0f;
        row.count = 1;
        Copy(row.choices[0], std::to_string(value).c_str());
    }

    // An item's name from a table in the game's order, "Other" for the numbers past it and for its unused entries
    template <size_t Size>
    const char* ItemName(const char* const (&names)[Size], uint32_t id)
    {
        return id < Size && names[id] ? names[id] : "Other";
    }

    // In the console's main memory, 24 MB
    inline bool IsGameAddress(uint32_t address)
    {
        return address >= 0x80000000 && address < 0x81800000;
    }

    // Big-endian values in the emulated memory
    template <typename T>
    T Read(uint32_t address)
    {
        return bigEndian(*Dolphin::Pointer<T>(address));
    }

    template <typename T>
    void Write(uint32_t address, T value)
    {
        *Dolphin::Pointer<T>(address) = bigEndian(value);
    }

    inline std::string Percent(int value, int full)
    {
        // Below zero while the player dies
        value = (std::max)(value, 0);
        char text[32];
        snprintf(text, sizeof(text), "%d%% (%d of %d)", full > 0 ? value * 100 / full : 0, value, full);
        return text;
    }

    // The emulated memory can go away while it is used (the emulation stops)
    template <typename Function>
    bool Guarded(Function& function)
    {
        __try
        {
            return function();
        }
        __except ((GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION) ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            return false;
        }
    }

    class Page
    {
    public:
        // Whether one of the plugin's discs runs
        virtual bool Detect() = 0;
        // Fills the page: the game's name, what it supports, the player, the camera and the rows. Many times a second
        // while one of the discs runs.
        virtual void Publish(Guest& guest) = 0;
        // A command of the overlay: Move to a point, or a row's id with its value
        virtual void Apply(const Command& command) = 0;
        // The free camera's view while it flies, nullptr when it doesn't
        virtual void Fly(const Pose*) {}
        // 1 while the game loads the next room, 0 while it doesn't, -1 when that isn't known
        virtual int Loading() { return -1; }
        // Nothing is known about the running game any more
        virtual void Forget() {}

        // Starts the thread. The page is never destroyed.
        void Start()
        {
            std::thread([this]() { Run(); }).detach();
        }

    private:
        Word generation = 0;
        Word beat = 0;
        ULONGLONG beatTime = 0;
        ULONGLONG doorStart = 0;
        float lastDoor = -1.0f;
        bool running = false;
        bool loading = false;

        void AddCommonRows(Guest& guest)
        {
            const int now = Loading();
            const auto time = GetTickCount64();
            if (now == 1 && !loading)
                doorStart = time;
            if (now != 1 && loading)
                lastDoor = float(time - doorStart) / 1000.0f;
            loading = now == 1;
            char text[32];
            if (now < 0)
                snprintf(text, sizeof(text), "Needs door skip");
            else if (loading)
                snprintf(text, sizeof(text), "Loading");
            else if (lastDoor < 0.0f)
                snprintf(text, sizeof(text), "No door yet");
            else
                snprintf(text, sizeof(text), "%.2f seconds", lastDoor);
            AddText(guest, LastDoorRow, "Doors", "Last door", text, "From the door's start to the next room.");
            AddChoice(guest, EmulationSpeedRow, "Emulation", "Emulation speed", { "Normal", "Unlimited" }, unlimited ? 1 : 0,
                "Unlimited runs the game as fast as the computer can.");
        }

        void Stop()
        {
            {
                std::lock_guard lock(mailbox.mutex);
                mailbox.link.guest.frame = 0;
            }
            if (unlimited)
            {
                unlimited = false;
                Dolphin::SetSpeedLimitDisabled(false);
            }
            loading = false;
            lastDoor = -1.0f;
            running = false;
            Forget();
        }

        void ApplyCommon(const Command& command)
        {
            if (command.id == EmulationSpeedRow)
            {
                unlimited = command.value >= 0.5f;
                Dolphin::SetSpeedLimitDisabled(unlimited);
            }
            else
                Apply(command);
        }

        void Pass()
        {
            Guest guest{};
            auto publish = [&]()
            {
                if (!Dolphin::MemoryValid() || !Detect())
                    return false;
                Publish(guest);
                AddCommonRows(guest);
                return true;
            };
            if (!Guarded(publish))
            {
                if (running)
                    Stop();
                return;
            }
            if (!running)
            {
                running = true;
                ++generation;
            }

            // The overlay's commands since the last pass
            Host host;
            Word read;
            {
                std::lock_guard lock(mailbox.mutex);
                guest.generation = generation;
                guest.frame = mailbox.link.guest.frame + 1;
                if (!guest.frame)
                    guest.frame = 1;
                mailbox.link.guest = guest;
                host = mailbox.link.host;
                read = mailbox.link.read;
                if (host.generation == generation)
                    mailbox.link.read = host.write;
            }
            const auto time = GetTickCount64();
            if (host.generation == generation && host.heartbeat != beat)
            {
                beat = host.heartbeat;
                beatTime = time;
            }
            const bool live = host.generation == generation && time - beatTime < 500;
            auto apply = [&]()
            {
                if (host.generation == generation)
                {
                    if (host.write - read > depth)
                        read = host.write - depth;
                    for (; read != host.write; ++read)
                        ApplyCommon(host.commands[read % depth]);
                }
                Fly(live && (host.flags & Flying) ? &host.view : nullptr);
                return true;
            };
            Guarded(apply);
            if (unlimited)
                Dolphin::SetSpeedLimitDisabled(true);
        }

        void Run()
        {
            while (true)
            {
                // Dolphin sets its speed limit flag from its hotkey several times a second
                std::this_thread::sleep_for(std::chrono::milliseconds(unlimited ? 2 : 16));
                Pass();
            }
        }
    };
}
#endif
