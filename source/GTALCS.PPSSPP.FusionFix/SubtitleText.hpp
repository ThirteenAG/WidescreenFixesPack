#pragma once
#include "Game.hpp"

namespace lcsws::subtitle_text
{
// CFont::GetTextRect, the font details (their scale follows at +4 and +8) and CHud's subtitle text.
inline constexpr uint32_t words0[] = {0x27BDFFC0u, 0x3C070000u, 0x24E70000u, 0x90E70019u, 0xE7B40010u, 0xE7B60014u, 0xE7B80018u, 0xAFB00020u, 0xAFB20028u, 0x4480C000u, 0x46006506u, 0x34120000u};
inline constexpr uint8_t masks0[] = {0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
inline constexpr uint32_t words1[] = {0x3C040000u, 0x24840000u, 0xE48C0004u, 0x03E00008u, 0xE48D0008u, 0x3C040000u, 0x24840000u, 0x03E00008u, 0xE48C000Cu, 0x3C040000u, 0x24840000u, 0xE48C0010u};
inline constexpr uint8_t masks1[] = {1, 1, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0};
inline constexpr uint32_t words2[] = {0x00002825u, 0x3C04435Du, 0x44846800u, 0x3C040000u, 0x0C000000u, 0x24840000u, 0x34040001u, 0x3C050000u, 0xA0A40000u, 0x0C000000u, 0x00002025u, 0x3C040000u};
inline constexpr uint8_t masks2[] = {0, 0, 0, 1, 2, 1, 0, 1, 1, 2, 0, 1};
inline constexpr std::array<console::AddressRule, 3> rules = {{
    {0x08A57954u, 0x08A57954u, words0, masks0, 12, 15, 0, 0, 0, console::AddressKind::Code},
    {0x08B8ED68u, 0x08A54DF8u, words1, masks1, 12, 11, 4, 0, 0, console::AddressKind::Absolute},
    {0x08E4DBC0u, 0x0898CAB0u, words2, masks2, 12, 11, 20, 12, 0, console::AddressKind::Absolute}
}};
inline console::NativeProfile<rules> profile;
}
