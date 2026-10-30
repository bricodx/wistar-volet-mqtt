#include "store.h"

#include <Preferences.h>

static Preferences prefs;

namespace store {

void begin() {
    prefs.begin("volet-tx", false);
}

static void cle(int volet, char* buf, size_t n) {
    snprintf(buf, n, "cpt%d", volet);
}

uint8_t compteur(int volet, uint8_t defaut) {
    char k[8];
    cle(volet, k, sizeof(k));
    return prefs.getUChar(k, defaut);
}

void setCompteur(int volet, uint8_t valeur) {
    char k[8];
    cle(volet, k, sizeof(k));
    prefs.putUChar(k, valeur);
}

}  // namespace store
