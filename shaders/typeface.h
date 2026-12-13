// Heavy seven by seven lettering of the overlay, in the manner of the status bars of Doom and Quake.
// Each component packs four rows of eight bits, the left-most dot in the top bit; the eighth row is empty.
#ifdef __cplusplus
#pragma once
#include <cstdint>
namespace typeface {
struct Pair { std::uint32_t x, y; };
#define PAIR(a,b) Pair{a,b}
inline constexpr Pair glyphs[] = {
#else
#undef PAIR
#define PAIR(a,b) uvec2(a,b)
const uvec2 heavy[95] = uvec2[](
#endif
    PAIR(0x00000000u,0x00000000u), //  
    PAIR(0x30303030u,0x30003000u), // !
    PAIR(0x00000000u,0x00000000u), // "
    PAIR(0x00000000u,0x00000000u), // #
    PAIR(0x00000000u,0x00000000u), // $
    PAIR(0xc6cc1830u,0x60cc8c00u), // %
    PAIR(0x00000000u,0x00000000u), // &
    PAIR(0x30306000u,0x00000000u), // '
    PAIR(0x18306060u,0x60301800u), // (
    PAIR(0x60301818u,0x18306000u), // )
    PAIR(0x00000000u,0x00000000u), // *
    PAIR(0x003030fcu,0x30300000u), // +
    PAIR(0x00000000u,0x00306000u), // ,
    PAIR(0x0000007cu,0x00000000u), // -
    PAIR(0x00000000u,0x00303000u), // .
    PAIR(0x060c1830u,0x60c0c000u), // /
    PAIR(0x7cced6d6u,0xe6c67c00u), // 0
    PAIR(0x30703030u,0x3030fc00u), // 1
    PAIR(0x7cc6063cu,0x60c0fe00u), // 2
    PAIR(0x7cc6063cu,0x06c67c00u), // 3
    PAIR(0x1c3c6cccu,0xfe0c0c00u), // 4
    PAIR(0xfec0fc06u,0x06c67c00u), // 5
    PAIR(0x7cc0fcc6u,0xc6c67c00u), // 6
    PAIR(0xfe060c18u,0x30303000u), // 7
    PAIR(0x7cc6c67cu,0xc6c67c00u), // 8
    PAIR(0x7cc6c67eu,0x06067c00u), // 9
    PAIR(0x00303000u,0x30300000u), // :
    PAIR(0x00000000u,0x00000000u), // ;
    PAIR(0x0c183060u,0x30180c00u), // <
    PAIR(0x00007c00u,0x7c000000u), // =
    PAIR(0x6030180cu,0x18306000u), // >
    PAIR(0x7cc6061cu,0x30003000u), // ?
    PAIR(0x00000000u,0x00000000u), // @
    PAIR(0x387cc6c6u,0xfec6c600u), // A
    PAIR(0xfcc6c6fcu,0xc6c6fc00u), // B
    PAIR(0x7cc6c0c0u,0xc0c67c00u), // C
    PAIR(0xf8ccc6c6u,0xc6ccf800u), // D
    PAIR(0xfec0c0f8u,0xc0c0fe00u), // E
    PAIR(0xfec0c0f8u,0xc0c0c000u), // F
    PAIR(0x7cc6c0deu,0xc6c67c00u), // G
    PAIR(0xc6c6c6feu,0xc6c6c600u), // H
    PAIR(0x78303030u,0x30307800u), // I
    PAIR(0x1e0c0c0cu,0xcccc7800u), // J
    PAIR(0xc6ccd8f0u,0xd8ccc600u), // K
    PAIR(0xc0c0c0c0u,0xc0c0fe00u), // L
    PAIR(0xc6eefed6u,0xc6c6c600u), // M
    PAIR(0xc6e6f6deu,0xcec6c600u), // N
    PAIR(0x7cc6c6c6u,0xc6c67c00u), // O
    PAIR(0xfcc6c6fcu,0xc0c0c000u), // P
    PAIR(0x7cc6c6c6u,0xd6cc7600u), // Q
    PAIR(0xfcc6c6fcu,0xd8ccc600u), // R
    PAIR(0x7cc6c07cu,0x06c67c00u), // S
    PAIR(0xfc303030u,0x30303000u), // T
    PAIR(0xc6c6c6c6u,0xc6c67c00u), // U
    PAIR(0xc6c6c6c6u,0x6c381000u), // V
    PAIR(0xc6c6c6d6u,0xfeeec600u), // W
    PAIR(0xc66c3838u,0x386cc600u), // X
    PAIR(0xcccc7830u,0x30303000u), // Y
    PAIR(0xfe0c1830u,0x60c0fe00u), // Z
    PAIR(0x6c007cc6u,0xc6c67c00u), // Ö
    PAIR(0x387cc6c6u,0xfec6c600u), // А
    PAIR(0xfec0c0fcu,0xc6c6fc00u), // Б
    PAIR(0xfcc6c6fcu,0xc6c6fc00u), // В
    PAIR(0xfec0c0c0u,0xc0c0c000u), // Г
    PAIR(0x3c6c6c6cu,0x6cfec600u), // Д
    PAIR(0xfec0c0f8u,0xc0c0fe00u), // Е
    PAIR(0xd6d67c38u,0x7cd6d600u), // Ж
    PAIR(0x7cc6063cu,0x06c67c00u), // З
    PAIR(0xc6c6cedeu,0xf6e6c600u), // И
    PAIR(0x6c38c6ceu,0xdef6c600u), // Й
    PAIR(0xc6ccd8f0u,0xd8ccc600u), // К
    PAIR(0x3e666666u,0x66e6c600u), // Л
    PAIR(0xc6eefed6u,0xc6c6c600u), // М
    PAIR(0xc6c6c6feu,0xc6c6c600u), // Н
    PAIR(0x7cc6c6c6u,0xc6c67c00u), // О
    PAIR(0xfec6c6c6u,0xc6c6c600u), // П
    PAIR(0xfcc6c6fcu,0xc0c0c000u), // Р
    PAIR(0x7cc6c0c0u,0xc0c67c00u), // С
    PAIR(0xfc303030u,0x30303000u), // Т
    PAIR(0xc6c6c67eu,0x06c67c00u), // У
    PAIR(0x107cd6d6u,0xd67c1000u), // Ф
    PAIR(0xc66c3838u,0x6cc6c600u), // Х
    PAIR(0xccccccccu,0xccfe0600u), // Ц
    PAIR(0xc6c6c67eu,0x06060600u), // Ч
    PAIR(0xd6d6d6d6u,0xd6d6fe00u), // Ш
    PAIR(0xd4d4d4d4u,0xd4fe0600u), // Щ
    PAIR(0xe060607cu,0x66667c00u), // Ъ
    PAIR(0xc2c2c2f2u,0xdadaf200u), // Ы
    PAIR(0xc0c0c0fcu,0xc6c6fc00u), // Ь
    PAIR(0x7cc6063eu,0x06c67c00u), // Э
    PAIR(0xdc9292f2u,0x9292dc00u), // Ю
    PAIR(0x7ec6c67eu,0x3666c600u), // Я
    PAIR(0x6c00fec0u,0xf8c0fe00u), // Ё
    PAIR(0x6c007cc6u,0xfec6c600u), // Ä
    PAIR(0x6c00c6c6u,0xc6c67c00u)  // Ü
#ifdef __cplusplus
};
}
#else
);
#endif
#undef PAIR
