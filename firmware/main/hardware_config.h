/*
 * hardware_config.h - Multi-target hardware definitions
 *
 * Target External : ESP32-WROOM DevKit + CC1101 breakout externe
 * Target M5Stack  : M5Stack ATOM Lite (=ESP32-PICO)
 */
#ifndef HARDWARE_CONFIG_H
#define HARDWARE_CONFIG_H

/* Indispensable : les CONFIG_OPENPROFALUX_TARGET_* viennent de la. Sans cet
 * include, tout fichier qui inclut hardware_config.h avant un en-tete IDF
 * (profalux.c, mqtt_bridge.c) declenche le #error de fin de fichier. */
#include "sdkconfig.h"

/* ═══════════════════════════════════════════════════════════════
 * Select target at compile time via sdkconfig or CMake
 * ═══════════════════════════════════════════════════════════════ */

#if defined(SIM_MODE)

    /* ─── PC simulation - no real hardware ─── */
    #define TARGET_NAME               "sim"
    #define CC1101_PIN_CS             (-1)
    #define CC1101_PIN_GDO0           (-1)
    #define LED_PIN                   (-1)

#elif defined(CONFIG_OPENPROFALUX_TARGET_EXTERNAL)

    /* ─── Target External: ESP32 DevKit ─── */
    #define TARGET_NAME               "external"

    /* CC1101 SPI pins (=VSPI par défaut ESP32) */
    #define CC1101_SPI_HOST           VSPI_HOST
    #define CC1101_PIN_MISO           19
    #define CC1101_PIN_MOSI           23
    #define CC1101_PIN_SCK            18
    #define CC1101_PIN_CS              5
    #define CC1101_PIN_GDO0            4  /* Interrupt data */
    #define CC1101_PIN_GDO2            2  /* Debug (optional) */
    #define CC1101_SPI_FREQ_HZ  6000000  /* 6 MHz safe */

    /* Optional debug buttons (=disabled by default, trigger via MQTT/HA) */
    #define BTN_PIN_DEBUG_UP          -1
    #define BTN_PIN_DEBUG_STOP        -1
    #define BTN_PIN_DEBUG_DOWN        -1

    /* LED status (=built-in blue LED devkit) */
    #define LED_PIN                    2
    #define LED_ACTIVE_HIGH           1

#elif defined(CONFIG_OPENPROFALUX_TARGET_M5STACK)

    /* ─── Target M5Stack ATOM Lite ESP32-PICO-D4 ─── */
    /* Câblage Dupont femelle-femelle sur bottom header ATOM Lite */
    #define TARGET_NAME               "m5stack_atom"

    /* CC1101 SPI - tous pins sur bottom header ATOM Lite (=Dupont-friendly) */
    #define CC1101_SPI_HOST           HSPI_HOST
    #define CC1101_PIN_MISO           33  /* bottom G33 - 🟢 vert */
    #define CC1101_PIN_MOSI           23  /* bottom G23 - 🟡 jaune */
    #define CC1101_PIN_SCK            19  /* bottom G19 - 🔵 bleu */
    #define CC1101_PIN_CS             22  /* bottom G22 - ⚪ blanc */
    #define CC1101_PIN_GDO0           25  /* bottom G25 - 🟠 orange */
    #define CC1101_PIN_GDO2           21  /* bottom G21 - 🟣 violet (optionnel) */
    #define CC1101_SPI_FREQ_HZ  4000000

    /* VCC = 3.3V bottom - 🔴 rouge / GND = bottom - ⚫ noir */
    /* Aucun bouton — tout via MQTT/HA */

    /* LED RGB (=WS2812 pin 27) */
    #define LED_PIN                   27
    #define LED_ACTIVE_HIGH           1
    #define LED_IS_WS2812             1

