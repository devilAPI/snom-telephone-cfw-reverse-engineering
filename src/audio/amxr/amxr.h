/*
 * Portable re-implementation of the snom/Broadcom "amxr" audio mixer/router.
 *
 * The stock amxr.ko is proprietary ARM kernel code. This library reproduces
 * its observable behaviour (ports, connections, the 14-entry resampler
 * table, Q16 gain) in plain C, so it can be unit-tested on a PC and used by
 * an open /dev/amxr daemon or a thin kernel wrapper.
 *
 * Scope: mono streams. The descriptor bit layout from the reverse
 * engineering is validated exactly, but multichannel mixing is not
 * implemented yet (the phone uses mono everywhere).
 *
 * See docs/re/audio-amxr.md.
 */
#ifndef SNOM_AMXR_H
#define SNOM_AMXR_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AMXR_MAX_CHANNELS 4

typedef struct amxr_engine amxr_engine;
typedef struct amxr_port amxr_port;

/* Called to obtain `frames` mono samples at the port's own rate. A sink
 * port has no pull callback and is fed by the mixer. */
typedef void (*amxr_pull_fn)(void *ctx, int16_t *dst, int frames);

amxr_engine *amxr_engine_new(void);
void amxr_engine_free(amxr_engine *e);

/* rate in Hz, channels 1..4 (only 1 is mixed today), frame is the port's
 * nominal frame size in samples (80 = 5 ms at 16 kHz). */
amxr_port *amxr_port_create(amxr_engine *e, const char *name, int rate,
                            int channels, amxr_pull_fn pull, void *ctx,
                            int frame);
void amxr_port_destroy(amxr_port *p);
amxr_port *amxr_port_by_name(amxr_engine *e, const char *name);

/* Descriptor bits, verified from amxr.ko:
 *   [12:15] source channels  [8:11] source line
 *   [ 4: 7] dest channels    [0: 3] dest line
 *   [16:19] resample mode (0 none, 1 down, 2 up, 3 cross)
 * 0x1010 = mono -> mono, line 0, no resampling. */
int amxr_connect(amxr_engine *e, amxr_port *src, amxr_port *dst,
                 unsigned desc);
int amxr_disconnect(amxr_engine *e, amxr_port *src, amxr_port *dst);

/* Attenuation index 0..63, one dB per step (0 = unity); see q16GainMap. */
int amxr_set_loss(amxr_engine *e, amxr_port *src, amxr_port *dst,
                  unsigned desc, unsigned loss_db);
int amxr_get_loss(amxr_engine *e, amxr_port *src, amxr_port *dst,
                  unsigned desc, unsigned *loss_db);

/* Pull every source once, resample/mix into the destination queue. */
void amxr_service(amxr_engine *e, int frames);

/* Pop up to `frames` mixed samples from a destination port. Returns the
 * number of samples written. */
int amxr_read(amxr_port *p, int16_t *dst, int frames);

/* Number of samples queued on a port. */
int amxr_queued(const amxr_port *p);

/* Resampler id for a rate pair, or -1 if amxr would reject the pair. */
int amxr_resampler_for(int src_hz, int dst_hz);

/* Exposed for tests. */
unsigned amxr_loss_gain_q16(unsigned loss_db);

#ifdef __cplusplus
}
#endif

#endif
