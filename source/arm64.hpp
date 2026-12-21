// Tiny AArch64 instruction encoders used by the patches.
// Only the encodings we actually emit live here, so the patch logic can say
// "mov w8,#3" instead of carrying magic numbers around.
#pragma once
#include <cstdint>

namespace a64 {

    using u32 = std::uint32_t;
    using s32 = std::int32_t;

    constexpr u32 WZR = 31;  // register number 31 = wzr/xzr in these encodings

    enum Cond : u32 { EQ = 0x0, NE = 0x1, GE = 0xA, LT = 0xB };

    // nop
    constexpr u32 Nop = 0xD503201F;

    // movz w<rd>, #imm16
    constexpr u32 movW(u32 rd, u32 imm16) {
        return 0x52800000u | ((imm16 & 0xFFFFu) << 5) | (rd & 0x1Fu);
    }

    // If `word` is "movz w<rd>, #imm" returns true and stores imm.
    constexpr bool decodeMovW(u32 word, u32 rd, u32 &imm) {
        if ((word & ~(0xFFFFu << 5)) != (0x52800000u | (rd & 0x1Fu))) return false;
        imm = (word >> 5) & 0xFFFFu;
        return true;
    }

    // mov w<rd>, w<rm>   (orr w<rd>, wzr, w<rm>)
    constexpr u32 movReg(u32 rd, u32 rm) { return 0x2A0003E0u | (rm << 16) | rd; }

    // ldr w<rt>, [x<rn>, #imm]   (imm multiple of 4)
    constexpr u32 ldrW(u32 rt, u32 rn, u32 imm) { return 0xB9400000u | ((imm / 4) << 10) | (rn << 5) | rt; }

    // ldr x<rt>, [x<rn>, #imm]   (imm multiple of 8)
    constexpr u32 ldrX(u32 rt, u32 rn, u32 imm) { return 0xF9400000u | ((imm / 8) << 10) | (rn << 5) | rt; }

    // ldr w<rt>, [x<rn>, w<rm>, uxtw #2]
    constexpr u32 ldrWIdx(u32 rt, u32 rn, u32 rm) { return 0xB8605800u | (rm << 16) | (rn << 5) | rt; }

    // add w<rd>, w<rn>, w<rm>
    constexpr u32 addW(u32 rd, u32 rn, u32 rm) { return 0x0B000000u | (rm << 16) | (rn << 5) | rd; }

    // add w<rd>, w<rn>, #imm12
    constexpr u32 addWImm(u32 rd, u32 rn, u32 imm) { return 0x11000000u | ((imm & 0xFFFu) << 10) | (rn << 5) | rd; }

    // udiv w<rd>, w<rn>, w<rm>
    constexpr u32 udivW(u32 rd, u32 rn, u32 rm) { return 0x1AC00800u | (rm << 16) | (rn << 5) | rd; }

    // msub w<rd>, w<rn>, w<rm>, w<ra>   (rd = ra - rn*rm)
    constexpr u32 msubW(u32 rd, u32 rn, u32 rm, u32 ra) { return 0x1B008000u | (rm << 16) | (ra << 10) | (rn << 5) | rd; }

    // cmp w<rn>, w<rm>   (subs wzr, w<rn>, w<rm>)
    constexpr u32 cmpW(u32 rn, u32 rm) { return 0x6B00001Fu | (rm << 16) | (rn << 5); }

    // b <target>
    constexpr u32 b(u32 pc, u32 target) {
        const s32 delta = static_cast<s32>(target - pc) / 4;
        return 0x14000000u | (static_cast<u32>(delta) & 0x03FFFFFFu);
    }

    // b.<cond> <target>
    constexpr u32 bCond(Cond c, u32 pc, u32 target) {
        const s32 delta = static_cast<s32>(target - pc) / 4;
        return 0x54000000u | ((static_cast<u32>(delta) & 0x7FFFFu) << 5) | c;
    }

    // fmov s0, #N for whole numbers N = 0..15 (0 uses "fmov s0, wzr" because
    // 0.0 has no 8-bit float immediate).
    constexpr u32 FmovS0Int[16] = {
        0x1E2703E0, // fmov s0, wzr
        0x1E2E1000, // 1.0
        0x1E201000, // 2.0
        0x1E211000, // 3.0
        0x1E221000, // 4.0
        0x1E229000, // 5.0
        0x1E231000, // 6.0
        0x1E239000, // 7.0
        0x1E241000, // 8.0
        0x1E245000, // 9.0
        0x1E249000, // 10.0
        0x1E24D000, // 11.0
        0x1E251000, // 12.0
        0x1E255000, // 13.0
        0x1E259000, // 14.0
        0x1E25D000, // 15.0
    };

    // 0..15 if `word` is one of FmovS0Int, otherwise -1.
    constexpr int decodeFmovS0Int(u32 word) {
        for (int i = 0; i < 16; i++)
            if (FmovS0Int[i] == word) return i;
        return -1;
    }

    // sanity check
    static_assert(movW(8, 0) == 0x52800008);
    static_assert(movW(8, 5) == 0x528000A8);
    static_assert(b(0xE9A830, 0xE9A728) == 0x17FFFFBE);
    static_assert(movReg(1, 31) == 0x2A1F03E1);           // mov w1, wzr         @0xe9a818
    static_assert(ldrW(11, 19, 0x18) == 0xB9401A6B);      // ldr w11,[x19,#0x18] @0xe9a77c
    static_assert(ldrX(12, 19, 8) == 0xF940066C);         // ldr x12,[x19,#8]    @0xe9a798
    static_assert(addW(11, 13, 11) == 0x0B0B01AB);        // add w11,w13,w11     @0xe9a79c
    static_assert(addWImm(12, 11, 1) == 0x1100056C);      // add w12,w11,#1      @0xe9a790
    static_assert(cmpW(11, 10) == 0x6B0A017F);            // cmp w11,w10         @0xe9a784
    static_assert(bCond(GE, 0xE9A788, 0xE9A7B0) == 0x5400014A);  // b.ge          @0xe9a788
}
