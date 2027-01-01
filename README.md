# Wistar volet MQTT : piloter des volets Wistar depuis Home Assistant

Un **ESP32 + un module radio CC1101** (une dizaine d'euros en tout) qui se fait passer
pour une **télécommande Wistar supplémentaire**. Les volets se pilotent ensuite depuis
**Home Assistant** via **MQTT** (HAUT / STOP / BAS), et votre télécommande d'origine
continue de fonctionner normalement.

- Télécommande testée : **Wistar WSRE1101N** (1 canal, 433,93 MHz, « code tournant »).
- Le protocole n'était connu d'aucun outil libre (RFXCom, rtl_433, RFLink) : il a été
  décodé pour ce projet et est décrit plus bas.
- Émission uniquement : l'ESP envoie des ordres, il ne lit pas la position des volets.

> Projet personnel partagé tel quel, sans garantie. Testé sur deux volets Wistar.
> Retours bienvenus, surtout pour d'autres modèles de télécommandes Wistar.

---

## Sommaire

1. [Principe](#principe)
2. [Matériel](#matériel)
3. [Câblage](#câblage)
4. [Installation du logiciel](#installation-du-logiciel)
5. [Configuration (`config.h`)](#configuration-configh)
6. [Premier démarrage](#premier-démarrage)
7. [Appairage avec le moteur](#appairage-avec-le-moteur)
8. [Home Assistant](#home-assistant)
9. [Commandes série](#commandes-série-mise-au-point)
10. [Le protocole Wistar](#le-protocole-wistar-wsre1101n)
11. [Dépannage](#dépannage)
12. [Organisation du code](#organisation-du-code)

---

## Principe

Un moteur Wistar peut mémoriser **jusqu'à 15 télécommandes**. L'ESP32 est appairé comme
une télécommande de plus, avec **sa propre adresse** et **son propre compteur**. Il n'a
donc pas besoin de copier ni de suivre votre vraie télécommande.

```
Home Assistant ──MQTT──> ESP32 ──SPI──> CC1101 ~~~ 433,93 MHz ~~~> moteur du volet
```

## Matériel

| Élément | Remarque |
|---|---|
| **ESP32** | Testé avec un ESP32-DevKitC / WROOM-32 (AZ-Delivery, 38 broches). Tout ESP32 classique convient. |
| **Module CC1101 433 MHz** | Bien prendre la version **433 MHz** (il existe des versions 868 MHz). |
| **Antenne** | **Obligatoire.** L'antenne hélicoïdale livrée avec le module, ou un fil droit de **17,3 cm** (quart d'onde à 433 MHz) soudé sur la sortie antenne. |
| Câble USB + alimentation 5 V | Prenez une alimentation correcte : un chargeur trop faible fait redémarrer l'ESP en boucle. |
| 8 fils Dupont femelle-femelle | |

## Câblage

Le CC1101 fonctionne **uniquement en 3,3 V** : ne jamais le brancher sur le 5 V.
Il se branche directement sur l'ESP32 (pas besoin d'adaptateur de niveau).

| CC1101 | ESP32 (GPIO) |
|---|---|
| GND | GND |
| VCC | **3V3** |
| GDO0 | 4 |
| CSN | 5 |
| SCK | 18 |
| MOSI (SI) | 23 |
| MISO (SO) | 19 |
| GDO2 | non connecté |

Sur les modules CC1101 courants à 8 broches numérotées, l'ordre est en général :
1 GND, 2 VCC, 3 GDO0, 4 CSN, 5 SCK, 6 MOSI, 7 MISO, 8 GDO2. **Vérifiez la sérigraphie
de votre module**, l'ordre peut changer d'un fabricant à l'autre.

Les broches se changent dans `config.h` si besoin.

## Installation du logiciel

Le projet se compile avec l'**[Arduino IDE](https://www.arduino.cc/en/software)**
(version 2 conseillée).

1. **Ajouter les cartes ESP32** : menu **Outils > Carte > Gestionnaire de cartes**,
   chercher **esp32** et installer **« esp32 » par Espressif Systems**.
2. **Installer les deux bibliothèques** : menu **Outils > Gérer les bibliothèques**, puis :
   - **PubSubClient** (par Nick O'Leary), version 2.8 ;
   - **SmartRC-CC1101-Driver-Lib** (par LSatan), **version 3.0.2 ou plus**.
     Les versions 2.x ne conviennent pas.
3. **Télécharger ce dépôt** (bouton vert **Code > Download ZIP**, puis décompresser).
4. Ouvrir **`VoletWistar/VoletWistar.ino`** dans l'Arduino IDE. Les autres fichiers
   du dossier (`config.h`, `radio.cpp`…) s'ouvrent en onglets.
   Le fichier `.ino` doit rester dans un dossier qui porte le même nom (`VoletWistar`).
5. Choisir la carte : **Outils > Carte > esp32 > ESP32 Dev Module**.

Testé avec le paquet de cartes esp32 3.3.10, PubSubClient 2.8 et SmartRC-CC1101-Driver-Lib 3.0.2.

## Configuration (`config.h`)

Tout se règle dans l'onglet **`config.h`**. Trois choses à remplir :

### 1. WiFi

```cpp
#define WIFI_SSID        "VOTRE_WIFI"
#define WIFI_PASSWORD    "VOTRE_MOT_DE_PASSE_WIFI"
```

### 2. MQTT

```cpp
#define MQTT_HOST        "192.168.1.XX"   // IP du broker (souvent celle de Home Assistant)
#define MQTT_PORT        1883
#define MQTT_USER        "VOTRE_UTILISATEUR_MQTT"   // "" si pas d'authentification
#define MQTT_PASSWORD    "VOTRE_MOT_DE_PASSE_MQTT"
```

### 3. Les volets et leur adresse

```cpp
static constexpr Volet VOLETS[] = {
    { "salon", 0x5A3CFF, 0x80 },
};
```

- `"salon"` : nom du volet, utilisé dans les topics MQTT et dans Home Assistant
  (pas d'espace ni d'accent).
- `0x5A3CFF` : **adresse de la télécommande émulée**, à inventer :
  - 4 chiffres hexadécimaux au hasard, **suivis de `FF`** ;
  - **le dernier octet doit être `FF`** : avec une autre valeur, le moteur accepte
    l'appairage mais ignore ensuite la plupart des commandes (voir le protocole) ;
  - différente de votre vraie télécommande, et différente pour chaque ligne.
- `0x80` : valeur de départ du compteur. Laissez `0x80`.

Le fichier contient une vérification : tant qu'une adresse vaut `0x000000` ou ne finit
pas par `FF`, **la compilation s'arrête** avec un message qui l'explique.

**Plusieurs volets :**
- Si vos volets réagissent tous à la même télécommande et que vous voulez les commander
  ensemble, **une seule ligne suffit** : l'appairage les associe tous en même temps.
- Pour des volets commandés séparément, une ligne par volet (avec une adresse
  différente), et un appairage par volet. Jusqu'à 10 volets (chiffres 0 à 9 en série).

Les autres réglages (fréquence, timings) sont déjà ajustés : **ne les modifiez pas**
sans raison, les moteurs sont sensibles aux durées.

> ⚠️ Une fois `config.h` rempli, il contient vos mots de passe : ne le publiez pas.

## Premier démarrage

1. Brancher l'ESP32 en USB.
2. Choisir le port : **Outils > Port** (COM3, COM4… sous Windows, `/dev/ttyUSB0` sous Linux).
3. Cliquer sur **Téléverser** (bouton flèche). Si le téléversement bloque sur
   `Connecting...`, maintenir le bouton **BOOT** de l'ESP32 jusqu'à ce qu'il démarre.
4. Ouvrir le **moniteur série** (**Outils > Moniteur série**), régler la vitesse sur
   **115200 bauds**. Vous devez voir :

   ```
   [CC1101] détecté et configuré.
   Prêt. Série : h/s/b=commandes, a=HAUT+BAS, p=appairage, chiffre=volet, i=infos.
   [MQTT] connecté.
   ```

   Si vous lisez `[CC1101] NON détecté`, vérifiez le câblage SPI (voir [Dépannage](#dépannage)).

La box refuse parfois la première connexion WiFi : l'ESP réessaie tout seul toutes les
10 secondes.

## Appairage avec le moteur

Méthode « **copie** » de la notice Wistar : la vraie télécommande reste appairée.
Volets sous tension, ESP32 allumé à portée des volets.

1. Sur la **vraie télécommande** : appuyer sur **HAUT et BAS en même temps**.
   Ils doivent être vraiment simultanés, sinon la télécommande envoie juste BAS.
2. Toujours sur la vraie, dans les 10 secondes : appuyer **8 fois sur STOP**.
   → le volet fait un **va-et-vient** (petit mouvement haut/bas).
3. Sur l'**ESP32**, lancer l'appairage, au choix :
   - en série : taper `p` (après avoir choisi le volet avec son chiffre s'il y en a plusieurs) ;
   - en MQTT : publier n'importe quel message sur `volet-tx/<nom>/pair`.

   L'ESP envoie HAUT+BAS puis STOP 1,5 s plus tard.
4. Le volet refait un **va-et-vient** : c'est appairé.

Essayez ensuite `h` (HAUT), `s` (STOP), `b` (BAS) dans le moniteur série.

**Le compteur** de chaque volet est gardé dans la mémoire flash de l'ESP (il survit aux
coupures de courant et aux mises à jour du programme). Ne l'effacez pas : laissez
**Outils > Erase All Flash Before Sketch Upload** sur **Disabled** (réglage par défaut).
Sinon le moteur pourrait refuser les commandes et il faudrait refaire l'appairage.

## Home Assistant

Il faut l'intégration **MQTT** de Home Assistant reliée à votre broker (Mosquitto).

### Découverte automatique (par défaut)

Avec `ENABLE_DISCOVERY 1`, chaque volet apparaît tout seul comme entité **`cover`**
(appareil « Volet TX »), avec les boutons ouvrir / stop / fermer. Rien d'autre à faire.

Le volet est en mode **optimiste** : Home Assistant ne connaît pas la position réelle
(l'ESP émet seulement), il affiche la dernière commande envoyée.

### Topics MQTT

| Topic | Rôle |
|---|---|
| `volet-tx/<nom>/set` | commande : `OPEN` (ou `HAUT`), `CLOSE` (ou `BAS`), `STOP` |
| `volet-tx/<nom>/pair` | lance l'appairage (contenu du message indifférent) |
| `volet-tx/status` | disponibilité : `online` / `offline` |

Le préfixe `volet-tx` se change avec `MQTT_BASE` dans `config.h`.

### Configuration manuelle (si `ENABLE_DISCOVERY 0`)

Dans `configuration.yaml` :

```yaml
mqtt:
  cover:
    - name: "Salon"
      unique_id: volettx_salon
      command_topic: "volet-tx/salon/set"
      payload_open: "OPEN"
      payload_close: "CLOSE"
      payload_stop: "STOP"
      optimistic: true
      availability_topic: "volet-tx/status"
```

Pour avoir l'appairage sous forme de bouton dans Home Assistant (facultatif) :

```yaml
mqtt:
  button:
    - name: "Appairer volet salon"
      command_topic: "volet-tx/salon/pair"
      payload_press: "1"
```

## Commandes série (mise au point)

Moniteur série à 115200 bauds :

| Touche | Action |
|---|---|
| `h` / `s` / `b` | HAUT / STOP / BAS |
| `p` | appairage (HAUT+BAS, puis STOP 1,5 s après) |
| `a` | HAUT+BAS seul |
| `0` … `9` | choisit le volet courant (ordre des lignes de `VOLETS`) |
| `i` | infos : état WiFi / MQTT, fréquence, adresse et compteur de chaque volet |
| `n` + 2 chiffres hexa | fixe le compteur du volet courant (ex. `n7f`), à éviter après appairage |

Dans le moniteur série de l'Arduino IDE, tapez la lettre dans la zone de saisie
puis **Entrée**. Le réglage de fin de ligne n'a pas d'importance.

## Le protocole Wistar WSRE1101N

Pour ceux que ça intéresse, ou qui voudraient l'adapter à un autre matériel.

### Radio

- **433,93 MHz**, modulation **OOK** (porteuse allumée / éteinte).
- Codage **Manchester**, demi-symbole d'environ **405 µs** :
  bit **1** = porteuse puis silence, bit **0** = silence puis porteuse.

### Déroulement d'un appui

1. **Préambule** : ~440 demi-symboles alternés (porteuse / silence), ~180 ms, qui se
   termine par une porteuse.
2. **Silence de 4,06 ms.**
3. **Trame** (~52 ms), puis **silence de 6,19 ms**, trame répétée à l'identique :
   - **4 trames** = appui court ;
   - 8 trames ou plus = appui long (un STOP long envoie le volet à sa position favorite).

Les moteurs sont exigeants sur les deux silences : avec 4,5 ms et 6,6 ms, une partie
des commandes était ignorée.

### Contenu d'une trame

1 bit de départ à `1`, puis **8 octets** `o0 … o7`, poids fort en premier.

Notations : `C` = commande, `A` = adresse sur 24 bits (`A0 A1 A2`), `N` = compteur 8 bits,
`K` = octet de contrôle.

| Octet | Valeur |
|---|---|
| o0, o1, o7 | `K` |
| o2 | `K ⊕ C` |
| o3, o4, o5 | `K ⊕ A0`, `K ⊕ A1`, `K ⊕ A2` |
| o6 | `N ⊕ C` |

- **`K` = CRC-8** (polynôme `0x07`, valeur initiale `0x00`, sans réflexion ni XOR final,
  c'est-à-dire CRC-8/SMBUS) calculé sur les 5 octets `C, A0, A1, A2, o6`.
  Il sert à la fois de contrôle et de masque.
- **Commande `C`** = masque de bits des touches :
  HAUT `0x80`, STOP `0x40`, BAS `0x20`, **HAUT+BAS `0xA0`** (sert à l'appairage).
- **Compteur `N`** : **baisse de 1 à chaque appui**, sur 8 bits (après `0x00` vient
  `0xFF`). Il est en clair : le « code tournant » n'est pas chiffré.
- **Adresse `A`** : propre à chaque télécommande. Sur les télécommandes observées, le
  **dernier octet vaut toujours `0xFF`**. C'est probablement un **masque de canaux**
  (`0xFF` = tous les canaux ; les modèles multicanaux WSRE103-4C/-8C/-16C utilisent sans
  doute la même électronique). En pratique, une adresse qui ne finit pas par `FF` est
  apprise par le moteur, mais ses commandes sont presque toujours ignorées.

Pour décoder une trame reçue : `C = o2 ⊕ o0`, `A = (o3, o4, o5) ⊕ o0`, `N = o6 ⊕ C`,
puis vérifier `o0 = o1 = o7 = CRC-8(C, A0, A1, A2, o6)`.

Exemple (adresse fictive `0x5A3CFF`, HAUT, compteur `0x24`) :
`4e 4e ce 14 72 b1 a4 4e`.

### Appairage (notice Wistar)

- **Moteur vierge** : mise sous tension → va-et-vient → HAUT+BAS → STOP dans les 10 s
  → va-et-vient.
- **Ajout d'une télécommande (copie)** : sur une télécommande déjà appairée, HAUT+BAS
  puis 8× STOP (va-et-vient) ; sur la nouvelle, HAUT+BAS puis STOP (va-et-vient).

## Dépannage

| Symptôme | Piste |
|---|---|
| `[CC1101] NON détecté` | Câblage SPI (SCK 18, MISO 19, MOSI 23, CSN 5), alimentation **3V3**, masse commune. |
| Pas de va-et-vient à l'appairage | Refaire l'étape 1 avec HAUT+BAS vraiment simultanés ; lancer `p` dans les 10 s ; rapprocher l'ESP. Vérifier l'antenne. |
| Appairé, mais commandes ignorées (ou une sur cinq) | L'adresse ne finit pas par `FF`. La corriger et **refaire l'appairage**. |
| Portée très faible | Antenne absente ou mauvaise ; module CC1101 868 MHz au lieu de 433 MHz. |
| L'ESP redémarre en boucle, `offline` dans MQTT | Alimentation USB trop faible : changer de chargeur ou de câble. |
| Pas de connexion MQTT | `MQTT_HOST`, identifiants, et port 1883 ouvert sur le broker. Taper `i` en série pour voir l'état. |
| Le volet part à mi-hauteur sur STOP | Appui long détecté : vérifier que `REPETITIONS` vaut 4. |
| Commandes refusées après effacement de la flash | Le compteur est reparti de sa valeur de départ : refaire l'appairage. |

## Organisation du code

```
VoletWistar/
├── VoletWistar.ino       # WiFi, MQTT (cover Home Assistant), commandes série
├── config.h              # WiFi, MQTT, broches, radio, liste des volets — À REMPLIR
├── wistar.h / .cpp       # construction des trames (C++ pur)
├── radio.h / .cpp        # CC1101 : initialisation + émission OOK asynchrone (GDO0)
└── store.h / .cpp        # compteur de chaque volet en mémoire flash (Preferences)
```

**Fonctionnement radio** : le CC1101 est placé en mode « série asynchrone » ; l'ESP32
allume et éteint la porteuse en pilotant directement la broche GDO0, au rythme des
demi-symboles Manchester.

## Projets dérivés et compatibilité

- **Portage ESPHome** : [jasonxcool/esphome-rollus-wistar-cover](https://github.com/jasonxcool/esphome-rollus-wistar-cover)
  reprend ce protocole pour piloter les volets sous **ESPHome** (ESP32 + CC1101), sans MQTT
  ni Arduino. Son auteur l'a confirmé fonctionnel sur une télécommande **Rollus PILR-4 /
  Wistar WSRE102-N** — merci à lui pour le retour.
- Les télécommandes de la famille **WSRE / RE** 1 canal à codage **Manchester** (aussi
  distribuées sous les marques Rollus, Fortia, Alpha Motors…) utilisent le même protocole que la
  WSRE1101N et devraient fonctionner. ⚠️ **Le nom du modèle ne suffit pas** : une génération plus
  ancienne de RE101 utilise un tout autre protocole (voir ci-dessous).
- **Une deuxième famille Wistar existe, et n'est _pas_ gérée par ce projet** : codage **PWM**
  (et non Manchester), trame de **72 bits / 9 octets**, et surtout un **code tournant réellement
  chiffré** (bloc de 32 bits, type KeeLoq). On peut la **décoder en réception**, mais **pas**
  fabriquer de trames valides sans la clé fabricant : l'émulation d'une 2ᵉ télécommande (la
  méthode de ce projet) **n'est donc pas possible** sur ces modèles. Modèles confirmés dans cette
  famille (mêmes 72 bits, même chiffrement) :
  - le multicanal **WSRE103-16C** (aussi noté **RE103-16C** selon les marquages) ;
  - plus surprenant, une **RE101** d'une génération **2015** (moteurs Master Motor) : même trame
    72 bits chiffrée, **et non** le code fixe qu'on attendrait d'un modèle « RE » — donc **tous
    les RE101 ne se valent pas**, la génération compte.

  Le chiffrement du code tournant a été **prouvé indépendamment sur les deux modèles** : 20 appuis
  consécutifs du même bouton, aucun octet ne se comporte en compteur, haute entropie, aucun
  CRC reconstituable → bloc de 32 bits chiffré, non re-jouable tel quel.

  Merci à [samitschbernhard-afk](https://github.com/samitschbernhard-afk) et à [59nz8mb722-code](https://github.com/59nz8mb722-code)
  qui ont réalisé et fourni de nombreuses captures de ces modèles (WSRE103-16C et RE101).

## Licence

[MIT](LICENSE) : libre de réutiliser, modifier et partager, en gardant la mention de
licence.

Wistar est une marque de son propriétaire. Projet indépendant, sans lien avec le fabricant.
