// Pilote CC1101 pour émettre une commande Wistar en OOK asynchrone.
// L'ESP32 pilote directement la broche GDO0 (porteuse ON quand GDO0 = haut).
// Émission uniquement. Dépend de la bibliothèque SmartRC-CC1101-Driver-Lib
// (ELECHOUSE) pour l'initialisation et la calibration du CC1101.
#pragma once
#include <stdint.h>

namespace radio {

// Initialise le CC1101 (SPI, fréquence, OOK, mode série asynchrone sur GDO0).
// Renvoie false si le CC1101 ne répond pas (vérification du registre VERSION).
bool init();

// Émet une commande : préambule + REPETITIONS trames. Bloquant (~0,5 s).
void emettre(uint8_t commande, uint32_t adresse, uint8_t compteur);

// Séquence côté « nouvelle télécommande » pour l'appairage (notice p.23) :
// HAUT+BAS, puis STOP. À lancer après avoir mis le moteur en mode ajout avec
// la vraie télécommande. compteur / compteur2 : deux valeurs successives.
void appairer(uint32_t adresse, uint8_t compteur, uint8_t compteur2);

}  // namespace radio
