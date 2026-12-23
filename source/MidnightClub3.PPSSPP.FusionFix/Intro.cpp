#include "Game.hpp"
#include <cstring>

namespace mcdub
{
    namespace
    {
        SafetyMipsInline movie;
        bool startup = true;

        int PlayStartupMovie(uintptr_t player, const char* name)
        {
            if (startup)
            {
                const bool last = std::strcmp(name, "mc3intro") == 0;
                if (last || std::strcmp(name, "rockstar") == 0 || std::strcmp(name, "sdlogo") == 0)
                {
                    // The same state the player leaves behind when a movie ends.
                    startup = !last;
                    at<uintptr_t>(player + 12) = 0;
                    at<uint8_t>(player + 20) = 0;
                    return 1;
                }
            }
            return movie.call<int>(player, name);
        }
    } // namespace

    void InstallIntro()
    {
        if (!skipIntro)
            return;
        movie = safetymips::create_inline(pattern.get_first("50 FD BD 27 88 02 B1 AF 25 88 80 00", 0), PlayStartupMovie);
    }
} // namespace mcdub
