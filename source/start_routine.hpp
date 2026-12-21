//     mov  w14, #N                 ; <- the only word that depends on N
//     ldr  w9,  [x0, #count]
//     ldr  w10, [x0, #head]
//     ldr  w11, [x0, #cap]
//     ldr  x12, [x0, #ids]
//     mov  w13, wzr                ; k = 0
// loop:
//     cmp  w13, w9
//     b.ge done                    ; not found -> w1 unchanged (0)
//     add  w15, w10, w13           ; head + k
//     udiv w16, w15, w11
//     msub w15, w16, w11, w15      ; (head + k) % cap
//     ldr  w16, [x12, w15, uxtw #2]
//     cmp  w16, w14
//     b.eq found
//     add  w13, w13, #1
//     b    loop
// found:
//     mov  w1, w13
// done:
//     b    setIdx
//
#pragma once
#include <array>
#include "arm64.hpp"

namespace startroutine {

    using a64::u32;

    constexpr std::size_t Words = 18;
    constexpr std::size_t HoleWord = 0;  // index of "mov w14, #N"
    constexpr u32 HoleReg = 14;

    struct ListLayout {
        u32 count, head, cap, ids;
    };

    constexpr std::array<u32, Words> build(u32 caveOff, u32 setIdxOff, ListLayout l, u32 hole) {
        auto pc = [caveOff](std::size_t i) { return caveOff + static_cast<u32>(i) * 4; };
        constexpr std::size_t Loop = 6, Found = 16, Done = 17;
        return {{
            a64::movW(HoleReg, hole),                 //  0
            a64::ldrW(9, 0, l.count),                 //  1
            a64::ldrW(10, 0, l.head),                 //  2
            a64::ldrW(11, 0, l.cap),                  //  3
            a64::ldrX(12, 0, l.ids),                  //  4
            a64::movReg(13, a64::WZR),                //  5
            a64::cmpW(13, 9),                         //  6 loop
            a64::bCond(a64::GE, pc(7), pc(Done)),     //  7
            a64::addW(15, 10, 13),                    //  8
            a64::udivW(16, 15, 11),                   //  9
            a64::msubW(15, 16, 11, 15),               // 10
            a64::ldrWIdx(16, 12, 15),                 // 11
            a64::cmpW(16, HoleReg),                   // 12
            a64::bCond(a64::EQ, pc(13), pc(Found)),   // 13
            a64::addWImm(13, 13, 1),                  // 14
            a64::b(pc(15), pc(Loop)),                 // 15
            a64::movReg(1, 13),                       // 16 found
            a64::b(pc(Done), setIdxOff),              // 17 done
        }};
    }

}
