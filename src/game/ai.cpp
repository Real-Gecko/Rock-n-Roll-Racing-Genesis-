// The computer drivers' controls: speed by the track ahead, steering by
// the cell types and checkpoints. Kept close to the original's flow
// (labels named by address).
#include "game.hpp"

namespace game {

// The cell d2's successor check (0x10ECC offsets against 0x4D9C).
static bool NextCell(int d2) { // 0x10EC0
    uint8_t d0 = uint8_t(d2 + md::rd8(0x10ECC + d2));
    return d0 == G8(0x4D9C + d2);
}

void AiControls(int car) { // 0x10AC0
    ClearControls(car);
    const int d1 = car;
    if (!G8(0x519E + d1)) return;
    G8(0x4D78 + d1) = 0x40;
    G8(0x4D8E) = 0;
    uint8_t d0;
    int d2;
    {
        int8_t t = int8_t(G8(0x4F02 + d1));
        if (t < 8) goto L10B3C;
        if (t < 0xC) {
            G8(0x4D8E) = uint8_t(G8(0x4D8E) + 1);
            goto L10B32;
        }
        if (t >= 0x14) goto L10B3C;
        if (G8(0x4F7C + d1) == 0x80) goto L10B32;
        if (G8(0x4F80 + d1) == 0x80) goto L10B3C;
        if (!NextCell(G8(0x4F84 + d1))) goto L10B3C;
    }
L10B32:
    G8(0x4D78 + d1) = 0x2C;
L10B3C:
    if (!G8(0x4D7C + d1)) goto L10B76;
    G8(0x4D7C + d1) = uint8_t(G8(0x4D7C + d1) - 1);
    if (!G8(0x4D7C + d1)) goto L10B82;
    if (int8_t(G8(0x41DE + d1)) >= 0) {
        G8(0x4D7C + d1) = 0;
        goto L10BBC;
    }
    G8(0x4D6C + d1) = 0;
    G8(0x4D70 + d1) = 0;
    goto L10BF0;
L10B76:
    if (!G8(0x4D80 + d1)) goto L10BBC;
    goto L10B8C;
L10B82:
    G8(0x4D80 + d1) = 0x1E;
L10B8C:
    if (int8_t(G8(0x41DE + d1)) >= 0) G8(0x4D80 + d1) = 1;
    G8(0x4D80 + d1) = uint8_t(G8(0x4D80 + d1) - 1);
L10BA8:
    G8(0x4D6C + d1) = 0;
    G8(0x4D70 + d1) = 1;
    goto L10BF0;
L10BBC:
    d0 = G8(0x41DE + d1);
    if (int8_t(d0) < 0) {
        G8(0x4D7C + d1) = 0x5A;
        goto L10B3C;
    }
    if (d0 < G8(0x4D78 + d1)) goto L10BA8;
    G8(0x4D70 + d1) = 0;
    G8(0x4D6C + d1) = 1;
L10BF0:
    d0 = G8(0x4D58 + d1);
    if (d0 == 0x80) {
        G8(0x4D84 + d1) = 1;
    } else {
        d0 &= 0xFE;
        // (0xFC here would loop forever in the original: 0x10C12 -> 0x10C08.)
        if (d0 == 2 || d0 == 0xFC) G8(0x4D84 + d1) = 1;
    }
    {
        int8_t t = int8_t(G8(0x4F02 + d1));
        if (t < 8 || t >= 0x14) goto L10D3A;
    }
    // On a crossing or bend cell.
    if (G8(0x4D8E)) goto L10C8E;
    d2 = G8(0x4F84 + d1);
    if (G8(0x4F7C + d1) == 0x80) goto L10C8E;
    if (G8(0x4F80 + d1) == 0x80) goto L10D3A;
    if (!NextCell(d2)) goto L10E12;
    d0 = md::rd8(0x11239 + G8(0x4F02 + d1));
L10C78:
    G8(0x4D64 + d1) = d0;
    G8(0x4D68 + d1) = d0 ^ 1;
    return;
L10C8E:
    if (!G8(0x4D58 + d1)) goto L10E24;
    d2 = d1 * 2;
    if (int8_t(G8(0x4FBC + d2)) < 0x19) goto L10E12;
    d0 = G8(0x4D58 + d1);
    if (d0 != 0x80) {
        if (int8_t(d0) < 0) goto L10DF6;
        goto L10DD8;
    }
    d0 = G8(0x4F7C + d1);
    if (d0 == 0x80) d0 = G8(0x4F80 + d1);
    G8(0x4D8C) = d0;
    G8(0x4D8F) = (G8(0x4F84 + d1) - G8(0x4D8C)) & 1;
    d0 = G8(0x4F02 + d1);
    if (int8_t(d0) >= 0xC) d0 = uint8_t(uint8_t(d0 + 4) >> 1);
    d0 = uint8_t((d0 & 2) | G8(0x4D8F));
    if (d0 == 0 || d0 == 3) {
        // 0x10D28 (reads 0x4FBC + car, not + car * 2)
        if (int8_t(G8(0x4FBC + d1)) < 0x19) goto L10E12;
        goto L10DCE;
    }
    if (int8_t(G8(0x4FBC + d2)) >= 0x19) goto L10DEC;
    goto L10E12;
L10D3A: {
    G8(0x4D8D) = 0;
    G8(0x4D91) = 0;
    d0 = uint8_t(G8(0x4F84 + d1) - G8(0x4F7C + d1));
    if (int8_t(d0) >= 0) G8(0x4D91) = 1;
    if (d0 == 1 || d0 == 0xF8) G8(0x4D8D) = 1;
    if (!(d0 & 1)) {
        G8(0x4D90) = G8(0x4FB4 + d1);
        d2 = G8(0x4FB0 + d1);
    } else {
        G8(0x4D90) = G8(0x4FB0 + d1);
        d2 = G8(0x4FB4 + d1);
    }
    if (!G8(0x4D91)) G8(0x4D90) = uint8_t(0xBF - G8(0x4D90));
    if (G8(0x4D90) < 0x50) goto L10E30;
    if (d2 < 0x50) {
        if (G8(0x4D8D)) goto L10DEC;
        goto L10DCE;
    }
    if (d2 < 0x70) goto L10E12;
    if (!G8(0x4D8D)) goto L10DEC;
}
L10DCE:
    if (int8_t(G8(0x41DE + d1)) < 0) goto L10DF6;
L10DD8:
    G8(0x4D68 + d1) = 0;
    G8(0x4D64 + d1) = 1;
    return;
L10DEC:
    if (int8_t(G8(0x41DE + d1)) < 0) goto L10DD8;
L10DF6:
    G8(0x4D68 + d1) = 1;
    G8(0x4D64 + d1) = 0;
    return;
L10E12:
    G8(0x4D64 + d1) = 0;
    G8(0x4D68 + d1) = 0;
    return;
L10E24:
    if (!G8(0x4D84 + d1)) return;
L10E30:
    G8(0x4D84 + d1) = 0;
    d0 = G8(0x4F7C + d1);
    if (d0 == 0x80) d0 = G8(0x4F80 + d1);
    G8(0x4D8C) = d0;
    d0 = G8(0x5004 + d0);
    G8(0x4D8F) = d0;
    if (int8_t(d0) < 8 || int8_t(d0) >= 0x14) goto L10E12;
    {
        uint8_t k = uint8_t(G8(0x4F84 + d1) - G8(0x4D8C) + 8);
        k = uint8_t(md::rd8(0x11234 + k) + G8(0x4D8F));
        d0 = md::rd8(0x111FC + k);
    }
    if (d0 == 4) goto L10E12;
    if (int8_t(d0) < 2) goto L10C78;
    G8(0x4D8F) = d0;
    if (!NextCell(G8(0x4D8C))) goto L10E12;
    d0 = G8(0x4D8F) & 1;
    goto L10C78;
}

} // namespace game

