/* Wegplanung für KKnD Xtreme (Steam v2.1.2).
 * Das Spiel selbst fährt nur geradeaus und tastet sich an Hindernissen entlang. Hier wird
 * der Weg vorab per A* über die Kartenfelder geplant, zu geraden Teilstücken geglättet und
 * Stück für Stück als normaler Bewegungsbefehl gegeben. Gruppen bekommen je Einheit ein
 * eigenes freies Zielfeld (Formation). Kartenfelder werden nur gelesen, nie geschrieben.
 * Feld: 24 Byte; +0 Flags (0x60 = unpassierbar/Gebäude, 0x1F Infanterie-Plätze, 0x80 Fahrzeug),
 * +1 "bewegt sich"-Bits je Platz, +4 Entity*[5]. Belege: docs/research-notes-de.md, "Befunde Wegfindung". */
#include "kknd.h"
#include "wege.h"
#include "einstellungen.h"

#define MAX_WP     48
#define MAX_NAV    256
#define STAU_TICKS 90
#define MAX_NEU    4

typedef struct { int16_t x, y; } Pkt;
typedef struct {
    uint8_t *e; int32_t id;
    Pkt wp[MAX_WP]; int n, i;
    int32_t zx, zy;              /* Endziel Pixel<<8 */
    int16_t lx, ly;              /* letztes Feld */
    uint32_t seit, gesendet;     /* Tick des letzten Feldwechsels / Befehls */
    int neu;                     /* Neuplanungen */
} Nav;

static Nav nav[MAX_NAV]; static int n_nav;
static int W, H;
static int32_t *g_kosten, *g_eltern;
static uint32_t *g_mark, g_gen;
static uint32_t *b_mark, b_gen;
static int32_t *heap_f, *heap_i; static int heap_n, heap_cap;

void wege_reset(void) { n_nav = 0; }

/* --- Karte ------------------------------------------------------------- */
static int karte_ok(void) {
    int w = I32(G_BREITE), h = I32(G_HOEHE);
    if (!U32(G_KARTE) || w <= 0 || h <= 0 || w > 1024 || h > 1024) return 0;
    if (w != W || h != H || !g_kosten) {
        HANDLE hp = GetProcessHeap();
        if (g_kosten) { HeapFree(hp, 0, g_kosten); HeapFree(hp, 0, g_eltern); HeapFree(hp, 0, g_mark);
                        HeapFree(hp, 0, b_mark); HeapFree(hp, 0, heap_f); HeapFree(hp, 0, heap_i); }
        size_t n = (size_t)w * h;
        g_kosten = HeapAlloc(hp, 0, n * 4); g_eltern = HeapAlloc(hp, 0, n * 4);
        g_mark = HeapAlloc(hp, HEAP_ZERO_MEMORY, n * 4); b_mark = HeapAlloc(hp, HEAP_ZERO_MEMORY, n * 4);
        heap_cap = (int)n * 8 + 16;
        heap_f = HeapAlloc(hp, 0, heap_cap * 4); heap_i = HeapAlloc(hp, 0, heap_cap * 4);
        if (!g_kosten || !g_eltern || !g_mark || !b_mark || !heap_f || !heap_i) { g_kosten = 0; return 0; }
        W = w; H = h; g_gen = b_gen = 0;
        prot("Map %dx%d tiles", w, h);
    }
    return 1;
}
static inline uint8_t *feld(int x, int y) { return PTR(G_KARTE) + ((size_t)x + (size_t)y * W) * FELD_GROESSE; }
static inline int drin(int x, int y) { return x >= 0 && y >= 0 && x < W && y < H; }
static inline int gelaende(int x, int y) { return drin(x, y) && (feld(x, y)[0] & 0x60) == 0; }
static inline int befahrbar(int x, int y, int gr) {
    if (!gelaende(x, y)) return 0;
    if (gr && !(gelaende(x + 1, y) && gelaende(x - 1, y) && gelaende(x, y + 1) && gelaende(x, y - 1))) return 0;
    return 1;
}
/* Steht dort eine fremde (nicht in 'ausser') Einheit still? */
static int steht_fremd(int x, int y, uint8_t **ausser, int na) {
    uint8_t *f = feld(x, y);
    if ((f[0] & 0x9F) == 0) return 0;
    for (int s = 0; s < 5; s++) {
        uint8_t *o = *(uint8_t **)(f + 4 + 4 * s);
        if (!o || (f[1] >> s) & 1) continue;          /* leer oder unterwegs */
        int eigen = 0;
        for (int k = 0; k < na; k++) if (ausser[k] == o) { eigen = 1; break; }
        if (!eigen) return 1;
    }
    return 0;
}

