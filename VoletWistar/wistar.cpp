#include "wistar.h"

namespace wistar {

uint8_t crc8(const uint8_t* donnees, size_t n) {
    uint8_t c = 0x00;
    for (size_t i = 0; i < n; i++) {
        c ^= donnees[i];
        for (int b = 0; b < 8; b++) {
            c = (c & 0x80) ? static_cast<uint8_t>((c << 1) ^ 0x07) : static_cast<uint8_t>(c << 1);
        }
    }
    return c;
}

void construireTrame(uint8_t commande, uint32_t adresse, uint8_t compteur, uint8_t o[8]) {
    const uint8_t a0 = (adresse >> 16) & 0xFF;
    const uint8_t a1 = (adresse >> 8) & 0xFF;
    const uint8_t a2 = adresse & 0xFF;
    const uint8_t o6 = compteur ^ commande;
    const uint8_t msg[5] = {commande, a0, a1, a2, o6};
    const uint8_t k = crc8(msg, 5);
    o[0] = k;
    o[1] = k;
    o[2] = k ^ commande;
    o[3] = a0 ^ k;
    o[4] = a1 ^ k;
    o[5] = a2 ^ k;
    o[6] = o6;
    o[7] = k;
}

size_t bitsTrame(const uint8_t o[8], uint8_t* bits, size_t cap) {
    if (cap < 65) return 0;
    size_t n = 0;
    bits[n++] = 1;  // bit de départ
    for (int i = 0; i < 64; i++) {
        bits[n++] = (o[i / 8] >> (7 - (i % 8))) & 1;
    }
    return n;
}

}  // namespace wistar
