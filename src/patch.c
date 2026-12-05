/* KKnD Xtreme (Steam v2.1.2): Sammelpunkte und Angriffsbewegung.
 *
 * Bedienung (nur Einzelspieler):
 *  - Produktionsgebäude anwählen, Strg + Linksklick auf den Boden  -> Sammelpunkt.
 *    Strg + Linksklick auf das Gebäude selbst                      -> Sammelpunkt löschen.
 *  - Kampfeinheiten anwählen, Strg + Linksklick auf den Boden      -> Angriffsbewegung:
 *    die Einheiten laufen hin und greifen unterwegs jeden Feind in Reichweite an.
 *  - Kampfeinheiten anwählen, Strg + D + Linksklick auf den Boden  -> Punkt verteidigen,
 *    Strg + Linksklick auf ein eigenes Gebäude                   -> Gebäude verteidigen.
 *
 * Alles läuft in einem Haken auf 0x40e970 (einmal je Missions-Tick, vor der Spiellogik).
 * Adressen und Belege: docs/research-notes-de.md, Abschnitt "Befunde Agent". */
#include "kknd.h"
#include "wege.h"
#include "einstellungen.h"
#include "tanker.h"
/* --- Befehle ------------------------------------------------------------ */
typedef struct { int32_t a, b, c; } Parm;
static Parm parm[128];
static unsigned parm_i;

void befehl_bewegen(uint8_t *e, int32_t x, int32_t y) {
    void *skr = *(void **)(e + E_SKRIPT);
    if (!skr) return;
    Parm *p = &parm[parm_i++ & 127];
    p->a = *(int32_t *)(e + E_SEITE); p->b = x; p->c = y;
    trigger(0, EV_BEWEGEN, p, skr);
}
static void befehl_angreifen(uint8_t *e, uint8_t *ziel) {
    void *skr = *(void **)(e + E_SKRIPT);
    if (!skr) return;
    Parm *p = &parm[parm_i++ & 127];
    p->a = *(int32_t *)(e + E_SEITE); p->b = (int32_t)(uintptr_t)ziel; p->c = 0;
    trigger(0, EV_ANGRIFF, p, skr);
}

/* --- Auswahl ------------------------------------------------------------ */
static int auswahl(int ich, uint8_t **aus, int max) {
    uint8_t *t = (uint8_t *)(uintptr_t)U32(G_AUSWAHL + 4 * ich);
    if (!t) return 0;
    uint8_t *s = *(uint8_t **)(t + 0x3C);
    if (!s) return 0;
    int n = 0;
    uint8_t *k = *(uint8_t **)s;
    for (int schutz = 0; k && k != s && schutz < 256; schutz++, k = *(uint8_t **)k) {
        uint8_t *skr = *(uint8_t **)(k + 8);
        if (!skr) continue;
        uint8_t *e = *(uint8_t **)(skr + 0x3C);
        if (e && n < max) aus[n++] = e;
    }
    return n;
}

/* --- Zustand ------------------------------------------------------------ */
typedef struct { uint8_t *geb; int32_t id; int32_t x, y; } Sammel;
typedef struct { uint8_t *e; int32_t id; int32_t x, y; uint32_t ab; int angriff; int versuche; int wache; } Marsch;
#define WACHE_RADIUS cfg.wache_radius   /* Pixel um den Wachpunkt, in denen Feinde angegriffen werden */
#define WACHE_LEINE  cfg.wache_leine    /* weiter weg verfolgen sie keinen Feind */
typedef struct { uint8_t *e; int32_t id; uint32_t ab; int32_t x, y; int32_t zx, zy; uint32_t start; int versuche; } Neu;

static Sammel sammel[32]; static int n_sammel;
static Marsch marsch[256]; static int n_marsch;
static Neu neu[64]; static int n_neu;
static int32_t max_id = -1;
static uint32_t letzter_tick;

/* Gruppenbefehl, der ein paar Ticks nach dem Klick ausgeführt wird (der Spielbefehl kommt verzögert an) */
typedef struct { uint8_t *e[128]; int32_t id[128]; int n; int32_t x, y; uint32_t ab; int modus; } Auftrag;   /* 0 laufen, 1 Angriff, 2 Wache */
static Auftrag auftrag[8]; static int n_auftrag;

static void alles_zuruecksetzen(void) { n_sammel = n_marsch = n_neu = n_auftrag = 0; max_id = -1; wege_reset(); tanker_reset(); }

