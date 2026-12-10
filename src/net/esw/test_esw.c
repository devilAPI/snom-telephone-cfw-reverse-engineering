/* Host tests for the ESW register helper against a fake register file. */
#include "esw_regs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct fake { uint32_t *r; uint32_t *c; };
static uint32_t fr(void *x, uint32_t o) { return ((struct fake *)x)->r[o / 4]; }
static void fw(void *x, uint32_t o, uint32_t v) { ((struct fake *)x)->r[o / 4] = v; }
static uint32_t cr(void *x, uint32_t o) { return ((struct fake *)x)->c[o / 4]; }
static void cw(void *x, uint32_t o, uint32_t v) { ((struct fake *)x)->c[o / 4] = v; }

int main(void)
{
    struct fake f;
    struct snom_esw_io io = { fr, fw, cr, cw, &f };
    int v;

    f.r = calloc(0xb0000 / 4, 4);
    f.c = calloc(0x1000 / 4, 4);
    assert(f.r && f.c);

    assert(snom_esw_init(&io) == 0);
    assert(f.r[0xa0058 / 4] == 3);
    assert((f.r[0xa0040 / 4] & 0x0c) == 0x0c);
    assert((f.r[0xa0040 / 4] & 0x10) == 0);

    assert(snom_esw_port_enable(&io, 0, 1) == 0);
    assert((f.r[0x00 / 4] & ESW_PORT_MAC_BOTH) == 0);
    assert(snom_esw_port_enable(&io, 0, 0) == 0);
    assert((f.r[0x00 / 4] & ESW_PORT_MAC_BOTH) == ESW_PORT_MAC_BOTH);

    assert(snom_esw_stp_set(&io, 0, 3) == 0);
    assert(((f.r[0x00 / 4] >> ESW_STP_SHIFT) & 7) == 4);
    assert(snom_esw_stp_set(&io, 0, 9) == -1);

    f.r[0xa0800 / 4] = 1;
    assert(snom_esw_link(&io, 0) == 1);
    f.r[0xa0820 / 4] = 1 | (2u << 2);
    assert(snom_esw_speed(&io, 0) == 100);
    assert(snom_esw_speed(&io, 1) == 1000);

    assert(snom_esw_vlan_untagged_set(&io, 0, 100) == 0);
    assert(snom_esw_vlan_untagged_get(&io, 0, &v) == 0 && v == 100);
    assert(snom_esw_vlan_untagged_set(&io, 1, 0x1fff) == -1);

    assert(snom_esw_mii_cmd(0, 0x1e, 0) == 0x103c);
    assert(snom_esw_mii_cmd(0, 0x1e, 1) == 0x803c);
    assert(snom_esw_port_swap(0) == 2 && snom_esw_port_swap(1) == 1);

    f.c[0x84 / 4] = 0x100;
    assert(snom_esw_reset(&io) == 0);
    assert(f.c[0x84 / 4] == 0x100);

    free(f.r);
    free(f.c);
    puts("all esw tests passed");
    return 0;
}
