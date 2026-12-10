/*
 * Register-level APM codec helper for the snom D375 (BCM11107).
 *
 * Derived from the stock kernel's ApmHw_* routines (GPL) by disassembly;
 * see docs/re/audio-apm-i2s.md. The sequences are known, but the DMA FIFO
 * address is not, so this covers codec setup and PIO/rate configuration.
 *
 * The caller supplies a read/write backend (MMIO in a kernel driver, a fake
 * array in tests).
 */
#ifndef SNOM_APM_REGS_H
#define SNOM_APM_REGS_H

#include <stdint.h>

#define SNOM_APM_BASE 0x30600000u

struct snom_apm_io {
    uint32_t (*read)(void *ctx, uint32_t off);
    void (*write)(void *ctx, uint32_t off, uint32_t val);
    void *ctx;
};

/* Return 0 on success, -1 on an unsupported rate/channel. */
int snom_apm_init(const struct snom_apm_io *io);

int snom_apm_channel_enable(const struct snom_apm_io *io, int ch);
int snom_apm_channel_disable(const struct snom_apm_io *io, int ch);

/* Program a sample rate; ch is 0..2. Rates from the recovered table. */
int snom_apm_set_rate(const struct snom_apm_io *io, int ch, int hz);
int snom_apm_get_rate(const struct snom_apm_io *io, int ch, int *hz);

/* Speaker/amp controls. */
int snom_apm_set_tx_mux(const struct snom_apm_io *io, int ch, int alt);
int snom_apm_set_spk_mode(const struct snom_apm_io *io, int dev, int mode, int val);
int snom_apm_amp_power(const struct snom_apm_io *io, int dev, int amp, int down);

/* Interrupt helpers. */
int snom_apm_irq_status(const struct snom_apm_io *io, uint32_t *status);
int snom_apm_irq_enable(const struct snom_apm_io *io, uint32_t mask, int on);

/* Exposed for tests: the recovered rate table. */
struct snom_apm_rate {
    int hz;
    uint32_t divider;
    uint32_t shadow;
    uint32_t asrc;
};
extern const struct snom_apm_rate snom_apm_rates[];
extern const int snom_apm_nrates;

#endif