static void auftrag_neu(uint8_t **e, int n, int32_t x, int32_t y, int modus) {
    if (n <= 0) return;
    if (n_auftrag >= 8) n_auftrag = 7;
    Auftrag *a = &auftrag[n_auftrag++];
    a->n = 0;
    for (int i = 0; i < n && a->n < 128; i++) { a->e[a->n] = e[i]; a->id[a->n] = *(int32_t *)(e[i] + E_ID); a->n++; }
    a->x = x; a->y = y; a->ab = U32(G_TICK) + 3; a->modus = modus;
}



static void ausgang(uint8_t *g, int32_t *x, int32_t *y) {
    *x = ex(g); *y = ey(g);
    uint8_t *a = *(uint8_t **)(g + E_AUSGANG);
    if (a) { *x += *(int32_t *)(a + 4); *y += *(int32_t *)(a + 8); }
}

/* --- Klick auswerten --------------------------------------------------- */
static void klick(int ich, int strg, int taste_d) {
    uint8_t *sel[128];
    int n = auswahl(ich, sel, 128);
    int32_t mx = I32(G_KAMERA_X) + I32(G_MAUS_X), my = I32(G_KAMERA_Y) + I32(G_MAUS_Y);

    for (int i = 0; i < n; i++)   /* Spieler gibt Befehle: Sammelpunkt-Überwachung dieser Einheiten beenden */
        for (int j = 0; j < n_neu; j++) if (neu[j].e == sel[i]) neu[j--] = neu[--n_neu];
    if (!strg) {   /* normaler Befehl: eigene Steuerung der gewählten Einheiten beenden, Weg selbst planen */
        uint8_t *boden[128]; int nb = 0;
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n_marsch; j++)
                if (marsch[j].e == sel[i]) marsch[j] = marsch[--n_marsch], j--;
            wege_stop(sel[i]);
            int t = typ(sel[i]);
            if (*(int32_t *)(sel[i] + E_SEITE) == ich && lebt(sel[i]) && bodeneinheit(t) && t != 23 && t != 24) boden[nb++] = sel[i];
        }
        if (cfg.formation || cfg.wegplanung) auftrag_neu(boden, nb, mx, my, 0);
        return;
    }

    if (cfg.sammelpunkte && n == 1 && produktion(typ(sel[0])) && *(int32_t *)(sel[0] + E_SEITE) == ich) {
        uint8_t *g = sel[0];
        int32_t gid = *(int32_t *)(g + E_ID);
        int idx = -1;
        for (int i = 0; i < n_sammel; i++) if (sammel[i].geb == g && sammel[i].id == gid) idx = i;
        if (abst2(mx, my, ex(g), ey(g)) < 40 * 40) {
            if (idx >= 0) sammel[idx] = sammel[--n_sammel];
            prot("Rally point cleared (building type %d)", typ(g));
            return;
        }
        if (idx < 0) {
            if (n_sammel >= 32) return;
            idx = n_sammel++;
        }
        sammel[idx] = (Sammel){ g, gid, mx, my };
        prot("Rally point set: building type %d -> %d,%d", typ(g), mx >> 8, my >> 8);
        return;
    }

    /* Strg+Klick auf ein eigenes Gebäude (mit Einheiten gewählt) -> Gebäude bewachen */
    int wache = taste_d;
    if (!cfg.angriffsbewegung && !cfg.verteidigen) return;
    uint8_t *geb = 0; int32_t gd = 56 * 56;
    FOR_ENT(g) {
        if (*(int32_t *)(g + E_SEITE) != ich || beweglich(typ(g)) || !lebt(g)) continue;
        int32_t d = abst2(mx, my, ex(g), ey(g));
        if (d < gd) { gd = d; geb = g; }
    }
    if (geb && cfg.verteidigen) { wache = 1; mx = ex(geb); my = ey(geb); } else geb = 0;
    if (wache ? !cfg.verteidigen : !cfg.angriffsbewegung) return;

    uint8_t *kampf[128]; int k = 0;
    for (int i = 0; i < n; i++) {
        uint8_t *e = sel[i];
        if (*(int32_t *)(e + E_SEITE) != ich || !lebt(e) || !kaempfer(typ(e)) || reichweite(e) <= 0) continue;
        for (int j = 0; j < n_marsch; j++) if (marsch[j].e == e) marsch[j] = marsch[--n_marsch], j--;
        wege_stop(e);
        kampf[k++] = e;
    }
    auftrag_neu(kampf, k, mx, my, geb ? 3 : wache ? 2 : 1);   /* 2 = Punkt (Strg+D), 3 = Gebäude */
    if (k) prot("%s: %d units -> %d,%d%s", wache ? "Defend" : "Attack-move", k, mx >> 8, my >> 8, geb ? " (building)" : "");
}

