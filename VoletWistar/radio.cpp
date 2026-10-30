#include "radio.h"

#include <Arduino.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>

#include "config.h"
#include "wistar.h"

// Registres CC1101 utiles au mode série asynchrone (datasheet Texas Instruments)
static constexpr uint8_t REG_IOCFG0   = 0x02;
static constexpr uint8_t REG_PKTCTRL0 = 0x08;
static constexpr uint8_t REG_VERSION  = 0x31;  // lecture : doit valoir 0x14 (parfois 0x04)
static constexpr uint8_t STROBE_SIDLE = 0x36;

namespace {

inline void porteuse(bool on, uint16_t duree_us) {
    digitalWrite(PIN_GDO0, on ? HIGH : LOW);
    delayMicroseconds(duree_us);
}

// Une trame : bit de départ + 64 bits, en Manchester (1 = haut puis bas).
void emettreTrame(const uint8_t o[8]) {
    uint8_t bits[65];
    const size_t n = wistar::bitsTrame(o, bits, sizeof(bits));
    for (size_t i = 0; i < n; i++) {
        if (bits[i]) {
            porteuse(true, TE_HAUT_US);
            porteuse(false, TE_BAS_US);
        } else {
            porteuse(false, TE_BAS_US);
            porteuse(true, TE_HAUT_US);
        }
    }
}

void emettreOOK(const uint8_t o[8]) {
    pinMode(PIN_GDO0, OUTPUT);
    digitalWrite(PIN_GDO0, LOW);
    ELECHOUSE_cc1101.SetTx();  // passage en émission ; la porteuse suit GDO0

    // Préambule : hauts et bas alternés, terminé par un haut (comme la vraie télécommande)
    for (int i = 0; i < PREAMBULE_PAIRES; i++) {
        porteuse(true, TE_HAUT_US);
        if (i < PREAMBULE_PAIRES - 1) porteuse(false, TE_BAS_US);
    }
    porteuse(false, SILENCE_APRES_PREAMBULE);
    for (int r = 0; r < REPETITIONS; r++) {
        emettreTrame(o);
        porteuse(false, SILENCE_ENTRE_TRAMES);
    }

    digitalWrite(PIN_GDO0, LOW);
    ELECHOUSE_cc1101.SpiStrobe(STROBE_SIDLE);  // retour au repos
}

}  // namespace

namespace radio {

bool init() {
    ELECHOUSE_cc1101.setSpiPin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CS);
    ELECHOUSE_cc1101.setGDO0(PIN_GDO0);
    // Init() démarre le bus SPI (bibliothèque 3.x) : à appeler avant le test.
    ELECHOUSE_cc1101.Init();
    if (!ELECHOUSE_cc1101.getCC1101()) {  // teste la liaison SPI
        return false;
    }
    ELECHOUSE_cc1101.setMHZ(FREQ_MHZ);
    ELECHOUSE_cc1101.setModulation(2);  // 2 = ASK/OOK
    ELECHOUSE_cc1101.setPA(PA_DBM);
    ELECHOUSE_cc1101.setCCMode(0);       // mode « hors paquet »
    // Mode série asynchrone : les données d'émission arrivent par GDO0
    ELECHOUSE_cc1101.SpiWriteReg(REG_IOCFG0, 0x2D);    // GDO0 = donnée série asynchrone
    ELECHOUSE_cc1101.SpiWriteReg(REG_PKTCTRL0, 0x30);  // PKT_FORMAT = asynchrone, CRC off
    ELECHOUSE_cc1101.SpiStrobe(STROBE_SIDLE);
    pinMode(PIN_GDO0, OUTPUT);
    digitalWrite(PIN_GDO0, LOW);
    return true;
}

void emettre(uint8_t commande, uint32_t adresse, uint8_t compteur) {
    uint8_t o[8];
    wistar::construireTrame(commande, adresse, compteur, o);
    emettreOOK(o);
}

void appairer(uint32_t adresse, uint8_t compteur, uint8_t compteur2) {
    emettre(wistar::CMD_APPAIRAGE, adresse, compteur);
    delay(1500);  // écart HAUT+BAS -> STOP, comme un appui humain
    emettre(wistar::CMD_STOP, adresse, compteur2);
}

}  // namespace radio
