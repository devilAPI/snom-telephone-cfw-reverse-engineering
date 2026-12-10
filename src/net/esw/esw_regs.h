/*
 * Register-level ESW (Ethernet switch) helper for the snom D375 BCM11107.
 *
 * Recovered from bcmring_eth_sla.ko and the built-in bcmring_esw/bcmring_net
 * drivers; see docs/re/esw.md. Covers the verified switch setup, port
 * enable/STP, link/speed decode and untagged VLAN. Packet DMA and the MII
 * done-bit are not implemented (see the doc).
 */
#ifndef SNOM_ESW_REGS_H
#define SNOM_ESW_REGS_H

#include <stdint.h>

#define SNOM_ESW_BASE   0x30400000u
#define SNOM_ESW_GLOBAL 0x304a0000u

struct snom_esw_io {
    uint32_t (*read)(void *ctx, uint32_t off);   /* offset from ESW_BASE */
    void (*write)(void *ctx, uint32_t off, uint32_t val);
    /* CHIPC window, offset from 0x80000000. May be NULL for a pure test. */
    uint32_t (*chipc_read)(void *ctx, uint32_t off);
    void (*chipc_write)(void *ctx, uint32_t off, uint32_t val);
    void *ctx;
};

/* Clock, reset and switch core bring-up. */
int snom_esw_init(const struct snom_esw_io *io);
int snom_esw_reset(const struct snom_esw_io *io);

/* Ports 0/1 are the external PHYs, 8 is the CPU/IMP port. */
int snom_esw_port_enable(const struct snom_esw_io *io, int port, int on);
/* 802.1D state: 0 disabled, 1 listening, 2 learning, 3 forwarding, 4 blocking. */
int snom_esw_stp_set(const struct snom_esw_io *io, int port, int state);

int snom_esw_link(const struct snom_esw_io *io, int port);      /* 0/1 */
int snom_esw_speed(const struct snom_esw_io *io, int port);     /* 10/100/1000 */

int snom_esw_vlan_untagged_set(const struct snom_esw_io *io, int port, int vid);
int snom_esw_vlan_untagged_get(const struct snom_esw_io *io, int port, int *vid);

/* MII command encoding (data/op registers at 0x10/0x18/0x20, see doc). */
uint32_t snom_esw_mii_cmd(int phy, int reg, int indirect);

/* Port-record bit helpers (verified bits). Bits 0/1 are the two MAC
 * disable bits: the stock HAL clears them to enable the port. */
#define ESW_PORT_MAC_B    (1u << 1)
#define ESW_PORT_MAC_A    (1u << 0)
#define ESW_PORT_MAC_BOTH (ESW_PORT_MAC_A | ESW_PORT_MAC_B)
#define ESW_STP_SHIFT     5
#define ESW_STP_MASK      0x7u

/* The snom board swaps the two external ports. */
static inline int snom_esw_port_swap(int port)
{
    return port == 0 ? 2 : port == 1 ? 1 : 1 << port;
}

#endif