/* --- A* ---------------------------------------------------------------- */
static void heap_push(int32_t f, int32_t i) {
    if (heap_n >= heap_cap) return;
    int k = heap_n++;
    while (k > 0) { int p = (k - 1) >> 1; if (heap_f[p] <= f) break; heap_f[k] = heap_f[p]; heap_i[k] = heap_i[p]; k = p; }
    heap_f[k] = f; heap_i[k] = i;
}
static int32_t heap_pop(void) {
    int32_t r = heap_i[0], f = heap_f[--heap_n], i = heap_i[heap_n];
    int k = 0;
    for (;;) {
        int c = 2 * k + 1; if (c >= heap_n) break;
        if (c + 1 < heap_n && heap_f[c + 1] < heap_f[c]) c++;
        if (heap_f[c] >= f) break;
        heap_f[k] = heap_f[c]; heap_i[k] = heap_i[c]; k = c;
    }
    heap_f[k] = f; heap_i[k] = i;
    return r;
}
static inline int32_t okt(int dx, int dy) { if (dx < 0) dx = -dx; if (dy < 0) dy = -dy; return dx > dy ? 14 * dy + 10 * (dx - dy) : 14 * dx + 10 * (dy - dx); }
static const int NX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, NY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };

/* Liefert Felderweg Start->Ziel (umgekehrt in 'aus', Länge), sonst 0. Bei unerreichbarem Ziel:
 * Weg zum nächstgelegenen erreichten Feld. */
static int astar(uint8_t *e, int sx, int sy, int zx, int zy, int gr, Pkt *aus, int max) {
    if (++g_gen == 0) { memset(g_mark, 0, (size_t)W * H * 4); g_gen = 1; }
    heap_n = 0;
    int s = sx + sy * W, z = zx + zy * W;
    g_mark[s] = g_gen * 2; g_kosten[s] = 0; g_eltern[s] = -1;
    heap_push(okt(zx - sx, zy - sy), s);
    int bester = s; int32_t bh = okt(zx - sx, zy - sy);
    int schritte = 0;
    while (heap_n > 0 && schritte++ < 60000) {
        int c = heap_pop();
        if (g_mark[c] == g_gen * 2 + 1) continue;      /* schon fertig */
        g_mark[c] = g_gen * 2 + 1;
        if (c == z) { bester = c; break; }
        int cx = c % W, cy = c / W;
        int32_t h = okt(zx - cx, zy - cy);
        if (h < bh) { bh = h; bester = c; }
        for (int d = 0; d < 8; d++) {
            int nx = cx + NX[d], ny = cy + NY[d];
            if (!befahrbar(nx, ny, gr)) continue;
            if (d >= 4 && !(befahrbar(cx + NX[d], cy, gr) && befahrbar(cx, cy + NY[d], gr))) continue;   /* keine Ecken schneiden */
            int ni = nx + ny * W;
            if (g_mark[ni] == g_gen * 2 + 1) continue;
            int32_t k = g_kosten[c] + (d >= 4 ? 14 : 10);
            if (ni != z && steht_fremd(nx, ny, &e, 1)) k += 40;   /* stehende Einheiten: lieber außen herum */
            if (g_mark[ni] == g_gen * 2 && g_kosten[ni] <= k) continue;
            g_mark[ni] = g_gen * 2; g_kosten[ni] = k; g_eltern[ni] = c;
            heap_push(k + okt(zx - nx, zy - ny), ni);
        }
    }
    int n = 0;
    for (int c = bester; c >= 0 && n < max; c = g_eltern[c]) { aus[n].x = c % W; aus[n].y = c / W; n++; }
    return (n > 0 && aus[n - 1].x == sx && aus[n - 1].y == sy) ? n : 0;
}

/* Gerade Strecke zwischen zwei Feldmitten frei? (Abtasten mit Seitenabstand) */
static int sichtlinie(int ax, int ay, int bx, int by, int gr) {
    int32_t x0 = ax * 32 + 16, y0 = ay * 32 + 16, x1 = bx * 32 + 16, y1 = by * 32 + 16;
    int32_t dx = x1 - x0, dy = y1 - y0;
    int32_t len = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    int steps = len / 6 + 1, r = gr ? 22 : 11;
    for (int i = 0; i <= steps; i++) {
        int32_t px = x0 + dx * i / steps, py = y0 + dy * i / steps;
        for (int c = 0; c < 4; c++) {
            int qx = (px + ((c & 1) ? r : -r)) >> 5, qy = (py + ((c & 2) ? r : -r)) >> 5;
            if (!gelaende(qx, qy)) return 0;
        }
    }
    return 1;
}

