# Portage ESP32-C3 — pièges identifiés

Notes de préparation avant câblage/flash, compilées avant réception du matériel
(CC1101 + fer à souder commandés, arrivée prévue samedi). Objectif : piloter
7 volets Profalux **Visio Solaire / gamme Neosol**.

## ⚠️ Point bloquant initial — vérifié et corrigé (2026-08-27)

Hypothèse de départ, à partir de `firmware/main/cc1101.c`, fonction `rx_task()` (ligne ~514) :

```c
static void rx_task(void *pv) {
    strobe(CC_SRX);
    while (s_rx_running) {
        /* TODO: Sample GDO0 with hardware timer + detect preamble + decode bits.
         * This skeleton just polls RSSI and provides infrastructure. */
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    ...
}
```

Ce TODO est **bien réel et toujours présent tel quel** (inchangé depuis le commit `ad3d6d5`,
2026-08-17). L'hypothèse de départ était que ce squelette impliquait que `firmware/` n'a **aucune**
réception fonctionnelle, et qu'il fallait donc porter le mécanisme RMT de
`firmware-capture-test/` vers `firmware/`, ou partir directement de `firmware-capture-test/`
comme base pour le C3.

**Cette hypothèse est fausse — vérification faite par lecture directe du code (pas seulement
suggérée par la doc).** `rx_task()`/`cc1101_rx_start()` est un chemin RX **mort** : son callback
n'est jamais enregistré dans `firmware/`, et le vrai mécanisme RX, actif et fonctionnel, existe
déjà ailleurs dans le **même fichier** `firmware/main/cc1101.c` :

- `cc1101_capture_init()` (ligne ~322) configure un canal RMT RX sur GDO0.
- `decode_from_header()` / `decode_rmt()` (lignes ~340-383) décodent une trame OOK à partir des
  symboles RMT, avec un **scan robuste au bruit** de toutes les en-têtes candidates (silence
  >3500µs), gardant la meilleure trame trouvée parmi les ~10 répétitions d'une rafale HCS30x.
- `cc1101_rx_listen_bits()` (ligne ~430) est **le vrai point d'entrée RX** : bascule la puce en
  RX matérielle, arme la capture RMT, boucle jusqu'à obtenir une trame ≥64 bits ou timeout.
  Documenté explicitement dans `firmware/main/radio.h:4-5` : *« Le driver cc1101 ne fait PAS de RX
  asynchrone (cc1101_rx_start est un squelette) : le seul RX reel est cc1101_rx_listen_bits() »*.
- Ce chemin est appelé par `radio.c` (tâche RX permanente, `radio_start()`) et par l'onglet
  **"Écouter" de l'UI web**, qui fonctionne donc bel et bien
  (`web_ui.c:58` → `radio_listen_once()` → `cc1101_rx_listen_bits()`).

**Comparaison avec `firmware-capture-test/main/cc1101.c`** : ce firmware utilise le même principe
RMT, mais une version **antérieure et moins aboutie** — un seul en-tête candidat (le premier
trouvé, pas de scan multi-en-têtes), pas de gain RX réglable, pas de diagnostics RSSI/FREQEST. Il
possède d'ailleurs le même squelette mort `rx_task()`/`cc1101_rx_start()` (même TODO, même
commit), et son point d'entrée MQTT `listen/start` (`main.c:204`) est câblé dessus par erreur — ce
qui veut dire que ce déclencheur précis ne recevra jamais rien dans `firmware-capture-test/` (son
mode local par bouton, lui, utilise le bon chemin `cc1101_rx_listen_bits()`).

Le README racine confirme que c'est `firmware/` qui est validé au banc (*« Rejeu validé au banc,
le moteur suit une trame rejouée, y compris après la vraie télécommande »*).

`docs/BUGS.md` référence aussi un `SNIFFER.md` comme contournement — **ce fichier n'existe
toujours pas dans le dépôt**, lien mort. `docs/BUGS.md` n'a jamais été mis à jour depuis
l'implémentation du vrai RX RMT (commits `5ad55a0`→`b68499d`, 2026-08-21/22, postérieurs au
`BUGS.md` du 2026-08-17) : l'idée d'un sniffer externe séparé a en réalité été intégrée directement
au firmware principal plutôt que livrée comme outil autonome documenté.

**Conclusion retenue** : `firmware/` a une RX fonctionnelle, et c'est la version la **plus
aboutie** des deux (scan multi-en-têtes robuste au bruit, gain réglable, diagnostics). **Le
portage C3 se fait sur `firmware/`, sans aucun portage RMT depuis `firmware-capture-test/`** —
ce serait un retour en arrière. Le TODO de `rx_task()` reste un vrai bug (code mort, API
asynchrone jamais branchée) mais sans impact sur la capacité de capture réelle du firmware.

