/*
 * APM codec register sequences, recovered from ApmHw_* in the stock
 * 2.6.27 kernel. See docs/re/audio-apm-i2s.md.
 *
 * Nothing here touches the DMA engine or the analog gain calibration; it is
 * the deterministic register part that can be unit-tested today.
 */
#include "apm_regs.h"

const struct snom_apm_rate snom_apm_rates[] = {
    { 48000, 0xc0000000, 0x7dd4, 0x3eea209b },
    { 46000, 0xb8000000, 0x7896, 0x3c4b09ea },
    { 45000, 0xb4000000, 0x75f7, 0x3afb7e91 },
    { 44100, 0xb0666666, 0x739b, 0x39cd8128 },
    { 40000, 0xa0000000, 0x68db, 0x346dc5d6 },
    { 36000, 0x90000000, 0x5e5f, 0x2f2f9874 },
    { 32000, 0x80000000, 0x53e2, 0x29f16b12 },
    { 24000, 0x60000000, 0x3eea, 0x1f75104d },
    { 22050, 0x58333333, 0x39cd, 0x1ce6c094 },
    { 16000, 0x40000000, 0x29f1, 0x14f8b589 },
    { 11025, 0x2c19999a, 0x1ce6, 0x0e73604a },
    {  8000, 0x20000000, 0x14f8, 0x0a7c5ac4 },
    {  1600, 0x06666666, 0x0432, 0x0218def4 },
    {  1200, 0x04cccccc, 0x0325, 0x0192a737 },
};
const int snom_apm_nrates = (int)(sizeof(snom_apm_rates) / sizeof(snom_apm_rates[0]));

/* Divider registers per channel (recovered). */
static const uint32_t rate_reg[3] = { 0x044, 0x074, 0x228 };

static void apm_wr(const struct snom_apm_io *io, uint32_t off, uint32_t v)
{
    io->write(io->ctx, off, v);
}

static void apm_set(const struct snom_apm_io *io, uint32_t off, uint32_t mask,
                    uint32_t v)
{
    apm_wr(io, off, (io->read(io->ctx, off) & ~mask) | (v & mask));
}

int snom_apm_init(const struct snom_apm_io *io)
{
    if (!io || !io->read || !io->write)
        return -1;

    apm_set(io, 0x004, 0x3f, 0x3f);
    apm_set(io, 0x004, 0xff, 0xff);
    apm_set(io, 0x008, 0xff, 0);
    apm_wr(io, 0x00c, 0x00810204);
    apm_wr(io, 0x018, 0x00000420);
    apm_wr(io, 0x01c, 0x00000420);
    apm_wr(io, 0x020, 0xe0000000);
    apm_wr(io, 0x024, 0);
    apm_wr(io, 0x028, 0x02130000);
    apm_wr(io, 0x02c, 0x00337fff);
    apm_wr(io, 0x03c, 0x0000031d);
    apm_wr(io, 0x040, 0x031314f8);
    apm_wr(io, 0x048, 0x00000010);
    apm_wr(io, 0x04c, 0x00005000);
    apm_wr(io, 0x080, 0x53e2d624);
    apm_wr(io, 0x084, 0x00000006);
    apm_wr(io, 0x088, 0);
    apm_set(io, 0x0a0, 0x80000000, 0);
    apm_set(io, 0x120, 1, 0);
    apm_set(io, 0x13c, 0x180, 0);
    apm_wr(io, 0x160, 0x80000000);
    apm_wr(io, 0x164, 0);
    apm_wr(io, 0x168, 0);
    apm_wr(io, 0x218, 0x00000400);
    apm_wr(io, 0x21c, 0x80080000);
    apm_wr(io, 0x220, 0x00000205);
    apm_wr(io, 0x224, 0x031314f8);
    apm_wr(io, 0x228, 0x20000000);
    apm_wr(io, 0x22c, 0x00000010);
    apm_wr(io, 0x230, 2);
    apm_wr(io, 0x234, 0);
    apm_wr(io, 0x284, 0);
    apm_set(io, 0x084, 0xf00, 0x700);
    return 0;
}

int snom_apm_channel_enable(const struct snom_apm_io *io, int ch)
{
    if (!io || ch < 0 || ch > 2)
        return -1;
    if (ch == 0) {
        apm_wr(io, 0x004, 0x50);
        apm_wr(io, 0x104, 0xffffffff);
        apm_wr(io, 0x114, 0xffffffff);
        apm_wr(io, 0x000, 10);
        apm_set(io, 0x00c, 0x50000000, 0x50000000);
        apm_set(io, 0x020, 0x80000000, 0);
    } else if (ch == 1) {
        apm_wr(io, 0x004, 0xa0);
        apm_wr(io, 0x10c, 0xffffffff);
        apm_wr(io, 0x114, 0xffffffff);
        apm_wr(io, 0x000, 0x0c);
        apm_set(io, 0x00c, 0xa0000000, 0xa0000000);
        apm_set(io, 0x050, 0x80000000, 0);
    } else {
        apm_wr(io, 0x204, 0x40);
        apm_wr(io, 0x264, 0xffffffff);
        apm_wr(io, 0x26c, 0xffffffff);
        apm_wr(io, 0x200, 0x0b);
        apm_set(io, 0x20c, 0x10000000, 0x10000000);
        apm_set(io, 0x21c, 0x80000000, 0);
    }
    return 0;
}