/* --- je Tick ----------------------------------------------------------- */
static void neue_einheiten(int ich, uint32_t tick) {
    int32_t hoechste = max_id;
    FOR_ENT(e) {
        int32_t id = *(int32_t *)(e + E_ID);
        if (id > hoechste) hoechste = id;
        if (max_id < 0 || id <= max_id) continue;
        if (*(int32_t *)(e + E_SEITE) != ich || !beweglich(typ(e)) || typ(e) == 23 || typ(e) == 24) continue;
        /* Zu welchem Gebäude mit Sammelpunkt gehört der Ausgang? */
        int best = -1; int32_t bd = 64 * 64;
        for (int i = 0; i < n_sammel; i++) {
            uint8_t *g = sammel[i].geb;
            if (!lebt(g) || *(int32_t *)(g + E_ID) != sammel[i].id) continue;
            int32_t ax, ay; ausgang(g, &ax, &ay);
            int32_t d = abst2(ex(e), ey(e), ax, ay);
            if (d < bd) { bd = d; best = i; }
        }
        if (best >= 0 && n_neu < 64)
            neu[n_neu++] = (Neu){ e, id, tick + 2, sammel[best].x, sammel[best].y, 0, 0, 0, 0 };
    }
    max_id = hoechste;

    for (int i = 0; i < n_neu; i++) {
        Neu *u = &neu[i];
        if (tick < u->ab) continue;
        if (!lebt(u->e) || *(int32_t *)(u->e + E_ID) != u->id) { neu[i--] = neu[--n_neu]; continue; }
        if (!u->versuche) {
            wege_gruppe(&u->e, 1, u->x, u->y, &u->zx, &u->zy, tick);
            prot("New unit type %d -> rally point %d,%d", typ(u->e), u->x >> 8, u->y >> 8);
            u->versuche = 1; u->start = tick; u->ab = tick + 10;
            continue;
        }
        /* Überwachen: Das Spiel schickt neue Einheiten nach dem Herauskommen teils noch selbst weiter
         * (z. B. Bestien aus dem Gehege) und überschreibt damit den Sammelpunkt -> erneut schicken. */
        int32_t ux = ex(u->e), uy = ey(u->e);
        if (abst2(ux, uy, u->zx, u->zy) < 64 * 64 || tick - u->start > 300) { neu[i--] = neu[--n_neu]; continue; }
        int befehl = *(int32_t *)(u->e + E_BEFEHL);
        int32_t gx = *(int32_t *)(u->e + E_ZIELX), gy = *(int32_t *)(u->e + E_ZIELY);
        int unterwegs = wege_aktiv(u->e) || (befehl == 1 && abst2(gx, gy, u->zx, u->zy) < 96 * 96);
        if (!unterwegs) {
            if (u->versuche >= 4) { neu[i--] = neu[--n_neu]; continue; }
            u->versuche++;
            wege_einzel(u->e, u->zx, u->zy, tick);
            prot("Rally: unit %d was redirected by the game (order %d -> %d,%d), sending it again",
                 u->id, befehl, gx >> 8, gy >> 8);
        }
        u->ab = tick + 10;
    }
}

static int ziel_gueltig(uint8_t *e) {
    uint8_t *z = *(uint8_t **)(e + E_ZIEL);
    return z && lebt(z) && *(int32_t *)(z + E_ID) == *(int32_t *)(e + E_ZIELID);
}

