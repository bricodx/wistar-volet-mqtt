// Émule des télécommandes Wistar pour piloter les volets depuis
// Home Assistant (MQTT), via un ESP32 + CC1101. Émission uniquement.
//
// Commandes de mise au point : ouvrir le moniteur série à 115200 bauds et taper
// une lettre :
//   h = HAUT, s = STOP, b = BAS, a = HAUT+BAS seul, p = appairage (HAUT+BAS puis STOP)
//   un chiffre (0..9) choisit le volet courant ; i = infos
//   n + 2 chiffres hexa (ex. n7f) : fixe le compteur du volet courant
#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>

#include "config.h"
#include "radio.h"
#include "store.h"
#include "wistar.h"

static WiFiClient wifiClient;
static PubSubClient mqtt(wifiClient);
static String topicSet[NB_VOLETS];
static String topicPair[NB_VOLETS];
static const char* TOPIC_STATUS = MQTT_BASE "/status";
static int voletCourant = 0;

// --- actions ---------------------------------------------------------------

static void emettreCommande(int volet, uint8_t commande, const char* nomCmd) {
    if (volet < 0 || volet >= NB_VOLETS) return;
    const uint8_t c = store::compteur(volet, VOLETS[volet].compteur_initial);
    radio::emettre(commande, VOLETS[volet].adresse, c);
    store::setCompteur(volet, (c - 1) & 0xFF);
    Serial.printf("[TX] %s  volet=%s  adresse=0x%06X  compteur=0x%02X\n",
                  nomCmd, VOLETS[volet].nom, (unsigned)VOLETS[volet].adresse, c);
}

static void appairer(int volet) {
    if (volet < 0 || volet >= NB_VOLETS) return;
    const uint8_t c = store::compteur(volet, VOLETS[volet].compteur_initial);
    const uint8_t c2 = (c - 1) & 0xFF;
    radio::appairer(VOLETS[volet].adresse, c, c2);
    store::setCompteur(volet, (c2 - 1) & 0xFF);
    Serial.printf("[TX] APPAIRAGE  volet=%s  adresse=0x%06X  (compteurs 0x%02X, 0x%02X)\n",
                  VOLETS[volet].nom, (unsigned)VOLETS[volet].adresse, c, c2);
}

// --- MQTT ------------------------------------------------------------------

static void onMqtt(char* topic, byte* payload, unsigned int len) {
    String t(topic);
    String p;
    for (unsigned int i = 0; i < len; i++) p += (char)payload[i];
    p.trim();
    p.toUpperCase();
    for (int v = 0; v < NB_VOLETS; v++) {
        if (t == topicPair[v]) {
            appairer(v);
            return;
        }
        if (t == topicSet[v]) {
            if (p == "OPEN" || p == "HAUT") emettreCommande(v, wistar::CMD_HAUT, "HAUT");
            else if (p == "CLOSE" || p == "BAS") emettreCommande(v, wistar::CMD_BAS, "BAS");
            else if (p == "STOP") emettreCommande(v, wistar::CMD_STOP, "STOP");
            else Serial.printf("[MQTT] commande inconnue : %s\n", p.c_str());
            return;
        }
    }
}

#if ENABLE_DISCOVERY
static void publierDecouverte() {
    for (int v = 0; v < NB_VOLETS; v++) {
        char topic[96], payload[640];
        snprintf(topic, sizeof(topic), DISCOVERY_PREFIX "/cover/volettx_%s/config", VOLETS[v].nom);
        snprintf(payload, sizeof(payload),
                 "{\"name\":\"%s\",\"uniq_id\":\"volettx_%s\","
                 "\"cmd_t\":\"%s\",\"pl_open\":\"OPEN\",\"pl_cls\":\"CLOSE\",\"pl_stop\":\"STOP\","
                 "\"opt\":true,\"avty_t\":\"%s\",\"pl_avail\":\"online\",\"pl_not_avail\":\"offline\","
                 "\"dev\":{\"ids\":[\"volet-tx\"],\"name\":\"Volet TX\","
                 "\"mdl\":\"ESP32+CC1101\",\"mf\":\"DIY\"}}",
                 VOLETS[v].nom, VOLETS[v].nom, topicSet[v].c_str(), TOPIC_STATUS);
        mqtt.publish(topic, payload, true);
    }
}
#endif

