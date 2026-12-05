#pragma once
#include <windows.h>
#define PATCH_VERSION "0.5.0"
typedef struct {
    int sammelpunkte, angriffsbewegung, verteidigen, formation, wegplanung, gruppen_kamera, protokoll, tempo, tanker;
    int wache_radius, wache_leine, punkt_leine_prozent, doppeltipp_ms;
} Einstellungen;
extern Einstellungen cfg;
void einstellungen_laden(HMODULE self);