/* Planen: füllt n->wp mit geglätteten Wegpunkten (nächster zuerst). */
static int planen(Nav *v, uint32_t tick) {
    if (!karte_ok()) return 0;
    uint8_t *e = v->e; int gr = gross(e);
    int sx = ex(e) >> 13, sy = ey(e) >> 13, zx = v->zx >> 13, zy = v->zy >> 13;
    if (!drin(sx, sy) || !drin(zx, zy)) return 0;
    static Pkt roh[4096];
    int n = astar(e, sx, sy, zx, zy, gr, roh, 4096);
    if (!n && gr) n = astar(e, sx, sy, zx, zy, 0, roh, 4096);
    if (!n) return 0;
    /* roh: [n-1]=Start ... [0]=Ziel. Glätten: vom Start aus jeweils so weit wie möglich geradeaus. */
    int k = 0, cur = n - 1;
    while (cur > 0 && k < MAX_WP) {
        int nxt = cur - 1;
        for (int j = 0; j < cur; j++) {   /* weitester sichtbarer Punkt (kleinster Index) */
            if (cur - j > 24) continue;     /* Teilstücke höchstens 24 Felder */
            if (sichtlinie(roh[cur].x, roh[cur].y, roh[j].x, roh[j].y, gr)) { nxt = j; break; }
        }
        v->wp[k++] = roh[nxt];
        cur = nxt;
    }
    v->n = k; v->i = 0;
    v->lx = sx; v->ly = sy; v->seit = tick;
    return k > 0;
}

static void senden(Nav *v, uint32_t tick) {
    int letzt = (v->i == v->n - 1);
    int32_t x = letzt ? v->zx : (v->wp[v->i].x * 32 + 16) << 8;
    int32_t y = letzt ? v->zy : (v->wp[v->i].y * 32 + 16) << 8;
    befehl_bewegen(v->e, x, y);
    v->gesendet = tick;
}

static Nav *suche(uint8_t *e) { for (int i = 0; i < n_nav; i++) if (nav[i].e == e) return &nav[i]; return 0; }
void wege_stop(uint8_t *e) { Nav *v = suche(e); if (v) *v = nav[--n_nav]; }
int wege_aktiv(uint8_t *e) { return suche(e) != 0; }

static void starten(uint8_t *e, int32_t x, int32_t y, uint32_t tick) {
    if (!cfg.wegplanung) { befehl_bewegen(e, x, y); return; }
    Nav *v = suche(e);
    if (!v) { if (n_nav >= MAX_NAV) { befehl_bewegen(e, x, y); return; } v = &nav[n_nav++]; }
    memset(v, 0, sizeof *v);
    v->e = e; v->id = *(int32_t *)(e + E_ID); v->zx = x; v->zy = y;
    if (!planen(v, tick)) { *v = nav[--n_nav]; befehl_bewegen(e, x, y); return; }
    senden(v, tick);
}

void wege_einzel(uint8_t *e, int32_t x, int32_t y, uint32_t tick) {
    if (!bodeneinheit(typ(e)) || !karte_ok()) { befehl_bewegen(e, x, y); return; }
    starten(e, x, y, tick);
}

/* Weglänge in Feldern (A*, Gelände), -1 wenn unerreichbar. */
int wege_laenge(uint8_t *e, int32_t x, int32_t y) {
    if (!karte_ok()) return -1;
    int sx = ex(e) >> 13, sy = ey(e) >> 13, zx = x >> 13, zy = y >> 13;
    if (!drin(sx, sy) || !drin(zx, zy)) return -1;
    if (sx == zx && sy == zy) return 0;
    static Pkt roh[4096];
    int n = astar(e, sx, sy, zx, zy, gross(e), roh, 4096);
    if (!n || roh[0].x != zx || roh[0].y != zy) return -1;
    return g_kosten[zx + zy * W] / 10;
}
static inline int frei_fuer_fahrzeug(int x, int y) { return drin(x, y) && (feld(x, y)[0] & 0xFF) == 0; }
int wege_feld_frei(int x, int y) { return karte_ok() && frei_fuer_fahrzeug(x, y); }

