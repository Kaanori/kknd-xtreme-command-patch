#pragma once
#include <stdint.h>
/* Tanker: nächster freier Bohrturm/Kraftwerk und Ausweichen bei Blockade. */
void tanker_reset(void);
void tanker_tick(int ich, uint32_t tick);