/* Verteidigen: Feinde im Umkreis des Wachpunkts angreifen, danach zurück. Endet nur durch einen normalen Befehl. */
static void wache_tick(Marsch *m, uint8_t *e, int ich, uint32_t tick, int befehl, int32_t x, int32_t y) {
    int32_t weg = abst2(x, y, m->x, m->y);
    /* m->wache: 1 = Punkt (Strg+D), 2 = Gebäude */
    int32_t leine = m->wache == 1 ? WACHE_LEINE * cfg.punkt_leine_prozent / 100 : WACHE_LEINE;   /* Strg+D: kürzere Verfolgung */
    int32_t greif = leine + reichweite(e);   /* Ziel muss sich von innerhalb der Leine treffen lassen, sonst Hin und Her */
    if (greif > WACHE_RADIUS) greif = WACHE_RADIUS;
    if (befehl == 2 && ziel_gueltig(e)) {
        if (weg < leine * leine) return;          /* kämpft in der Nähe weiter */
        wege_einzel(e, m->x, m->y, tick); m->angriff = 0; m->ab = tick + 20; return;   /* zu weit weg: zurück */
    }
    uint8_t *bester = 0; int32_t bd = greif * greif;
    FOR_ENT(f) {
        if (!feind(ich, f) || !lebt(f)) continue;
        int32_t d = abst2(m->x, m->y, ex(f), ey(f));
        if (d < bd) { bd = d; bester = f; }
    }
    if (bester && weg < leine * leine) { befehl_angreifen(e, bester); m->angriff = 1; m->versuche = 0; m->ab = tick + 2; return; }
    if (weg < 64 * 64) { m->versuche = 0; return; }              /* steht am Wachpunkt */
    if ((befehl != 1 || m->angriff) && !wege_aktiv(e)) {
        wege_einzel(e, m->x, m->y, tick); m->angriff = 0;
        m->ab = tick + (++m->versuche > 5 ? (m->versuche = 0, 60) : 2);   /* unerreichbar: seltener versuchen */
    }
}

static void angriffsbewegung(int ich, uint32_t tick) {
    for (int i = 0; i < n_marsch; i++) {
        Marsch *m = &marsch[i];
        uint8_t *e = m->e;
        if (!lebt(e) || *(int32_t *)(e + E_ID) != m->id || *(int32_t *)(e + E_SEITE) != ich) {
            marsch[i--] = marsch[--n_marsch]; continue;
        }
        if (tick < m->ab) continue;
        int befehl = *(int32_t *)(e + E_BEFEHL);
        int32_t x = ex(e), y = ey(e);
        if (m->wache) { wache_tick(m, e, ich, tick, befehl, x, y); continue; }
        if (befehl == 2 && ziel_gueltig(e)) continue;          /* kämpft gerade */

        int32_t r = reichweite(e) + 16;
        uint8_t *bester = 0; int32_t bd = r * r;
        FOR_ENT(f) {
            if (!feind(ich, f) || !lebt(f)) continue;
            int32_t d = abst2(x, y, ex(f), ey(f));
            if (d < bd) { bd = d; bester = f; }
        }
        if (bester) { befehl_angreifen(e, bester); m->angriff = 1; m->ab = tick + 2; continue; }

        if (abst2(x, y, m->x, m->y) < 48 * 48) { marsch[i--] = marsch[--n_marsch]; continue; }   /* angekommen */
        if ((befehl != 1 || m->angriff) && !wege_aktiv(e)) {
            if (!m->angriff && ++m->versuche > 5) { marsch[i--] = marsch[--n_marsch]; continue; }   /* Ziel unerreichbar */
            wege_einzel(e, m->x, m->y, tick); m->angriff = 0; m->ab = tick + 2;
        }
    }
}

static void auftraege(uint32_t tick) {
    for (int a = 0; a < n_auftrag; a++) {
        Auftrag *au = &auftrag[a];
        if (tick < au->ab) continue;
        uint8_t *g[128]; int n = 0;
        int tx = au->x >> 13, ty = au->y >> 13;
        for (int i = 0; i < au->n; i++) {
            uint8_t *e = au->e[i];
            if (!lebt(e) || *(int32_t *)(e + E_ID) != au->id[i]) continue;
            if (au->modus == 0) {   /* nur, wenn das Spiel wirklich einen Laufbefehl dorthin gegeben hat */
                if (*(int32_t *)(e + E_BEFEHL) != 1) continue;
                int gx = *(int32_t *)(e + E_ZIELX) >> 13, gy = *(int32_t *)(e + E_ZIELY) >> 13;
                if (gx - tx > 1 || tx - gx > 1 || gy - ty > 1 || ty - gy > 1) continue;
            }
            g[n++] = e;
        }
        if (n > 0) {
            int32_t zx[128], zy[128];
            wege_gruppe(g, n, au->x, au->y, zx, zy, tick);
            for (int i = 0; i < n && au->modus > 0 && n_marsch < 256; i++)
                marsch[n_marsch++] = (Marsch){ g[i], *(int32_t *)(g[i] + E_ID), zx[i], zy[i], tick + 4, 0, 0, au->modus >= 2 ? au->modus - 1 : 0 };
            prot("%s: %d units -> %d,%d (formation/pathfinding)",
                 au->modus == 0 ? "Move" : au->modus == 1 ? "Attack-move" : au->modus == 2 ? "Defend point" : "Defend building", n, au->x >> 8, au->y >> 8);
        }
        auftrag[a--] = auftrag[--n_auftrag];
    }
}