#elif defined(CONFIG_OPENPROFALUX_TARGET_C3)

    /* ─── Target ESP32-C3 mini/SuperMini générique ───
     * Le C3 n'a qu'UN SEUL bus SPI généraliste (SPI2_HOST) : contrairement à
     * l'ESP32 classique (VSPI_HOST/HSPI_HOST, cf. cibles ci-dessus) ou à l'ESP32-S3
     * (SPI2_HOST/SPI3_HOST), SPI3_HOST n'existe pas sur cette puce. */
    #define TARGET_NAME               "esp32c3"

    /* GPIO choisis en évitant :
     *  - 2, 8, 9  : broches de strapping, lues au boot (mode de démarrage). Un
     *               câblage SPI dessus a déjà empêché le WiFi de démarrer sur
     *               d'autres projets radio ESP32-C3 (cf. issue #454 ESPSomfy-RTS).
     *  - 11 à 17  : réservées à la flash SPI interne sur les modules type
     *               ESP32-C3-MINI-1 (non exposées sur la plupart des cartes mini).
     *  - 18, 19   : USB natif (D-/D+), utilisé ici pour la console série
     *               (CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG, cf. sdkconfig.defaults.esp32c3).
     *  - 20, 21   : évitées par prudence — signalées comme non listées dans
     *               certaines interfaces de config malgré un fonctionnement
     *               physique correct (retour issue #523 ESPSomfy-RTS, C3-DevKitM-1).
     * ATTENTION : la disponibilité physique exacte de ces GPIO dépend du
     * revendeur de la carte C3 mini/SuperMini utilisée — à reconfirmer au
     * multimètre/sérigraphie à réception du matériel avant câblage définitif
     * (voir docs/WIRING.md). */
    #define CC1101_SPI_HOST           SPI2_HOST
    #define CC1101_PIN_SCK             4
    #define CC1101_PIN_MISO            5
    #define CC1101_PIN_MOSI            6
    #define CC1101_PIN_CS              7
    #define CC1101_PIN_GDO0            3  /* Interrupt data */
    #define CC1101_PIN_GDO2           10  /* Debug (optional) */
    #define CC1101_SPI_FREQ_HZ  4000000  /* prudent, aligné sur la cible M5Stack */

    /* Optional debug buttons (=disabled by default, trigger via MQTT/HA) */
    #define BTN_PIN_DEBUG_UP          -1
    #define BTN_PIN_DEBUG_STOP        -1
    #define BTN_PIN_DEBUG_DOWN        -1

    /* LED status : NON câblée sur le GPIO de LED embarquée par défaut de
     * certaines cartes C3 mini/SuperMini, car celle-ci est souvent sur GPIO8
     * (=strapping, cf. ci-dessus). GPIO1 choisi par défaut, prudent mais sans
     * LED visible tant que la carte réelle n'a pas été identifiée. */
    #define LED_PIN                    1
    #define LED_ACTIVE_HIGH           1

#else
    #error "Please select CONFIG_OPENPROFALUX_TARGET_EXTERNAL, CONFIG_OPENPROFALUX_TARGET_M5STACK or CONFIG_OPENPROFALUX_TARGET_C3"
#endif

/* ═══════════════════════════════════════════════════════════════
 * KEELOQ / Profalux constants (=target-independent)
 * ═══════════════════════════════════════════════════════════════ */

/* Valeurs MESUREES sur l'air le 2026-08-10 (captures/2026-08-10-profalux-868). */
#define PROFALUX_FREQ_HZ          868425000UL  /* 868,425 MHz (etait 868,350 = hors bande) */
#define PROFALUX_TE_US                  455    /* element de base T_E mesure */
#define PROFALUX_BIT_TIME_US           1365    /* periode de bit = 3*Te */
#define PROFALUX_PREAMBLE_ELEMENTS       23    /* 23 alternances de Te */
#define PROFALUX_PREAMBLE_US            455    /* = Te */
#define PROFALUX_HEADER_US             4450    /* silence mesure 4420-4491 us */
#define PROFALUX_REPEAT_COUNT            10  /* HCS301 typical */
#define PROFALUX_PAIR_FRAMES             60  /* 1 par seconde */
#define PROFALUX_PAIR_DELAY_MS         1000

#endif /* HARDWARE_CONFIG_H */
