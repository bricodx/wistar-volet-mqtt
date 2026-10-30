// Sauvegarde du compteur de chaque volet en mémoire flash (NVS de l'ESP32),
// pour qu'il soit conservé après une coupure. Sinon l'ESP repartirait d'une
// valeur hors de la fenêtre acceptée par le moteur.
#pragma once
#include <stdint.h>

namespace store {

void begin();

// Compteur courant du volet (index dans VOLETS). Renvoie compteur_initial la
// première fois (rien en flash).
uint8_t compteur(int volet, uint8_t defaut);

// Enregistre le compteur du volet.
void setCompteur(int volet, uint8_t valeur);

}  // namespace store