int snom_apm_channel_disable(const struct snom_apm_io *io, int ch)
{
    if (!io || ch < 0 || ch > 2)
        return -1;
    if (ch == 0) {
        apm_set(io, 0x00c, 0x50000000, 0);
        apm_set(io, 0x020, 0x80000000, 0x80000000);
    } else if (ch == 1) {
        apm_set(io, 0x00c, 0xa0000000, 0);
        apm_set(io, 0x050, 0x80000000, 0x80000000);
    } else {
        apm_set(io, 0x20c, 0x10000000, 0);
        apm_set(io, 0x21c, 0x80000000, 0x80000000);
    }
    return 0;
}

int snom_apm_set_rate(const struct snom_apm_io *io, int ch, int hz)
{
    int i;

    if (!io || ch < 0 || ch > 2)
        return -1;
    for (i = 0; i < snom_apm_nrates; i++) {
        if (snom_apm_rates[i].hz != hz)
            continue;
        apm_wr(io, rate_reg[ch], snom_apm_rates[i].divider);
        /* ASRC coefficient write: data, then index with bit 8 strobe. */
        apm_wr(io, 0x080, snom_apm_rates[i].asrc);
        apm_set(io, 0x084, 0x100, 0x100);
        apm_set(io, 0x084, 0x100, 0);
        return 0;
    }
    return -1;
}

int snom_apm_get_rate(const struct snom_apm_io *io, int ch, int *hz)
{
    uint32_t v;
    int i;

    if (!io || ch < 0 || ch > 2 || !hz)
        return -1;
    v = io->read(io->ctx, rate_reg[ch]);
    for (i = 0; i < snom_apm_nrates; i++)
        if (snom_apm_rates[i].divider == v) {
            *hz = snom_apm_rates[i].hz;
            return 0;
        }
    return -1;
}

int snom_apm_set_tx_mux(const struct snom_apm_io *io, int ch, int alt)
{
    uint32_t reg;

    if (!io || ch < 0 || ch > 2)
        return -1;
    reg = (ch == 0) ? 0x040 : (ch == 1) ? 0x070 : 0x224;
    apm_set(io, reg, 0x02000000, alt ? 0x02000000 : 0);
    return 0;
}

int snom_apm_set_spk_mode(const struct snom_apm_io *io, int dev, int mode,
                          int val)
{
    uint32_t shift, mask;

    if (!io || (dev != 0 && dev != 1) || (mode != 0 && mode != 1) || val < 0 || val > 3)
        return -1;
    if (dev == 0)
        shift = (mode == 0) ? 0x10 : 0x12;
    else
        shift = (mode == 0) ? 0x0c : 0x0e;
    mask = 3u << shift;
    apm_set(io, 0x138, mask, (uint32_t)val << shift);
    return 0;
}

int snom_apm_amp_power(const struct snom_apm_io *io, int dev, int amp,
                       int down)
{
    uint32_t reg, mask;

    if (!io || (dev != 0 && dev != 1))
        return -1;
    if (amp) {
        /* chip power-down bits (0x13c/0x134) */
        reg = 0x13c;
        mask = (dev == 0) ? 0x200 : 0x400;
        apm_set(io, reg, mask, down ? mask : 0);
        reg = 0x134;
        mask = (dev == 0) ? 0x30000 : 0xc0000;
        apm_set(io, reg, mask, down ? mask : 0);
    } else {
        /* DAC mute fields */
        reg = (dev == 0) ? 0x120 : 0x120;
        mask = (dev == 0) ? 0x0c : 0x60;
        apm_set(io, reg, mask, down ? mask : 0);
    }
    return 0;
}

int snom_apm_irq_status(const struct snom_apm_io *io, uint32_t *status)
{
    uint32_t s = 0, v;

    if (!io || !status)
        return -1;
    v = io->read(io->ctx, 0x204);
    if (v & 0x40) s |= 0x10;
    v = io->read(io->ctx, 0x004);
    if (v & 0x80) s |= 0x08;
    if (v & 0x40) s |= 0x04;
    if (v & 0x10) s |= 0x01;
    if (v & 0x20) s |= 0x02;
    if (v & 0x02) s |= 0x40;
    if (v & 0x01) s |= 0x100;
    if (v & 0x08) s |= 0x20;
    if (v & 0x04) s |= 0x80;
    *status = s;
    return 0;
}

int snom_apm_irq_enable(const struct snom_apm_io *io, uint32_t mask, int on)
{
    /* status bit -> register bit in APM+0x008 */
    static const struct { uint32_t status, bit; } map[] = {
        { 0x040, 0x002 }, { 0x100, 0x001 }, { 0x020, 0x008 },
        { 0x080, 0x004 }, { 0x001, 0x010 }, { 0x002, 0x020 },
        { 0x004, 0x040 }, { 0x008, 0x080 },
    };
    unsigned i;

    if (!io)
        return -1;
    for (i = 0; i < sizeof(map) / sizeof(map[0]); i++)
        if (mask & map[i].status)
            apm_set(io, 0x008, map[i].bit, on ? map[i].bit : 0);
    if (mask & 0x10)
        apm_set(io, 0x208, 0x40, on ? 0x40 : 0);
    return 0;
}
