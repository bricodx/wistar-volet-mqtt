// Construction des trames de la télécommande Wistar WSRE1101N (433,93 MHz).
// Code pur (pas de dépendance Arduino).
// Le format est décrit dans le README.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace wistar {

// Octet de commande = masque de bits
constexpr uint8_t CMD_HAUT = 0x80;
constexpr uint8_t CMD_STOP = 0x40;
constexpr uint8_t CMD_BAS  = 0x20;
constexpr uint8_t CMD_APPAIRAGE = CMD_HAUT | CMD_BAS;  // 0xA0, HAUT+BAS simultanés

// CRC-8 (polynôme 0x07, init 0, sans réflexion ni XOR final = CRC-8/SMBUS)
uint8_t crc8(const uint8_t* donnees, size_t n);

// Remplit o[8] = les 8 octets de la trame pour (commande, adresse 24 bits, compteur).
//   o0=o1=o7=K (CRC) ; o2=K^C ; o3..5=K^A ; o6=N^C
void construireTrame(uint8_t commande, uint32_t adresse, uint8_t compteur, uint8_t o[8]);

// Remplit bits[] avec le bit de départ (1) suivi des 64 bits de o[8] (poids fort
// en premier). Renvoie le nombre de bits écrits (65), ou 0 si cap < 65.
size_t bitsTrame(const uint8_t o[8], uint8_t* bits, size_t cap);

}  // namespace wistar