/* --- Formation --------------------------------------------------------- */
static int reserviert(int x, int y, uint8_t **gruppe, int n) {
    for (int i = 0; i < n_nav; i++) {
        if ((nav[i].zx >> 13) != x || (nav[i].zy >> 13) != y) continue;
        int eigen = 0;
        for (int k = 0; k < n; k++) if (gruppe[k] == nav[i].e) { eigen = 1; break; }
        if (!eigen) return 1;
    }
    return 0;
}

void wege_gruppe(uint8_t **e, int n, int32_t x, int32_t y, int32_t *zx, int32_t *zy, uint32_t tick) {
    if (n <= 0) return;
    if (!cfg.formation) {
        for (int i = 0; i < n; i++) { if (zx) { zx[i] = x; zy[i] = y; } if (bodeneinheit(typ(e[i])) && karte_ok()) starten(e[i], x, y, tick); else befehl_bewegen(e[i], x, y); }
        return;
    }
    if (!karte_ok()) {
        for (int i = 0; i < n; i++) { befehl_bewegen(e[i], x, y); if (zx) { zx[i] = x; zy[i] = y; } }
        return;
    }
    int tx = x >> 13, ty = y >> 13;
    if (tx < 0) tx = 0;
    if (ty < 0) ty = 0;
    if (tx >= W) tx = W - 1;
    if (ty >= H) ty = H - 1;
    int gr_alle = 0;
    for (int i = 0; i < n; i++) gr_alle |= gross(e[i]);

    /* Breitensuche ab Zielfeld über befahrbares Gelände; freie Felder werden Plätze. */
    static Pkt platz[256]; static uint8_t platz_gross[256]; int np = 0;
    static int32_t q[65536]; int qa = 0, qe = 0;
    if (++b_gen == 0) { memset(b_mark, 0, (size_t)W * H * 4); b_gen = 1; }
    /* Startfeld: Ziel oder nächstes befahrbares Feld */
    if (!gelaende(tx, ty)) {
        int best = -1, bd = 1 << 30;
        for (int r = 1; r <= 6 && best < 0; r++)
            for (int yy = ty - r; yy <= ty + r; yy++)
                for (int xx = tx - r; xx <= tx + r; xx++)
                    if (gelaende(xx, yy)) { int d = (xx - tx) * (xx - tx) + (yy - ty) * (yy - ty); if (d < bd) { bd = d; best = xx + yy * W; } }
        if (best < 0) { for (int i = 0; i < n; i++) { befehl_bewegen(e[i], x, y); if (zx) { zx[i] = x; zy[i] = y; } } return; }
        tx = best % W; ty = best / W;
    }
    q[qe++] = tx + ty * W; b_mark[tx + ty * W] = b_gen;
    int brauche = n, gross_rest = 0;
    for (int i = 0; i < n; i++) gross_rest += gross(e[i]);
    while (qa < qe && np < brauche && np < 256) {
        int c = q[qa++], cx = c % W, cy = c / W;
        if ((cx - tx) * (cx - tx) + (cy - ty) * (cy - ty) > 14 * 14) break;
        if (!steht_fremd(cx, cy, e, n) && !reserviert(cx, cy, e, n)) {
            int ok = 1, ist_gross = 0;
            for (int p = 0; p < np; p++) {   /* Abstand zu großen Plätzen */
                int ddx = platz[p].x - cx, ddy = platz[p].y - cy;
                if (ddx < 0) ddx = -ddx;
                if (ddy < 0) ddy = -ddy;
                if (platz_gross[p] && ddx <= 1 && ddy <= 1) { ok = 0; break; }
            }
            if (ok && gross_rest > 0 && befahrbar(cx, cy, 1)) {
                for (int p = 0; p < np; p++) {
                    int ddx = platz[p].x - cx, ddy = platz[p].y - cy;
                    if (ddx < 0) ddx = -ddx;
                    if (ddy < 0) ddy = -ddy;
                    if (ddx <= 1 && ddy <= 1) { ok = 0; break; }
                }
                if (ok) { ist_gross = 1; gross_rest--; }
                else ok = 1;   /* dann eben normaler Platz */
            }
            if (ok) { platz[np] = (Pkt){ cx, cy }; platz_gross[np] = ist_gross; np++; }
        }
        for (int d = 0; d < 8 && qe < 65536; d++) {
            int nx = cx + NX[d], ny = cy + NY[d];
            if (!gelaende(nx, ny) || b_mark[nx + ny * W] == b_gen) continue;
            if (d >= 4 && !(gelaende(cx + NX[d], cy) && gelaende(cx, cy + NY[d]))) continue;
            b_mark[nx + ny * W] = b_gen; q[qe++] = nx + ny * W;
        }
    }

    /* Zuordnung: Einheiten nahe am Ziel zuerst, jede nimmt den ihr nächsten passenden Platz. */
    static int reihe[256]; static uint8_t belegt[256];
    int m = n > 256 ? 256 : n;
    for (int i = 0; i < m; i++) reihe[i] = i;
    for (int i = 1; i < m; i++) {
        int a = reihe[i], j = i;
        int32_t da = abst2(ex(e[a]), ey(e[a]), x, y);
        while (j > 0 && abst2(ex(e[reihe[j - 1]]), ey(e[reihe[j - 1]]), x, y) > da) { reihe[j] = reihe[j - 1]; j--; }
        reihe[j] = a;
    }
    memset(belegt, 0, sizeof belegt);
    for (int r = 0; r < m; r++) {
        int i = reihe[r], gr = gross(e[i]);
        int best = -1; int32_t bd = 0x7fffffff;
        for (int pass = 0; pass < 2 && best < 0; pass++)
            for (int p = 0; p < np; p++) {
                if (belegt[p] || (pass == 0 && gr && !platz_gross[p]) || (pass == 0 && !gr && platz_gross[p] && gross_rest < 0)) continue;
                int32_t d = abst2(ex(e[i]), ey(e[i]), (platz[p].x * 32 + 16) << 8, (platz[p].y * 32 + 16) << 8);
                if (d < bd) { bd = d; best = p; }
            }
        int32_t px = x, py = y;
        if (best >= 0) { belegt[best] = 1; px = (platz[best].x * 32 + 16) << 8; py = (platz[best].y * 32 + 16) << 8; }
        if (zx) { zx[i] = px; zy[i] = py; }
        if (bodeneinheit(typ(e[i]))) starten(e[i], px, py, tick);
        else befehl_bewegen(e[i], px, py);
    }
    (void)gr_alle;
}