## Pièges matériels génériques CC1101 (indépendants du C3)

- **433 vs 868 MHz** : deux variantes visuellement identiques du petit module
  vert. Prendre impérativement la 868, marquage souvent minuscule sur le bord
  du PCB ("CC1101 868MHz Module"). Un module 433 ne captera rien sur Profalux.
- **Pas de 2 mm, pas 2.54** : les pastilles du module vert générique ne sont
  pas au pas Dupont standard, et la rangée côté antenne n'est même pas au même
  pas que le reste. Headers 2 mm rares — soudure directe des fils la plus
  probable.
- **3.3V uniquement** — le CC1101 ne supporte pas le 5V (destruction).
  Toujours vérifier au multimètre la tension réelle du pin utilisé avant de
  brancher, ne pas se fier au silkscreen seul.
- **GDO0 mal aligné** sur certains modules — c'est la broche data critique
  (interrupt), premier fil à re-vérifier si rien ne se capture.

## Pièges spécifiques au portage ESP32-C3

### GPIO de strapping — ne jamais câbler le bus SPI dessus

Sur l'ESP32-C3, **GPIO2, GPIO8 et GPIO9** sont lues au boot pour déterminer le
mode de démarrage. Un câblage SPI/CC1101 dessus a déjà empêché le WiFi de
démarrer correctement une fois le module branché (constaté sur d'autres
projets radio ESP32-C3, cf. issue #454 ESPSomfy-RTS pour un cas quasi
identique avec GPIO2 en MISO).

- Éviter GPIO2, GPIO8, GPIO9 pour MISO/MOSI/SCK/CS/GDO0/GDO2. **Fait** : le
  bloc `CONFIG_OPENPROFALUX_TARGET_C3` de `hardware_config.h` n'utilise que
  3, 4, 5, 6, 7, 10.
- Éviter aussi GPIO20/GPIO21 sur certaines cartes — signalés non listés dans
  certaines interfaces de config malgré un fonctionnement physique correct
  (retour issue #523 ESPSomfy-RTS, C3-DevKitM-1). **Fait**, également évités.
- Découverte pendant le portage : les modules type ESP32-C3-MINI-1 (flash
  intégrée) réservent en plus **GPIO11 à GPIO17** en interne (bus SPI vers la
  flash), non exposés sur la plupart des cartes mini/SuperMini. Ajouté à la
  liste des GPIO évités.
- Découverte pendant le portage : sur une carte C3 mini/SuperMini utilisant
  l'USB natif, **GPIO18/GPIO19** (D-/D+) sont réservés à la console série
  (cf. section USB natif ci-dessous) — évités eux aussi par cohérence.
- Si le WiFi ne se lève plus après branchement du CC1101 : débrancher,
  vérifier boot WiFi seul, rebrancher, tester un autre GPIO si le problème
  persiste.

### Bus SPI : un seul disponible, pas deux

Le C3 n'a qu'**un seul bus SPI généraliste** en ESP-IDF : `SPI2_HOST`.

Contrairement à :
- l'ESP32 classique (`VSPI_HOST` / `HSPI_HOST`, deux bus, cible `external` du
  firmware),
- l'ESP32-S3 (`SPI2_HOST` / `SPI3_HOST`, deux bus).

**`SPI3_HOST` n'existe pas sur le C3.** Retenu : le bloc `CONFIG_OPENPROFALUX_TARGET_C3` utilise
directement `SPI2_HOST`.

### Modification apportée dans `hardware_config.h`

Un vrai 3ᵉ choix a été ajouté (`CONFIG_OPENPROFALUX_TARGET_C3`), sans écraser `external` ni
`m5stack` :

**`Kconfig.projbuild`** :
```
config OPENPROFALUX_TARGET_C3
    bool "ESP32-C3 mini (SPI2_HOST : MISO5 MOSI6 SCK4 CSN7 GDO0 3)"
```

**`hardware_config.h`**, nouveau bloc `#elif defined(CONFIG_OPENPROFALUX_TARGET_C3)` :
- `CC1101_SPI_HOST` → `SPI2_HOST`
- GPIO retenus : `SCK=4`, `MISO=5`, `MOSI=6`, `CS=7`, `GDO0=3`, `GDO2=10` (évite 2, 8, 9, 11-17,
  18, 19, 20, 21) — **pinout à reconfirmer physiquement** selon la carte C3 précise reçue
  (mini/SuperMini vs DevKitM-1, disponibilité des broches diffère selon le revendeur).

### Build

