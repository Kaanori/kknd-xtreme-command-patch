#pragma once
#include <stdint.h>
/* Spieladressen je Exe-Fassung. Erkannt wird die Fassung an den Bytes der Tick-Funktion. */
typedef struct {
    const char *name;
    uint32_t tick_fn, tick, trigger, trigger_check; uint8_t trigger_check_bytes[4];
    uint32_t solo, ich, bild_ms, bild_h, bild_b, karte, breite, hoehe;
    uint32_t maske_links, maus_neu, maus_x, maus_y, tasten, kamera_x, kamera_y, pause;
    uint32_t auswahl, allianz, ent_kopf, im_bau;
    uint32_t m_fahren, m_blockiert, m_schlange, m_zum_turm, m_zum_kw, a_turm, a_kw;
    uint32_t m_laden, m_kw_2, m_kw_3, m_kw_4, m_kein_turm, m_kein_kw;
} Adressen;
extern const Adressen *A;
/* Sucht die passende Fassung; 0 = unbekannte Exe. */
int adressen_erkennen(int (*lesbar)(uintptr_t, size_t));