static void reconnecterMqtt() {
    if (mqtt.connected() || WiFi.status() != WL_CONNECTED) return;
    bool ok = (strlen(MQTT_USER) > 0)
                  ? mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD, TOPIC_STATUS, 0, true, "offline")
                  : mqtt.connect(MQTT_CLIENT_ID, TOPIC_STATUS, 0, true, "offline");
    if (!ok) return;
    mqtt.publish(TOPIC_STATUS, "online", true);
    for (int v = 0; v < NB_VOLETS; v++) {
        mqtt.subscribe(topicSet[v].c_str());
        mqtt.subscribe(topicPair[v].c_str());
    }
#if ENABLE_DISCOVERY
    publierDecouverte();
#endif
    Serial.println("[MQTT] connecté.");
}

// --- série (mise au point) -------------------------------------------------

static void traiterSerie() {
    while (Serial.available()) {
        char c = Serial.read();
        if (c >= '0' && c <= '9') {
            voletCourant = c - '0';
            Serial.printf("Volet courant : %d\n", voletCourant);
        } else if (c == 'h') emettreCommande(voletCourant, wistar::CMD_HAUT, "HAUT");
        else if (c == 's') emettreCommande(voletCourant, wistar::CMD_STOP, "STOP");
        else if (c == 'b') emettreCommande(voletCourant, wistar::CMD_BAS, "BAS");
        else if (c == 'a') emettreCommande(voletCourant, wistar::CMD_APPAIRAGE, "HAUT+BAS");
        else if (c == 'p') appairer(voletCourant);
        else if (c == 'n') {  // n + 2 chiffres hexa : fixe le compteur (mise au point)
            char hex[3] = {0, 0, 0};
            Serial.setTimeout(500);
            if (Serial.readBytes(hex, 2) == 2) {
                const uint8_t v = static_cast<uint8_t>(strtoul(hex, nullptr, 16));
                store::setCompteur(voletCourant, v);
                Serial.printf("Compteur du volet %d fixé à 0x%02X\n", voletCourant, v);
            }
        } else if (c == 'i') {
            Serial.printf("WiFi=%s  MQTT=%s  volet=%d/%d  freq=%.3f MHz\n",
                          WiFi.status() == WL_CONNECTED ? "ok" : "non",
                          mqtt.connected() ? "ok" : "non", voletCourant, NB_VOLETS, FREQ_MHZ);
            for (int v = 0; v < NB_VOLETS; v++)
                Serial.printf("  volet %d : %s  adresse=0x%06X  compteur=0x%02X\n", v,
                              VOLETS[v].nom, (unsigned)VOLETS[v].adresse,
                              store::compteur(v, VOLETS[v].compteur_initial));
        }
    }
}

// --- setup / loop ----------------------------------------------------------

void setup() {
    Serial.begin(115200);
    delay(300);
    Serial.println("\nvolet-tx : émetteur Wistar (émission seule).");
    store::begin();

    if (radio::init()) {
        Serial.println("[CC1101] détecté et configuré.");
    } else {
        Serial.println("[CC1101] NON détecté : vérifiez le câblage SPI (SCK/MISO/MOSI/CS).");
    }

    for (int v = 0; v < NB_VOLETS; v++) {
        topicSet[v] = String(MQTT_BASE "/") + VOLETS[v].nom + "/set";
        topicPair[v] = String(MQTT_BASE "/") + VOLETS[v].nom + "/pair";
    }

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    mqtt.setServer(MQTT_HOST, MQTT_PORT);
    mqtt.setBufferSize(768);
    mqtt.setCallback(onMqtt);

    Serial.println("Prêt. Série : h/s/b=commandes, a=HAUT+BAS, p=appairage, chiffre=volet, i=infos.");
}

void loop() {
    static uint32_t dernierMqtt = 0;
    static uint32_t dernierWifi = 0;
    // WiFi perdu ou premier essai refusé par la box : on relance toutes les 10 s
    if (WiFi.status() != WL_CONNECTED && millis() - dernierWifi > 10000) {
        dernierWifi = millis();
        Serial.println("[WiFi] non connecté, nouvel essai.");
        WiFi.disconnect();
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    if (WiFi.status() == WL_CONNECTED && !mqtt.connected() && millis() - dernierMqtt > 3000) {
        dernierMqtt = millis();
        reconnecterMqtt();
    }
    mqtt.loop();
    traiterSerie();
}
