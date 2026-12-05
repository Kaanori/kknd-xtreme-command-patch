#pragma once
#include <stdint.h>
/* Eigene Wegplanung (A* über die Kartenfelder) und Formationen. */
void wege_reset(void);
void wege_tick(uint32_t tick);
void wege_stop(uint8_t *e);
int  wege_aktiv(uint8_t *e);
/* Verteilt die Gruppe auf freie Felder um (x,y) (Pixel<<8) und schickt jede Einheit auf
 * geplantem Weg dorthin. zx/zy (dürfen NULL sein) erhalten das Ziel je Einheit. */
void wege_gruppe(uint8_t **e, int n, int32_t x, int32_t y, int32_t *zx, int32_t *zy, uint32_t tick);
/* Einzelne Einheit auf geplantem Weg genau zu (x,y). */
void wege_einzel(uint8_t *e, int32_t x, int32_t y, uint32_t tick);
/* Weglänge (Felder) von e nach (x,y), -1 = unerreichbar. */
int wege_laenge(uint8_t *e, int32_t x, int32_t y);
/* Feld befahrbar und ganz leer (kein Gelände-, Gebäude- oder Einheitenbit)? */
int wege_feld_frei(int x, int y);
