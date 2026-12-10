/* Host tests for the APM register helper against a fake register file. */
#include "apm_regs.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

struct fake { uint32_t r[0x400]; };
static uint32_t fr(void *c, uint32_t o) { return ((struct fake *)c)->r[o / 4]; }
static void fw(void *c, uint32_t o, uint32_t v) { ((struct fake *)c)->r[o / 4] = v; }

int main(void)
{
    struct fake f;
    struct snom_apm_io io = { fr, fw, &f };
    int hz;
    uint32_t s;

    memset(&f, 0, sizeof(f));
    assert(snom_apm_init(&io) == 0);
    assert(f.r[0x00c / 4] == 0x00810204);
    assert(f.r[0x080 / 4] == 0x53e2d624);
    assert((f.r[0x084 / 4] & 0xf00) == 0x700);
    assert(f.r[0x218 / 4] == 0x400);

    assert(snom_apm_set_rate(&io, 0, 16000) == 0);
    assert(f.r[0x044 / 4] == 0x40000000);
    assert(f.r[0x080 / 4] == 0x14f8b589);
    assert((f.r[0x084 / 4] & 0x100) == 0);
    assert(snom_apm_get_rate(&io, 0, &hz) == 0 && hz == 16000);
    assert(snom_apm_set_rate(&io, 1, 8000) == 0);
    assert(f.r[0x074 / 4] == 0x20000000);
    assert(snom_apm_set_rate(&io, 0, 12345) == -1);

    assert(snom_apm_channel_enable(&io, 0) == 0);
    assert((f.r[0x020 / 4] & 0x80000000) == 0);
    assert((f.r[0x00c / 4] & 0xf0000000) == 0x50000000);
    assert(snom_apm_channel_disable(&io, 0) == 0);
    assert((f.r[0x020 / 4] & 0x80000000) != 0);

    assert(snom_apm_set_spk_mode(&io, 0, 0, 2) == 0);
    assert((f.r[0x138 / 4] & 0x30000) == 2u << 16);
    assert(snom_apm_amp_power(&io, 0, 1, 1) == 0);
    assert((f.r[0x13c / 4] & 0x200) != 0);
    assert((f.r[0x134 / 4] & 0x30000) != 0);

    f.r[0x004 / 4] = 0x80 | 0x40 | 0x04;
    f.r[0x204 / 4] = 0x40;
    assert(snom_apm_irq_status(&io, &s) == 0);
    assert((s & 0x10) && (s & 0x08) && (s & 0x04));
    assert(snom_apm_irq_enable(&io, 0x10, 1) == 0);
    assert((f.r[0x208 / 4] & 0x40) != 0);

    puts("all apm tests passed");
    return 0;
}
