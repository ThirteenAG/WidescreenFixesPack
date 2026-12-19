#pragma once
#include "Game.hpp"

namespace vcsws::subtitle_text
{
// The two CFont::PrintString calls of CHud::DrawSubtitles, then CFont::GetRect, GetDropShadowPosition,
// SetScale, GetScale, GetFontHeight, GetStringWidth and DrawWrappedLines.
inline constexpr uint32_t words0[] = {0x0C000000u, 0x00402025u, 0x26040018u, 0x00002825u, 0x0C000000u, 0x00003025u, 0x10000064u, 0x00000000u, 0x34A58000u, 0x4485B000u, 0x93840000u, 0x3C054385u};
inline constexpr uint8_t masks0[] = {2, 0, 0, 0, 2, 0, 0, 0, 0, 0, 1, 0};
inline constexpr uint32_t words1[] = {0x0C000000u, 0x00402025u, 0x02602025u, 0x00002825u, 0x0C000000u, 0x00003025u, 0x8F840000u, 0x14800003u, 0x00000000u, 0x0C000000u, 0x00000000u, 0x8F840000u};
inline constexpr uint8_t masks1[] = {2, 0, 0, 0, 2, 0, 1, 0, 0, 2, 0, 1};
inline constexpr uint32_t words2[] = {0x03E00008u, 0x27820000u, 0x03E00008u, 0xA3840000u, 0x03E00008u, 0x93820000u, 0x27BDFFF0u, 0xAFBF0000u, 0x0C000000u, 0xE78C0000u, 0x8F840000u, 0x00022880u};
inline constexpr uint8_t masks2[] = {0, 1, 0, 1, 0, 1, 0, 0, 2, 1, 1, 0};
inline constexpr uint32_t words3[] = {0x03E00008u, 0x93820000u, 0x27BDFFF0u, 0xAFBF0000u, 0x0C000000u, 0xE78C0000u, 0x8F840000u, 0x00022880u, 0x00852021u, 0x8C840000u, 0x0C000000u, 0xC78C0000u};
inline constexpr uint8_t masks3[] = {0, 1, 0, 0, 2, 1, 1, 0, 0, 0, 2, 1};
inline constexpr uint32_t words4[] = {0x27BDFFF0u, 0xAFBF0000u, 0x0C000000u, 0xE78C0000u, 0x8F840000u, 0x00022880u, 0x00852021u, 0x8C840000u, 0x0C000000u, 0xC78C0000u, 0x8FBF0000u, 0x03E00008u};
inline constexpr uint8_t masks4[] = {0, 0, 2, 1, 1, 0, 0, 0, 2, 1, 0, 0};
inline constexpr uint32_t words5[] = {0x03E00008u, 0xC7800000u, 0x27BDFFF0u, 0xAFBF0000u, 0x0C000000u, 0x00000000u, 0x0C000000u, 0x00402025u, 0x8FBF0000u, 0x03E00008u, 0x27BD0010u, 0x27BDFFF0u};
inline constexpr uint8_t masks5[] = {0, 1, 0, 0, 2, 0, 2, 0, 0, 0, 0, 0};
inline constexpr uint32_t words6[] = {0x27BDFFF0u, 0xE7B40000u, 0xAFBF0004u, 0x0C000000u, 0x00000000u, 0x0C000000u, 0x46000506u, 0x44826000u, 0x46806320u, 0x46146302u, 0x46006307u, 0x4600630Fu};
inline constexpr uint8_t masks6[] = {0, 0, 0, 2, 0, 2, 0, 0, 0, 0, 0, 0};
inline constexpr uint32_t words7[] = {0x27BDFFE0u, 0xAFB00000u, 0xAFB10004u, 0xAFB20008u, 0xAFB3000Cu, 0x00E08025u, 0x00C08825u, 0x00A09025u, 0x00809825u, 0xAFB40010u, 0xAFBF0014u, 0x0C000000u};
inline constexpr uint8_t masks7[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2};
inline constexpr uint32_t words8[] = {0x27BDFFE0u, 0xAFB00000u, 0xAFB10004u, 0xAFB20008u, 0x00C08025u, 0x00A08825u, 0x00809025u, 0xAFB3000Cu, 0xAFBF0010u, 0x0C000000u, 0x30F300FFu, 0x8F840000u};
inline constexpr uint8_t masks8[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 1};
inline constexpr std::array<console::AddressRule, 9> rules = {{
    {0x089BC688u, 0x089BC678u, words0, masks0, 12, 11, 16, 0, 0, console::AddressKind::Code},
    {0x089BC800u, 0x089BC7F0u, words1, masks1, 12, 11, 16, 0, 0, console::AddressKind::Code},
    {0x08B0C508u, 0x08B0C508u, words2, masks2, 12, 31, 0, 0, 0, console::AddressKind::Code},
    {0x08B0C518u, 0x08B0C518u, words3, masks3, 12, 15, 0, 0, 0, console::AddressKind::Code},
    {0x08B0C520u, 0x08B0C520u, words4, masks4, 12, 7, 0, 0, 0, console::AddressKind::Code},
    {0x08B0C554u, 0x08B0C554u, words5, masks5, 12, 15, 0, 0, 0, console::AddressKind::Code},
    {0x08B0C580u, 0x08B0C580u, words6, masks6, 12, 7, 0, 0, 0, console::AddressKind::Code},
    {0x08B0C660u, 0x08B0C660u, words7, masks7, 12, 7, 0, 0, 0, console::AddressKind::Code},
    {0x08B0C6DCu, 0x08B0C6DCu, words8, masks8, 12, 7, 0, 0, 0, console::AddressKind::Code}
}};
inline console::NativeProfile<rules> profile;
}
