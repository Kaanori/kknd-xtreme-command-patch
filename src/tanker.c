/* Tanker (Sammelfahrzeuge) im Pendelbetrieb: nächster freier Bohrturm / nächstes freies Kraftwerk
 * und Ausweichen bei gegenseitiger Blockade. Es werden nur Felder geschrieben und nur Spielfunktionen
 * als mode eingetragen (Spielstand speichert mode-Zeiger als Index einer Tabelle).
 * Belege: docs/research-notes-de.md, Abschnitt "Befunde Tanker". */
#include "kknd.h"
#include "wege.h"
#include "einstellungen.h"
#include "tanker.h"

#define T_STATE      0x20      /* TankerState* */
#define T_MODE       0x40
#define T_ANKUNFT    0x48
#define T_BLOCKADE   0x2A2     /* word: Fehlversuche auf derselben Kachel */
#define ST_ZIEL      0x04
#define ST_KRAFTWERK 0x08
#define ST_TURM      0x0C
#define ST_TURM_ID   0x10
#define ST_KW_ID     0x14
#define ST_ZIEL_ID   0x18
#define GEB_STATE    0x20
#define GS_DOCK      0x18      /* Tanker am Andockplatz */
#define GS_DOCK_ID   0x1C

#define M_ZUM_TURM    (A->m_zum_turm)
#define M_ZUM_KW      (A->m_zum_kw)
#define M_FAHREN      (A->m_fahren)
#define M_BLOCKIERT   (A->m_blockiert)
#define M_SCHLANGE    (A->m_schlange)
#define A_TURM        (A->a_turm)  /* Ankunft am Bohrturm (leer unterwegs) */
#define A_KW          (A->a_kw)  /* Ankunft am Kraftwerk (voll unterwegs) */
#define M_IM_BAU      (A->im_bau)

#define STRAF_FELDER  30        /* Wartezuschlag je Tanker vor einem Gebäude (Entladen dauert ~660 Ticks) */
#define BELEGT        100000    /* freie Gebäude haben immer Vorrang (Kaans Vorgabe: immer zum nächsten freien) */
#define HYSTERESE     3
#define SCHLANGE_MAX  600
#define AUSWEICH_MAX  200

typedef struct { uint8_t *e; int32_t id; uint32_t a48, schlange_seit, ausweich_seit, umgelenkt; int ausweichen; } Tk;
static Tk tk[64]; static int n_tk;

void tanker_reset(void) { n_tk = 0; }

static inline uint32_t U(uint8_t *p, int o) { return *(uint32_t *)(p + o); }
static inline int ist_tanker(uint8_t *e) { int t = typ(e); return t == 23 || t == 24; }
static inline int ist_turm(int t) { return t == 46 || t == 47; }
static inline int ist_kw(int t) { return t == 48 || t == 49; }

static void andockpunkt(uint8_t *g, int turm, int32_t *x, int32_t *y) {
    int32_t dx = 0, dy = 0;
    uint8_t *a = *(uint8_t **)(g + 0x74);
    if (a) { dx = *(int32_t *)(a + 4); dy = *(int32_t *)(a + 8); }
    if (!dx && !dy) { dx = turm ? -0x1C00 : -0x2000; dy = turm ? 0x2D00 : 0x2000; }
    *x = ex(g) + dx; *y = ey(g) + dy;
}

static int32_t kosten(uint8_t *t, uint8_t *g, int turm, int ich) {
    int32_t x, y; andockpunkt(g, turm, &x, &y);
    int32_t l = wege_laenge(t, x, y);
    if (l < 0) {   /* Rückfall: Manhattan wie das Spiel */
        int32_t dx = (ex(t) - x) >> 13, dy = (ey(t) - y) >> 13;
        l = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) + 20;
    }
    int warten = 0;
    uint8_t *gs = *(uint8_t **)(g + GEB_STATE);
    if (gs) {
        uint8_t *d = *(uint8_t **)(gs + GS_DOCK);
        if (d && d != t && lebt(d) && *(int32_t *)(d + E_ID) == *(int32_t *)(gs + GS_DOCK_ID)) warten++;
    }
    FOR_ENT(o) {
        if (o == t || !ist_tanker(o) || *(int32_t *)(o + E_SEITE) != ich || !lebt(o)) continue;
        uint8_t *os = *(uint8_t **)(o + T_STATE);
        if (os && *(uint8_t **)(os + ST_ZIEL) == g) warten++;
    }
    return l + warten * STRAF_FELDER + (warten ? BELEGT : 0);
}

