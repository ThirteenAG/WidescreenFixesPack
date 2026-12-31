#pragma once

namespace ControllerKeyboard
{
    // One snapshot per game tick. Xidi can enumerate several pads, including idle ones.
    struct State
    {
        bool visible{}, latch{}, typing{};
        unsigned buttons{}, held{};
        ULONGLONG repeat{};

        bool Sample(unsigned pad)
        {
            buttons |= pad;
            return visible || latch;
        }

        void SetVisible(bool show)
        {
            visible = show;
            latch = true;
        }

        unsigned Press()
        {
            unsigned down = std::exchange(buttons, 0u);
            auto edges = down & ~held;
            auto now = GetTickCount64();
            if (down != held)
                repeat = now + 380;
            else if (now >= repeat)
            {
                edges |= down & 0x8CF0; // delete, shoulders, directions
                repeat = now + 90;
            }
            held = down;
            if (latch)
            {
                latch = down != 0;
                return 0;
            }
            if (down)
                typing = false;
            return edges;
        }

        bool ShouldOpen(bool active, bool usingPad)
        {
            if (!active)
                typing = false;
            return active && usingPad && !typing && !visible && !latch;
        }

        static int MoveCursor(int position, unsigned edges, int length)
        {
            return std::clamp(position + int(bool(edges & 0x800)) - int(bool(edges & 0x400)), 0, length);
        }

        static int Wrap(int position, int count)
        {
            return (position + count) % count;
        }
    };
}