/* --- je Tick ----------------------------------------------------------- */
void wege_tick(uint32_t tick) {
    int neu_geplant = 0;
    for (int i = 0; i < n_nav; i++) {
        Nav *v = &nav[i];
        uint8_t *e = v->e;
        if (!lebt(e) || *(int32_t *)(e + E_ID) != v->id) { *v = nav[--n_nav]; i--; continue; }
        int befehl = *(int32_t *)(e + E_BEFEHL);
        if (befehl != 0 && befehl != 1) { *v = nav[--n_nav]; i--; continue; }     /* kämpft o.ä. */
        if (tick - v->gesendet < 3) continue;
        int cx = ex(e) >> 13, cy = ey(e) >> 13;
        if (cx != v->lx || cy != v->ly) { v->lx = cx; v->ly = cy; v->seit = tick; }

        if (befehl == 1) {
            /* fremder Befehl? (Spielziel weicht von unserem Wegpunkt ab) */
            int letzt = (v->i == v->n - 1);
            int wx = letzt ? (v->zx >> 13) : v->wp[v->i].x, wy = letzt ? (v->zy >> 13) : v->wp[v->i].y;
            int gx = *(int32_t *)(e + E_ZIELX) >> 13, gy = *(int32_t *)(e + E_ZIELY) >> 13;
            if (gx - wx > 1 || wx - gx > 1 || gy - wy > 1 || wy - gy > 1) { *v = nav[--n_nav]; i--; continue; }
        }
        int ddx = cx - v->wp[v->i].x, ddy = cy - v->wp[v->i].y;
        if (ddx < 0) ddx = -ddx;
        if (ddy < 0) ddy = -ddy;
        if (v->i < v->n - 1 && ddx <= 1 && ddy <= 1) { v->i++; senden(v, tick); continue; }

        int fertig = (v->i == v->n - 1) && ddx <= 1 && ddy <= 1;
        if (befehl == 0 && fertig) { *v = nav[--n_nav]; i--; continue; }
        if ((befehl == 0 || tick - v->seit > STAU_TICKS) && neu_geplant < MAX_NEU) {
            /* steckt fest oder hat aufgegeben: neu planen */
            if (++v->neu > 4) { *v = nav[--n_nav]; i--; continue; }
            neu_geplant++;
            if (!planen(v, tick)) { *v = nav[--n_nav]; i--; continue; }
            senden(v, tick);
        }
    }
}
