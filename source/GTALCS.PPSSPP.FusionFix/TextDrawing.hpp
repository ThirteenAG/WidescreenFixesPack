#pragma once
#include "Game.hpp"

namespace lcsws::text_drawing
{
// The call that stores the corners of a letter, the call that draws the stored letters, the vertex
// format command in the function behind it, and the copy of the line record of the current letter.
inline constexpr uint32_t words0[] = {0x8E040000u, 0x3C0A0000u, 0x00042100u, 0x254A0000u, 0x00C03825u, 0x00C04025u, 0x00C04825u, 0xAFBF0044u, 0x0C000000u, 0x008A2021u, 0x8E040000u, 0x3C050000u, 0x8CA60000u, 0x3C070000u, 0x00C63021u, 0x24E70000u};
inline constexpr uint8_t masks0[] = {1, 1, 0, 1, 0, 0, 0, 0, 2, 0, 1, 1, 1, 1, 0, 1};
inline constexpr uint32_t words1[] = {0x1880000Fu, 0x00000000u, 0x34040009u, 0x0C000000u, 0x34050002u, 0x8E060000u, 0x3C110000u, 0x3C050000u, 0x3C070000u, 0x8E280000u, 0x34040003u, 0x24A50000u, 0x0C000000u, 0x24E70000u, 0xAE000000u, 0xAE200000u};
inline constexpr uint8_t masks1[] = {0, 0, 0, 2, 0, 1, 1, 1, 1, 1, 0, 1, 2, 1, 1, 1};
inline constexpr uint32_t words2[] = {0x3C040401u, 0x00929025u, 0x3C041280u, 0x2484111Eu, 0xAE240000u, 0x8E910000u, 0x26310004u, 0x12C00014u, 0xAE910000u, 0x00162202u, 0x3C05000Fu, 0x00852024u, 0xAEA40014u, 0x3C051000u, 0x00852025u, 0xAE240000u};
inline constexpr uint8_t masks2[] = {0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0};
inline constexpr uint32_t words3[] = {0x8EE40000u, 0x10920043u, 0x00000000u, 0x3C160000u, 0xAFB20018u, 0x26D00000u, 0x8604002Cu, 0x3C050000u, 0x00042080u, 0x24A50000u, 0x0C000000u, 0x00852021u, 0x8E440000u, 0xAEC40000u, 0xC64C0004u, 0xE60C0004u};
inline constexpr uint8_t masks3[] = {1, 0, 0, 1, 0, 1, 0, 1, 0, 1, 2, 0, 0, 1, 0, 0};
inline constexpr std::array<console::AddressRule, 4> rules = {{
    {0x08AD37BCu, 0x08AD379Cu, words0, masks0, 16, 8, 32, 0, 0, console::AddressKind::Code},
    {0x08AD38B8u, 0x08AD3888u, words1, masks1, 16, 8, 48, 0, 0, console::AddressKind::Code},
    {0x088683A0u, 0x08868390u, words2, masks2, 16, 12, 16, 0, 0, console::AddressKind::Code},
    {0x08E55980u, 0x08A56204u, words3, masks3, 16, 16, 20, 12, 0, console::AddressKind::Absolute}
}};
inline console::NativeProfile<rules> profile;
}