/* Bestes Gebäude wählen; Rückgabe 1, wenn umgelenkt wurde. */
static int neu_waehlen(uint8_t *t, int turm, int ich) {
    uint8_t *st = *(uint8_t **)(t + T_STATE);
    if (!st) return 0;
    uint8_t *alt = *(uint8_t **)(st + (turm ? ST_TURM : ST_KRAFTWERK));
    int32_t alt_k = 0x7fffffff;
    uint8_t *best = 0; int32_t best_k = 0x7fffffff;
    FOR_ENT(g) {
        int ty = typ(g);
        if (!(turm ? ist_turm(ty) : ist_kw(ty)) || *(int32_t *)(g + E_SEITE) != ich || !lebt(g)) continue;
        if (U(g, T_MODE) == M_IM_BAU) continue;
        uint8_t *gs = *(uint8_t **)(g + GEB_STATE);
        if (!gs) continue;
        if (turm && *(int32_t *)gs == 0) continue;   /* Ölquelle erschöpft */
        int32_t k = kosten(t, g, turm, ich);
        if (g == alt) alt_k = k;
        if (k < best_k) { best_k = k; best = g; }
    }
    if (!best || best == alt || best_k + HYSTERESE >= alt_k) return 0;
    if (turm) { *(uint8_t **)(st + ST_TURM) = best; *(int32_t *)(st + ST_TURM_ID) = *(int32_t *)(best + E_ID); }
    else      { *(uint8_t **)(st + ST_KRAFTWERK) = best; *(int32_t *)(st + ST_KW_ID) = *(int32_t *)(best + E_ID); }
    /* Damit die Fahrfunktion keinen fremden Andockplatz freigibt (sie gibt state+4 frei, wenn die id passt). */
    *(int32_t *)(st + ST_ZIEL_ID) = 0;
    *(uint32_t *)(t + T_MODE) = turm ? M_ZUM_TURM : M_ZUM_KW;
    prot("Tanker %d -> %s %d (%s, cost %d, before %d)", *(int32_t *)(t + E_ID), turm ? "drill rig" : "power station",
         *(int32_t *)(best + E_ID), best_k >= BELEGT ? "all busy" : "free", best_k % BELEGT,
         alt_k == 0x7fffffff ? -1 : alt_k % BELEGT);
    return 1;
}

static Tk *eintrag(uint8_t *t) {
    int32_t id = *(int32_t *)(t + E_ID);
    for (int i = 0; i < n_tk; i++) if (tk[i].e == t && tk[i].id == id) return &tk[i];
    if (n_tk >= 64) return 0;
    Tk *k = &tk[n_tk++]; memset(k, 0, sizeof *k); k->e = t; k->id = id;
    return k;
}
static Tk *finde(uint8_t *t) { for (int i = 0; i < n_tk; i++) if (tk[i].e == t) return &tk[i]; return 0; }

static uint32_t wiederaufnahme(uint8_t *t) {
    uint32_t a = U(t, T_ANKUNFT);
    if (a == A_TURM) return M_ZUM_TURM;
    if (a == A_KW) return M_ZUM_KW;
    return 0;
}

/* Ausweichen: y macht für p Platz. */
static int ausweichen(uint8_t *y, uint8_t *p, uint32_t tick) {
    uint32_t res = wiederaufnahme(y);
    if (!res) return 0;
    int yx = ex(y) >> 13, yy = ey(y) >> 13, px = ex(p) >> 13, py = ey(p) >> 13;
    int32_t pzx = *(int32_t *)(p + E_ZIELX) >> 13, pzy = *(int32_t *)(p + E_ZIELY) >> 13;
    int ddx = pzx - px, ddy = pzy - py;   /* Fahrtrichtung des Partners */
    int best = -1, bx = 0, by = 0;
    for (int r = 1; r <= 2 && best < 0; r++)
        for (int oy = -r; oy <= r; oy++)
            for (int ox = -r; ox <= r; ox++) {
                if ((ox < 0 ? -ox : ox) != r && (oy < 0 ? -oy : oy) != r) continue;
                int cx = yx + ox, cy = yy + oy;
                if (!wege_feld_frei(cx, cy)) continue;
                /* Abstand zur Fahrlinie des Partners (Kreuzprodukt) + Abstand zum Partner */
                int qx = cx - px, qy = cy - py;
                int quer = ddx * qy - ddy * qx; if (quer < 0) quer = -quer;
                int len = (ddx < 0 ? -ddx : ddx) + (ddy < 0 ? -ddy : ddy); if (!len) len = 1;
                int score = quer * 8 / len + (qx * qx + qy * qy);
                if (score > best) { best = score; bx = cx; by = cy; }
            }
    if (best < 0) return 0;
    *(int32_t *)(y + E_ZIELX) = (bx << 13) | 0x1000;
    *(int32_t *)(y + E_ZIELY) = (by << 13) | 0x1000;
    *(uint32_t *)(y + T_ANKUNFT) = res;   /* am Ausweichplatz geht der Pendelbetrieb von selbst weiter */
    if (U(y, T_MODE) == M_SCHLANGE) *(uint32_t *)(y + T_MODE) = M_FAHREN;
    uint8_t *skr = *(uint8_t **)(y + E_SKRIPT);
    if (skr) *(int32_t *)(skr + 0x14) = 1;   /* sofort wecken */
    Tk *k = eintrag(y);
    if (k) { k->ausweichen = 1; k->ausweich_seit = tick; k->a48 = res; }
    prot("Tanker %d steps aside to %d,%d for tanker %d", *(int32_t *)(y + E_ID), bx, by, *(int32_t *)(p + E_ID));
    return 1;
}