namespace game {

// Straight road (or the start line): carry set in the original.
static bool Straight(uint8_t t) { // 0x111E6
    if (int8_t(t) < 8) return true;
    if (t == 0x17) return false;
    return int8_t(t) >= 0x14;
}

// The computer uses its nitro on straights, now and then.
static void AiNitro(int d1) { // 0x1114E
    if (!G8(0x50EA + d1) || G8(0x5100 + d1) || !G8(0x516A + d1)) return;
    if (!Straight(G8(0x4F02 + d1))) return;
    uint8_t next = G8(0x4F7C + d1);
    if (!Straight(md::rd8(0xFF0000 + next * 16))) return;
    uint8_t after = uint8_t(next - G8(0x4EFE + d1) + next);
    if (!Straight(md::rd8(0xFF0000 + after * 16))) return;
    if ((Random() & 3) != 3) return;
    G8(0x518A + d1) = 1;
}

// The computer car d1 shoots at d2 when lined up.
static void AiAttack(int d1, int d2) { // 0x10F5E
    if (!G8(0x50EA + d1) || !G8(0x519E + d1) || !G8(0x51B0 + d2) || !G8(0x519E + d2)) return;
    if (int8_t(G8(0x4F02 + d1)) >= 0x15 || int8_t(G8(0x4F02 + d2)) >= 0x15) return;
    G8(0x4D93) = G8(0x4FB4 + d2);
    G8(0x4D94) = G8(0x4FB4 + d1);
    uint8_t d0 = uint8_t(G8(0x4F7C + d1) - G8(0x4F84 + d1));
    G8(0x4D96) = d0;
    if (!(d0 & 1)) {
        G8(0x4D93) = G8(0x4FB0 + d2);
        G8(0x4D94) = G8(0x4FB0 + d1);
    }
    G8(0x4D88) = uint8_t(((G8(0x4D50 + d2) >> 1) + 4) & 8);
    G8(0x4D89) = uint8_t(((G8(0x4D50 + d1) >> 1) + 4) & 8);
    if (G8(0x4D89)) {
        G8(0x4D93) = uint8_t(0xC0 - G8(0x4D93));
        G8(0x4D94) = uint8_t(0xC0 - G8(0x4D94));
    }
    // (The original computes a cell difference here and then reads 0x4D95,
    // which nothing writes.)
    {
        int8_t t = int8_t(G8(0x4F02 + d2));
        if (t < 0x14 && t >= 8) return;
    }
    G8(0x4D92) = 0;
    uint8_t k = G8(0x4D95);
    if (!(G8(0x4D96) & 1)) {
        if (k != 0 && k != 8 && k != 0xF8) return;
    } else {
        if (k != 0 && k != 1 && k != 0xFF) return;
    }
    if (k == 0) G8(0x4D92) = 0;
    else if (k != 1 && k != 0xF8) G8(0x4D92) = 1;
    uint8_t s = uint8_t(G8(0x4D89) + G8(0x4D88));
    if (s == 8) return;
    if (s) G8(0x4D92) ^= 1;
    if (G8(0x4D92)) {
        d0 = uint8_t(G8(0x4D93) - G8(0x4D94));
        bool near = int8_t(d0) >= 0 ? d0 < 0xA : d0 >= 0xF5;
        if (!near) return;
        if (!(Random() & 0xF)) Trigger(G8(0x50FC + d1), d1, 2);
        return;
    }
    if (!G8(0x4F1A + d2)) {
        uint8_t dir = G8(0x4F4E + d1);
        if ((dir == 4 || dir == 0xC || dir == 0x14 || dir == 0x1C) && !(Random() & 0xF)) {
            Trigger(G8(0x50F8 + d1), d1, 1);
            return;
        }
    }
    if (G8(0x5100 + d1)) Random();
}

void AiWeapons() { // 0x10EE0
    for (int car = 0; car < 4; car++) AiNitro(car);
    for (int a = 0; a < 4; a++)
        for (int t = 0; t < 4; t++)
            if (a != t) AiAttack(a, t);
}

} // namespace game
