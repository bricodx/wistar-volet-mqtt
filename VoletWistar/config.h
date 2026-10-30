// Réglages du projet (ESP32 + CC1101). Tout ce qui est à adapter est ici.
//
// À REMPLIR avant de compiler :
//   1. WiFi
//   2. MQTT (broker Home Assistant / Mosquitto)
//   3. l'adresse de chaque télécommande émulée (tout en bas)
//
// ATTENTION : ne publiez jamais ce fichier une fois rempli (mots de passe).
#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------------
// 1. WiFi  — À REMPLIR
// ---------------------------------------------------------------------------
#define WIFI_SSID        "VOTRE_WIFI"
#define WIFI_PASSWORD    "VOTRE_MOT_DE_PASSE_WIFI"

// ---------------------------------------------------------------------------
// 2. MQTT  — À REMPLIR
// ---------------------------------------------------------------------------
#define MQTT_HOST        "192.168.1.XX"   // adresse IP du broker (Home Assistant / Mosquitto)
#define MQTT_PORT        1883
#define MQTT_USER        "VOTRE_UTILISATEUR_MQTT"   // "" si pas d'authentification
#define MQTT_PASSWORD    "VOTRE_MOT_DE_PASSE_MQTT"
#define MQTT_BASE        "volet-tx"       // préfixe des topics
#define MQTT_CLIENT_ID   "volet-tx"       // doit être unique sur le broker

// Publier la configuration d'auto-découverte Home Assistant (entités « cover ») ?
#define ENABLE_DISCOVERY 1
#define DISCOVERY_PREFIX "homeassistant"

// ---------------------------------------------------------------------------
// Brochage ESP32 <-> CC1101  (ESP32-DevKitC / WROOM-32, SPI matériel VSPI)
// À changer seulement si vous câblez autrement.
// ---------------------------------------------------------------------------
#define PIN_SCK   18
#define PIN_MISO  19
#define PIN_MOSI  23
#define PIN_CS     5
#define PIN_GDO0   4      // données OOK asynchrones (pilotées par l'ESP en émission)

// ---------------------------------------------------------------------------
// Radio
// ---------------------------------------------------------------------------
// Fréquence visée : 433,93 MHz (celle de la vraie télécommande). Sur le module
// d'origine, le CC1101 sortait ~8 kHz trop haut, d'où 433,922. Le récepteur du
// moteur est assez large : en cas de doute, laisser cette valeur.
#define FREQ_MHZ        433.922f
#define PA_DBM          10        // puissance d'émission (dBm)

// Timings Manchester (µs), calés sur la vraie télécommande. NE PAS MODIFIER :
// les moteurs sont sensibles aux silences (4,06 ms et 6,19 ms).
// La boucle ajoute ~3-4 µs par demi-symbole : valeurs réglées pour obtenir ~405 µs.
#define TE_HAUT_US      402
#define TE_BAS_US       400
#define PREAMBULE_PAIRES         220    // 220 hauts / 219 bas ≈ 179 ms, finit par un haut
#define SILENCE_APRES_PREAMBULE  4060   // µs, après le dernier haut du préambule
#define SILENCE_ENTRE_TRAMES     6190   // µs, comme la vraie (rythme 58,7 ms)
#define REPETITIONS              4      // 4 = appui court. 8 et plus = appui long
                                        // (un STOP long envoie le volet à sa position favorite)

// ---------------------------------------------------------------------------
// 3. Volets pilotés  — À REMPLIR
//
// Chaque ligne = une télécommande émulée, avec sa propre adresse 24 bits.
//   - Inventez une adresse : 4 premiers chiffres hexa au hasard, puis FF.
//     Exemple : 0x5A3CFF, 0xB71EFF...
//   - Le dernier octet DOIT valoir 0xFF : sinon le moteur apprend bien la
//     télécommande (va-et-vient) mais ignore la plupart de ses commandes.
//   - L'adresse doit être différente de celle de votre vraie télécommande et
//     différente pour chaque ligne.
//   - Ne changez plus l'adresse après l'appairage (sinon il faut ré-appairer).
//
// Un volet = un appairage. Si plusieurs volets écoutent déjà la même vraie
// télécommande et que vous voulez les piloter ensemble, une seule ligne suffit :
// l'appairage par copie les associe tous en une fois.
// ---------------------------------------------------------------------------
struct Volet {
    const char* nom;               // sert au topic MQTT : volet-tx/<nom>/set (sans espace ni accent)
    uint32_t    adresse;           // 24 bits, finissant par FF
    uint8_t     compteur_initial;  // valeur de départ (le compteur décroît ensuite)
};

static constexpr Volet VOLETS[] = {
    { "salon", 0x000000, 0x80 },   // <-- remplacez 0x000000 par votre adresse (ex. 0x5A3CFF)
    // { "chambre", 0x000000, 0x80 },
};
static constexpr int NB_VOLETS = sizeof(VOLETS) / sizeof(VOLETS[0]);

// Vérifications à la compilation : rappellent de remplir les adresses.
constexpr bool adressesValides(int i = 0) {
    return i >= NB_VOLETS ||
           (VOLETS[i].adresse != 0 && VOLETS[i].adresse <= 0xFFFFFF &&
            (VOLETS[i].adresse & 0xFF) == 0xFF && adressesValides(i + 1));
}
static_assert(adressesValides(),
              "config.h : chaque volet doit avoir une adresse non nulle, de 24 bits, "
              "finissant par FF (ex. 0x5A3CFF)");