`idf.py set-target esp32c3 && idf.py build` (remplace `set-target esp32` de la
commande Docker du README). ESP-IDF gère nativement le C3 (RISC-V) via
`set-target` — pas de portage de toolchain manuel.

`sdkconfig.defaults` partagé ne contenait aucun réglage Xtensa-spécifique (vérifié) : les seuls
réglages étaient génériques (partition table, WiFi, MQTT, FreeRTOS). Un fichier
`firmware/sdkconfig.defaults.esp32c3` a été créé pour porter les réglages propres à cette cible
(sélection `CONFIG_OPENPROFALUX_TARGET_C3=y` + console USB, voir ci-dessous) — mécanisme officiel
ESP-IDF de surcharge par cible, appliqué automatiquement après le fichier partagé lors d'un
`idf.py set-target esp32c3`, sans toucher au comportement des cibles `external`/`m5stack`.

### USB natif (cartes C3 mini/super-mini)

Certaines cartes C3 (mini, super-mini) utilisent l'USB natif du chip (USB Serial/JTAG) plutôt
qu'un pont série externe (contrairement au DevKitM-1 classique). Retenu par défaut :
`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` dans `sdkconfig.defaults.esp32c3`. **À confirmer une fois
le matériel en main** — si le port série/moniteur ne répond pas après flash, c'est le premier
réglage à revérifier.

## Journal de build C3

### 1. `idf.py build` non exécutable dans l'environnement de rédaction de ce portage

**Problème** : impossible de lancer `idf.py set-target esp32c3 && idf.py build` pour valider
concrètement ce portage.

**Cause** : l'environnement utilisé pour écrire ce portage n'a ni toolchain ESP-IDF installée, ni
accès au daemon Docker (le `Dockerfile.esp-idf`/`docker-compose.yml` du dépôt suppose un daemon
Docker disponible, ce qui n'est pas le cas ici).

**Correction** : une revue statique manuelle a été faite à la place (recherche de tout usage
`VSPI_HOST`/`HSPI_HOST` hors des blocs `EXTERNAL`/`M5STACK` déjà existants, de tout
`xTaskCreatePinnedToCore`/épinglage de tâche sur le cœur 1 — le C3 est mono-cœur RISC-V et un tel
épinglage y échouerait à l'exécution —, et de toute utilisation de périphériques absents sur C3 :
Bluetooth classique, touch sensor, DAC, hall sensor). **Aucun de ces points n'a été trouvé** dans
`firmware/main/*.c` en dehors des blocs `hardware_config.h` déjà neutres pour le C3 : tous les
`xTaskCreate()` du projet sont sans affinité de cœur, `spi_bus_initialize()` utilise
`SPI_DMA_CH_AUTO` (générique, pas de canal DMA codé en dur). Rien d'autre ne semble bloquer la
compilation à première vue, mais **cette revue ne remplace pas un vrai `idf.py build`** — à faire
en priorité dès que possible (poste avec ESP-IDF installé, ou `docker compose run` avec un daemon
Docker actif), avant tout câblage. Le point RMT `mem_block_symbols=512`
(`firmware/main/cc1101.c:322-328`, voir section "Build" ci-dessus) reste en particulier à vérifier
au runtime, pas seulement à la compilation.

## À faire à réception du matériel (samedi)

1. ~~Confirmer quel firmware capture réellement une trame~~ — **fait par lecture de code avant
   réception du matériel** : `firmware/` capture réellement, et est la version la plus aboutie.
2. Capturer une trame de la télécommande Neosol réelle — valide ou infirme la
   compatibilité protocole avec la ligne Visio Solaire (pas testée par
   l'auteur original, qui a des MAI-EMPX / MAI-EMNOE — cf. issue #1 où
   Édouard a le même modèle Neosol 300 et attend encore son CC1101).
3. Vérifier au multimètre/sérigraphie le brochage réel de la carte C3 (mini/SuperMini) reçue
   avant de câbler définitivement — le bloc `hardware_config.h` C3 a été écrit sans le matériel
   en main (voir avertissements ci-dessus).
4. Vérifier si la console série (USB natif) répond bien après flash avec
   `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`.

## Sources

- `docs/BUGS.md` (journal de bugs interne, session 2026-08-10)
- `firmware/main/cc1101.c`, `firmware/main/radio.h`, `firmware/main/radio.c`, `firmware/main/web_ui.c`,
  `firmware-capture-test/main/cc1101.c`, `firmware-capture-test/main/main.c` (comparaison RX)
- [Issue #1 — NeoSol 300 + ESP32S3](https://github.com/Shad107/OpenProfalux/issues/1)
- Guide ESPSomfy-RTS, section C3 mini (issues #454, #523) — même classe de
  piège strapping pin, projet différent mais chip identique