/* Gruppentaste zweimal schnell drücken -> Kamera auf die Gruppe (Gruppe = Byte entity+0x294+Seite, Taste 1..9 -> 1..9, 0 -> 10) */
#define G_BILD_B (A->bild_b)   /* sichtbare Breite in Pixeln (untere 24 Bit) */
#define G_BILD_H (A->bild_h)
static void gruppen_kamera(int ich) {
    static DWORD zuletzt[10]; static int war_unten[10];
    if (!cfg.gruppen_kamera) return;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) { memset(war_unten, 0, sizeof war_unten); return; }
    for (int k = 0; k < 10; k++) {
        int unten = (GetAsyncKeyState('0' + k) & 0x8000) != 0;
        if (unten && !war_unten[k]) {
            DWORD jetzt = GetTickCount();
            if (zuletzt[k] && jetzt - zuletzt[k] < (DWORD)cfg.doppeltipp_ms) {
                int gruppe = k == 0 ? 10 : k;
                int64_t sx = 0, sy = 0; int n = 0;
                FOR_ENT(e) {
                    if (*(int32_t *)(e + E_SEITE) != ich || !lebt(e)) continue;
                    if (*(int8_t *)(e + 0x294 + ich) != gruppe) continue;
                    sx += ex(e); sy += ey(e); n++;
                }
                if (n) {
                    int32_t bw = (I32(G_BILD_B) & 0xffffff) << 8, bh = (I32(G_BILD_H) & 0xffffff) << 8;
                    int32_t kx = (int32_t)(sx / n) - bw / 2, ky = (int32_t)(sy / n) - bh / 2;
                    int32_t mxk = (I32(G_BREITE) << 13) - bw, myk = (I32(G_HOEHE) << 13) - bh;
                    if (kx > mxk) kx = mxk;
                    if (ky > myk) ky = myk;
                    if (kx < 0) kx = 0;
                    if (ky < 0) ky = 0;
                    I32(G_KAMERA_X) = kx; I32(G_KAMERA_Y) = ky;
                }
                zuletzt[k] = 0;
            } else zuletzt[k] = jetzt;
        }
        war_unten[k] = unten;
    }
}

/* Spielgeschwindigkeit (Numpad + / -): Das Spiel wartet je Bild bis [0x4780b4] und rechnet
 * dazu [0x4780b0] ms (= 1000 / Bildrate, gesetzt von 0x40d4d0). Wir verkleinern diesen Abstand. */
#define G_BILD_MS (A->bild_ms)
static const int stufen[] = { 50, 75, 100, 150, 200, 300 };
static int stufe = 2, basis_ms, geschrieben_ms;
static void tempo_anwenden(void) {
    int ms = basis_ms * 100 / stufen[stufe];
    if (ms < 1) ms = 1;
    I32(G_BILD_MS) = ms; geschrieben_ms = ms;
}
static void tempo(int aktiv) {
    int jetzt = I32(G_BILD_MS);
    if (jetzt <= 0 || jetzt > 1000) return;
    if (jetzt != geschrieben_ms) { basis_ms = jetzt; geschrieben_ms = 0; }   /* Spiel hat neu gesetzt */
    if (!basis_ms) return;
    if (!aktiv || !cfg.tempo) {   /* Mehrspieler/aus: Originaltempo */
        if (geschrieben_ms && jetzt != basis_ms) { I32(G_BILD_MS) = basis_ms; geschrieben_ms = 0; }
        return;
    }
    static int plus_war, minus_war;
    int plus = (GetAsyncKeyState(VK_ADD) & 0x8000) != 0, minus = (GetAsyncKeyState(VK_SUBTRACT) & 0x8000) != 0;
    int alt = stufe;
    if (plus && !plus_war && stufe < (int)(sizeof stufen / sizeof *stufen) - 1) stufe++;
    if (minus && !minus_war && stufe > 0) stufe--;
    plus_war = plus; minus_war = minus;
    if (stufe != alt) prot("Game speed %d%% (%d ms per frame, normal %d)", stufen[stufe], basis_ms * 100 / stufen[stufe], basis_ms);
    if (stufen[stufe] == 100) { if (geschrieben_ms && jetzt != basis_ms) { I32(G_BILD_MS) = basis_ms; } geschrieben_ms = basis_ms; return; }
    if (jetzt != basis_ms * 100 / stufen[stufe] || !geschrieben_ms) tempo_anwenden();
}