/* Fährt gerade (nicht andocken/laden/entladen/warten in der Schlange)? Im Spiel beobachtet: 0x4166d0, 0x4159a0, 0x4180f0, 0x4172a0, 0x417e90 */
static int faehrt(uint32_t m) {
    return !(m == 0 || m == A_TURM || m == A->m_laden || m == A_KW || m == A->m_kw_2 || m == A->m_kw_3 || m == A->m_kw_4
             || m == M_SCHLANGE || m == M_ZUM_TURM || m == M_ZUM_KW || m == A->m_kein_turm || m == A->m_kein_kw);
}

static int leer(uint8_t *t) { return U(t, T_ANKUNFT) == A_TURM; }

void tanker_tick(int ich, uint32_t tick) {
    if (!cfg.tanker) return;
    /* Einträge verstorbener Tanker entfernen */
    for (int i = 0; i < n_tk; i++)
        if (!lebt(tk[i].e) || *(int32_t *)(tk[i].e + E_ID) != tk[i].id) tk[i--] = tk[--n_tk];

    FOR_ENT(t) {
        if (!ist_tanker(t) || *(int32_t *)(t + E_SEITE) != ich || !lebt(t)) continue;
        if (*(int32_t *)(t + E_BEFEHL) != 7 || !*(uint8_t **)(t + T_STATE)) continue;
        Tk *k = eintrag(t);
        if (!k) continue;
        uint32_t a48 = U(t, T_ANKUNFT), mode = U(t, T_MODE);

        if (k->ausweichen) {   /* läuft ein Ausweichen? */
            if (a48 == A_TURM || a48 == A_KW) k->ausweichen = 0;   /* Wiederaufnahme lief schon */
            else if (tick - k->ausweich_seit > AUSWEICH_MAX) { *(uint32_t *)(t + T_MODE) = k->a48; k->ausweichen = 0; }
            k->a48 = a48;
            continue;
        }

        /* 1. Neuer Fahrtabschnitt: bestes Ziel wählen */
        if (a48 != k->a48) {
            k->a48 = a48;
            if ((a48 == A_TURM || a48 == A_KW) && faehrt(mode) && tick - k->umgelenkt > 30) {
                if (neu_waehlen(t, a48 == A_TURM, ich)) { k->umgelenkt = tick; continue; }
            }
        }
        /* 2. Zu lange in der Warteschlange: anderes Gebäude versuchen */
        if (mode == M_SCHLANGE) {
            if (!k->schlange_seit) k->schlange_seit = tick;
            else if (tick - k->schlange_seit > SCHLANGE_MAX) {
                k->schlange_seit = 0;
                if ((a48 == A_TURM || a48 == A_KW) && neu_waehlen(t, a48 == A_TURM, ich)) { k->umgelenkt = tick; continue; }
            }
        } else k->schlange_seit = 0;

        /* 3. Blockade: zwei Tanker stehen sich im Weg */
        if (mode != M_BLOCKIERT || *(uint16_t *)(t + T_BLOCKADE) < 1) continue;
        int tx = ex(t) >> 13, ty = ey(t) >> 13;
        FOR_ENT(p) {
            if (p == t || !ist_tanker(p) || *(int32_t *)(p + E_SEITE) != ich || !lebt(p)) continue;
            int px = ex(p) >> 13, py = ey(p) >> 13;
            if (px - tx > 2 || tx - px > 2 || py - ty > 2 || ty - py > 2) continue;
            uint32_t pm = U(p, T_MODE);
            int p_schlange = pm == M_SCHLANGE, p_blockiert = pm == M_BLOCKIERT;
            if (!p_schlange && !p_blockiert) continue;
            Tk *pk = finde(p);
            if (pk && pk->ausweichen) break;
            uint8_t *y, *o;   /* wer weicht? */
            if (p_schlange) { y = p; o = t; }
            else if (leer(t) != leer(p)) { y = leer(t) ? t : p; o = (y == t) ? p : t; }
            else { y = *(int32_t *)(t + E_ID) > *(int32_t *)(p + E_ID) ? t : p; o = (y == t) ? p : t; }
            if (!ausweichen(y, o, tick) && y != t) ausweichen(t, p, tick);   /* sonst der andere */
            break;
        }
    }
}
