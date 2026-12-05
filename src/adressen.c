#include <string.h>
#include <stddef.h>
#include "adressen.h"

static const Adressen fassungen[] = {
    { "Steam v2.1.2",
      0x40e970, 0x4794ec, 0x423750, 0x42375c, { 0x83, 0x7e, 0x18, 0x01 },
      0x468b10, 0x46e8d0, 0x4780b0, 0x478a38, 0x478a3c, 0x478a58, 0x4793a8, 0x478a5c,
      0x47a548, 0x47a594, 0x47a5a0, 0x47a5a4, 0x47a6b0, 0x47c330, 0x47c334, 0x47c714,
      0x47caa0, 0x47d878, 0x47d958, 0x402ac0,
      0x4159f0, 0x417e90, 0x4192d0, 0x4448e0, 0x4447e0, 0x444650, 0x4449f0,
      0x4446d0, 0x444a60, 0x444b60, 0x444ad0, 0x444510, 0x4445b0 },
    /* GOG (Original 1997; englisch und Deutschpatch haben dieselben Adressen) */
    { "GOG",
      0x40ea20, 0x47953c, 0x423840, 0x42384c, { 0x83, 0x7e, 0x18, 0x01 },
      0x468b5c, 0x470508, 0x478100, 0x478a88, 0x478a8c, 0x478aa8, 0x4793f8, 0x478aac,
      0x47a598, 0x47a5e4, 0x47a5f0, 0x47a5f4, 0x47a700, 0x47c380, 0x47c384, 0x47c764,
      0x47caf0, 0x47d8c8, 0x47d9a8, 0x402ab0,
      0x415ab0, 0x417f50, 0x419390, 0x4448c0, 0x4447c0, 0x444630, 0x4449d0,
      0x4446b0, 0x444a40, 0x444b40, 0x444ab0, 0x4444f0, 0x444590 },
};

const Adressen *A;

int adressen_erkennen(int (*lesbar)(uintptr_t, size_t)) {
    for (size_t i = 0; i < sizeof fassungen / sizeof *fassungen; i++) {
        const Adressen *f = &fassungen[i];
        if (!lesbar(f->tick_fn, 7) || !lesbar(f->trigger_check, 4)) continue;
        const uint8_t *p = (const uint8_t *)(uintptr_t)f->tick_fn;
        uint32_t t; memcpy(&t, p + 2, 4);
        if (p[0] != 0xff || p[1] != 0x05 || t != f->tick || p[6] != 0xc3) continue;
        if (memcmp((const void *)(uintptr_t)f->trigger_check, f->trigger_check_bytes, 4) != 0) continue;
        A = f;
        return 1;
    }
    return 0;
}