static int kaputt;   /* Schutz: nach einem Fehler nichts mehr tun */

void __cdecl kknd_tick(void) {
    (*(volatile uint32_t *)(uintptr_t)G_TICK)++;   /* was die ersetzte Spielfunktion tat */
    if (kaputt) return;
    uint32_t tick = U32(G_TICK);
    if (tick < letzter_tick) { alles_zuruecksetzen(); prot("New mission detected (tick %u)", tick); }
    letzter_tick = tick;
    tempo(U32(G_SOLO) == 1);
    if (*(volatile int16_t *)G_PAUSE != 0 || U32(G_SOLO) != 1) return;
    int ich = I32(G_ICH);
    if (ich <= 0 || ich > 6) return;

    uint32_t links = U32(G_MASKE_LINKS);
    if (links && (U32(G_MAUS_NEU) & links)) klick(ich, (U32(G_TASTEN) & 0x10) != 0, (GetAsyncKeyState('D') & 0x8000) != 0);
    gruppen_kamera(ich);
    auftraege(tick);
    neue_einheiten(ich, tick);
    wege_tick(tick);
    angriffsbewegung(ich, tick);
    tanker_tick(ich, tick);
}

/* Haken: ersetzt die ganze Tick-Funktion (inc [tick]; ret). */
__asm__(".text\n"
        ".globl _tick_stub\n"
        "_tick_stub:\n"
        "\tpushal\n"
        "\tpushfl\n"
        "\tcall _kknd_tick\n"
        "\tpopfl\n"
        "\tpopal\n"
        "\tret\n");
void tick_stub(void);

static int speicher_lesbar(uintptr_t a, size_t n) {
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery((void *)a, &mi, sizeof mi) || mi.State != MEM_COMMIT) return 0;
    if (!(mi.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_WRITECOPY | PAGE_WRITECOPY))) return 0;
    return a + n <= (uintptr_t)mi.BaseAddress + mi.RegionSize;
}

void patch_start(HMODULE self) {
    /* Nur im Spiel selbst aktiv werden (die DLL-Umleitung gilt auch für Hilfsprogramme im selben Prefix). */
    if (GetModuleHandleA(NULL) != (HMODULE)0x400000) return;
    char exe[MAX_PATH]; GetModuleFileNameA(NULL, exe, MAX_PATH);
    const char *name = strrchr(exe, '\\'); name = name ? name + 1 : exe;
    if (lstrcmpiA(name, "kknd.exe") != 0 && _strnicmp(name, "KKNDgame", 8) != 0) return;
    /* version.dll und dsound.dll können beide im Ordner liegen: nur die zuerst geladene arbeitet. */
    if (GetEnvironmentVariableA("KKND_COMMAND_PATCH", NULL, 0)) return;
    SetEnvironmentVariableA("KKND_COMMAND_PATCH", "1");
    einstellungen_laden(self);
    if (!adressen_erkennen(speicher_lesbar)) {
        prot("ERROR: unsupported game version (%s) - patch disabled. Supported: Steam v2.1.2, GOG (English, German patch).", name);
        return;
    }
    DWORD alt;
    uint8_t *z = (uint8_t *)(uintptr_t)A->tick_fn;
    VirtualProtect(z, 7, PAGE_EXECUTE_READWRITE, &alt);
    z[0] = 0xE9;
    *(int32_t *)(z + 1) = (int32_t)((uintptr_t)tick_stub - (A->tick_fn + 5));
    z[5] = 0x90; z[6] = 0x90;
    VirtualProtect(z, 7, alt, &alt);
    FlushInstructionCache(GetCurrentProcess(), z, 7);
    prot("KKnD Xtreme Command Patch " PATCH_VERSION " active (%s): rally=%d attackmove=%d defend=%d formation=%d pathfinding=%d groupcam=%d speed=%d tankers=%d",
         A->name, cfg.sammelpunkte, cfg.angriffsbewegung, cfg.verteidigen, cfg.formation, cfg.wegplanung, cfg.gruppen_kamera, cfg.tempo, cfg.tanker);
}
