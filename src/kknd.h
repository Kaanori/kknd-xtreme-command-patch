#pragma once
/* Gemeinsame Spieladressen und Hilfen (Belege: docs/research-notes-de.md) */
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "protokoll.h"

#define U32(a)   (*(volatile uint32_t *)(uintptr_t)(a))
#define I32(a)   (*(volatile int32_t  *)(uintptr_t)(a))
#define PTR(a)   ((uint8_t *)(uintptr_t)U32(a))

/* Spiel-Globals */
#define G_TICK        0x4794ec   /* Missions-Tickzähler */
#define G_PAUSE       0x47c714   /* word, !=0 = Pause/Menü */
#define G_SOLO        0x468b10   /* 1 = Einzelspieler */
#define G_ICH         0x46e8d0   /* eigene Spielerseite */
#define G_ENT_KOPF    0x47d958   /* Entity-Liste (Sentinel) */
#define G_ALLIANZ     0x47d878   /* dword[7][7] */
#define G_AUSWAHL     0x47caa0   /* Script*[Seite] */
#define G_TASTEN      0x47a6b0   /* Tastenmaske (Cursor-Kopie), 0x10 = Strg */
#define G_MAUS_NEU    0x47a594   /* gerade gedrückt (Cursor-Kopie) */
#define G_MASKE_LINKS 0x47a548   /* Bitmaske linke Taste */
#define G_MAUS_X      0x47a5a0   /* Bildschirm <<8 */
#define G_MAUS_Y      0x47a5a4
#define G_KAMERA_X    0x47c330
#define G_KAMERA_Y    0x47c334
#define F_TRIGGER     0x423750   /* script_trigger_event */

/* Entity-Felder */
#define E_SKRIPT  0x0C
#define E_TYP     0x10
#define E_SEITE   0x14
#define E_STAT    0x18
#define E_SPRITE  0x5C
#define E_AUSGANG 0x64
#define E_TOT     0x8C
#define E_BEFEHL  0xDC
#define E_ZIEL    0xE0
#define E_ZIELID  0xEC
#define E_ZIELX   0xFC
#define E_ZIELY   0x100
#define E_ID      0x130

#define EV_ANGRIFF 0x5F3
#define EV_BEWEGEN 0x5F4

typedef int (__fastcall *trigger_t)(void *sender, int ereignis, void *param, void *empfaenger);
static const trigger_t __attribute__((unused)) trigger = (trigger_t)F_TRIGGER;

static inline int32_t ex(uint8_t *e) { uint8_t *s = *(uint8_t **)(e + E_SPRITE); return s ? *(int32_t *)(s + 0x10) : 0; }
static inline int32_t ey(uint8_t *e) { uint8_t *s = *(uint8_t **)(e + E_SPRITE); return s ? *(int32_t *)(s + 0x14) : 0; }
static inline int typ(uint8_t *e) { return *(int32_t *)(e + E_TYP); }
static inline int lebt(uint8_t *e) { return e && *(int32_t *)(e + E_ID) != 0 && *(int32_t *)(e + E_TOT) == 0 && *(void **)(e + E_SPRITE); }
static inline int reichweite(uint8_t *e) { uint8_t *st = *(uint8_t **)(e + E_STAT); return st ? *(int32_t *)(st + 0x24) : 0; }

static inline int beweglich(int t) { return t <= 41 || (t >= 43 && t <= 44) || (t >= 74 && t <= 78); }
static inline int kaempfer(int t) {
    if (!(t <= 39 || (t >= 74 && t <= 78))) return 0;
    if (t >= 21 && t <= 25) return 0;               /* Bohrturm, Tanker, Konvoi */
    if (t >= 8 && t <= 13) return 0;                /* VIPs, Saboteure, Techniker */
    return 1;
}
static inline int produktion(int t) { return t >= 58 && t <= 62; }

static inline int feind(int ich, uint8_t *e) {
    int s = *(int32_t *)(e + E_SEITE);
    if (s <= 0 || s > 6 || ich <= 0 || ich > 6) return 0;
    int t = typ(e);
    if (t == 67 || t == 68) return 0;               /* Tech-Bunker, Hütte */
    if (t == 43 || t == 44) return 0;               /* Flieger: vom Boden nicht angreifbar */
    return I32(G_ALLIANZ + 4 * (ich * 7 + s)) == 0;
}

#define G_KARTE       0x478a58   /* Zeiger auf Feld-Array, 24 Byte je Feld */
#define G_BREITE      0x4793a8   /* Kartenbreite in Feldern */
#define G_HOEHE       0x478a5c   /* Kartenhöhe in Feldern */
#define FELD_GROESSE  24

void befehl_bewegen(uint8_t *e, int32_t x, int32_t y);
#define FOR_ENT(e) for (uint8_t *e = PTR(G_ENT_KOPF), *_s = (uint8_t *)G_ENT_KOPF; e && e != _s; e = *(uint8_t **)e)
static inline int32_t abst2(int32_t ax, int32_t ay, int32_t bx, int32_t by) {
    int32_t dx = (ax - bx) >> 8, dy = (ay - by) >> 8;   /* Pixel */
    if (dx > 30000 || dx < -30000 || dy > 30000 || dy < -30000) return 0x7fffffff;
    return dx * dx + dy * dy;
}
static inline int gross(uint8_t *e) { uint8_t *st = *(uint8_t **)(e + E_STAT); return st && *(int32_t *)(st + 0x4C) == 0x1000; }
static inline int bodeneinheit(int t) { return t <= 41 || (t >= 74 && t <= 78); }
