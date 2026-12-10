/*
 * ESW register sequences, recovered from the stock bcmring_eth_sla.ko and
 * the built-in bcmring_esw/bcmring_net drivers. See docs/re/esw.md.
 *
 * The DMA packet path is not here; this is the switch/PHY control layer that
 * a 6.18 driver can reuse (and that can be tested against a fake register
 * file).
 */
#include "esw_regs.h"

#define ESW_PORT(p)  ((uint32_t)(p) * 8u)
#define ESW_G(off)   (0xa0000u + (uint32_t)(off))
#define ESW_VLAN(p)  (0x1a080u + (uint32_t)(p) * 0x10u)

static uint32_t rd(const struct snom_esw_io *io, uint32_t off)
{
    return io->read(io->ctx, off);
}

static void wr(const struct snom_esw_io *io, uint32_t off, uint32_t v)
{
    io->write(io->ctx, off, v);
}

static void set(const struct snom_esw_io *io, uint32_t off, uint32_t mask,
                uint32_t v)
{
    wr(io, off, (rd(io, off) & ~mask) | (v & mask));
}

int snom_esw_init(const struct snom_esw_io *io)
{
    if (!io || !io->read || !io->write)
        return -1;

    /* Release the switch core and enable the MACs. The clock tree
     * (CHIPC 0x0c bit 16, 100 MHz) must already be programmed; see
     * snom_esw_reset()/docs/re/esw.md for the full sequence. */
    set(io, ESW_G(0x58), 0x3, 0x3);
    set(io, ESW_G(0x40), (1u << 2) | (1u << 3), (1u << 2) | (1u << 3));
    set(io, ESW_G(0x40), 1u << 4, 0);
    return 0;
}

int snom_esw_reset(const struct snom_esw_io *io)
{
    uint32_t v;

    if (!io || !io->chipc_read || !io->chipc_write)
        return -1;
    v = io->chipc_read(io->ctx, 0x84);
    io->chipc_write(io->ctx, 0x84, v | 0x60);   /* assert ESWCLK + ESW */
    io->chipc_write(io->ctx, 0x84, v & ~0x60);  /* release */
    return 0;
}

int snom_esw_port_enable(const struct snom_esw_io *io, int port, int on)
{
    if (!io || (port != 0 && port != 1))
        return -1;
    /* clear both MAC-disable bits to enable, set them to disable */
    set(io, ESW_PORT(port), ESW_PORT_MAC_BOTH, on ? 0 : ESW_PORT_MAC_BOTH);
    return 0;
}

int snom_esw_stp_set(const struct snom_esw_io *io, int port, int state)
{
    if (!io || (port != 0 && port != 1) || state < 0 || state > 4)
        return -1;
    set(io, ESW_PORT(port), ESW_STP_MASK << ESW_STP_SHIFT,
        (uint32_t)(state + 1) << ESW_STP_SHIFT);
    return 0;
}

int snom_esw_link(const struct snom_esw_io *io, int port)
{
    if (!io || port < 0 || port > 31)
        return -1;
    return !!(rd(io, ESW_G(0x800)) & (1u << port));
}

int snom_esw_speed(const struct snom_esw_io *io, int port)
{
    uint32_t v;

    if (!io || (port != 0 && port != 1))
        return -1;
    v = (rd(io, ESW_G(0x820)) >> (port * 2)) & 3;
    return v == 2 ? 1000 : v == 1 ? 100 : 10;
}

int snom_esw_vlan_untagged_set(const struct snom_esw_io *io, int port, int vid)
{
    uint32_t v;

    if (!io || (port != 0 && port != 1) || vid < 0 || vid > 0xfff)
        return -1;
    v = rd(io, ESW_VLAN(port));
    wr(io, ESW_VLAN(port), (v & ~0xfffu) | (uint32_t)vid);
    return 0;
}

int snom_esw_vlan_untagged_get(const struct snom_esw_io *io, int port, int *vid)
{
    if (!io || (port != 0 && port != 1) || !vid)
        return -1;
    *vid = (int)(rd(io, ESW_VLAN(port)) & 0xfff);
    return 0;
}

uint32_t snom_esw_mii_cmd(int phy, int reg, int indirect)
{
    return ((uint32_t)(reg & 0x7f) << 1) |
           ((uint32_t)(phy + (indirect ? 0x80 : 0x10)) << 8);
}
