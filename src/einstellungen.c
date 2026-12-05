/* Liest kknd-patch.ini neben der DLL (fehlt sie, gelten die Standardwerte). */
#include "einstellungen.h"
#include "protokoll.h"

Einstellungen cfg = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 288, 416, 50, 400 };

static int lies(const char *ini, const char *schluessel, int standard, int min, int max) {
    int v = (int)GetPrivateProfileIntA("Patch", schluessel, standard, ini);
    return v < min ? min : v > max ? max : v;
}

void einstellungen_laden(HMODULE self) {
    char ini[MAX_PATH];
    DWORD n = GetModuleFileNameA(self, ini, MAX_PATH);
    char *s = strrchr(ini, '\\');
    if (!n || !s || (size_t)(s - ini) + 16 >= MAX_PATH) return;
    lstrcpyA(s + 1, "kknd-patch.ini");
    cfg.protokoll        = lies(ini, "Log", 1, 0, 1);
    cfg.sammelpunkte     = lies(ini, "RallyPoints", 1, 0, 1);
    cfg.angriffsbewegung = lies(ini, "AttackMove", 1, 0, 1);
    cfg.verteidigen      = lies(ini, "Defend", 1, 0, 1);
    cfg.formation        = lies(ini, "Formation", 1, 0, 1);
    cfg.wegplanung       = lies(ini, "Pathfinding", 1, 0, 1);
    cfg.gruppen_kamera   = lies(ini, "GroupCamera", 1, 0, 1);
    cfg.tempo            = lies(ini, "GameSpeed", 1, 0, 1);
    cfg.tanker           = lies(ini, "Tankers", 1, 0, 1);
    cfg.wache_radius     = lies(ini, "DefendRadius", 288, 64, 1024);
    cfg.wache_leine      = lies(ini, "DefendChase", 416, 64, 2048);
    cfg.punkt_leine_prozent = lies(ini, "PointDefendChasePercent", 50, 10, 100);
    cfg.doppeltipp_ms    = lies(ini, "DoubleTapMs", 400, 150, 1000);
}
