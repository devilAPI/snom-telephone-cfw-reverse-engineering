/*
 * Portable amxr re-implementation. See amxr.h and docs/re/audio-amxr.md.
 *
 * The resampler table below is the one recovered from amxr.ko:
 *     { id, taps, down, up, coefficients }
 * (the module stores down before up; the filter names agree with that order).
 */
#include "amxr.h"
#include "amxr_coeffs.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define AMXR_RING 16384

struct amxr_conn {
    struct amxr_conn *next;
    amxr_port *src, *dst;
    unsigned desc;
    unsigned loss_db;
    int taps, up, down;
    const int16_t *coeff;
    int16_t hist[256];
    int16_t in[8192];
    int16_t out[8192];
};

struct amxr_port {
    struct amxr_port *next;
    amxr_engine *engine;
    char name[32];
    int rate, channels, frame;
    amxr_pull_fn pull;
    void *ctx;
    int16_t ring[AMXR_RING];
    int head, count;
};

struct amxr_engine {
    amxr_port *ports;
    struct amxr_conn *conns;
};

/* id, taps, down, up, coefficients */
static const struct {
    int id, taps, down, up;
    const int16_t *coeff;
} resamp[] = {
    { 4, 60, 3, 1, amxr_fir_decim3to1 },
    { 9, 32, 1, 3, amxr_fir_resamp1to3 },
    { 5, 46, 2, 1, amxr_fir_decim2to1 },
    { 6, 28, 3, 2, amxr_fir_resamp3to2 },
    { 7, 24, 6, 5, amxr_fir_resamp6to5 },
    { 8, 18, 1, 2, amxr_fir_resamp1to2 },
    { 13, 20, 4, 5, amxr_fir_resamp4to5 },
    { 3, 60, 4, 1, amxr_fir_decim4to1 },
    { 2, 60, 5, 1, amxr_fir_decim5to1 },
    { 1, 60, 6, 1, amxr_fir_decim6to1 },
    { 10, 24, 1, 4, amxr_fir_resamp1to4 },
    { 11, 24, 1, 5, amxr_fir_resamp1to5 },
    { 12, 24, 1, 6, amxr_fir_resamp1to6 },
};

static const int n_resamp = (int)(sizeof(resamp) / sizeof(resamp[0]));

amxr_engine *amxr_engine_new(void)
{
    return calloc(1, sizeof(amxr_engine));
}

void amxr_engine_free(amxr_engine *e)
{
    if (!e)
        return;
    while (e->conns) {
        struct amxr_conn *c = e->conns;
        e->conns = c->next;
        free(c);
    }
    while (e->ports) {
        amxr_port *p = e->ports;
        e->ports = p->next;
        free(p);
    }
    free(e);
}

amxr_port *amxr_port_create(amxr_engine *e, const char *name, int rate,
                            int channels, amxr_pull_fn pull, void *ctx,
                            int frame)
{
    amxr_port *p;

    if (!e || !name || rate <= 0 || channels < 1 || channels > AMXR_MAX_CHANNELS)
        return NULL;
    p = calloc(1, sizeof(*p));
    if (!p)
        return NULL;
    p->engine = e;
    snprintf(p->name, sizeof(p->name), "%s", name);
    p->rate = rate;
    p->channels = channels;
    p->pull = pull;
    p->ctx = ctx;
    p->frame = frame > 0 ? frame : 80;
    p->next = e->ports;
    e->ports = p;
    return p;
}

void amxr_port_destroy(amxr_port *p)
{
    /* Connections are owned by the engine; the caller must disconnect. */
    free(p);
}

amxr_port *amxr_port_by_name(amxr_engine *e, const char *name)
{
    amxr_port *p;

    for (p = e ? e->ports : NULL; p; p = p->next)
        if (!strcmp(p->name, name))
            return p;
    return NULL;
}

int amxr_resampler_for(int src_hz, int dst_hz)
{
    int i, a, b, g;

    if (src_hz == dst_hz)
        return 0;
    if (!src_hz || !dst_hz)
        return -1;

    /* Reduce src:dst and match the table's (down, up) pair. */
    a = src_hz;
    b = dst_hz;
    while (b) { int t = a % b; a = b; b = t; }
    g = a;
    for (i = 0; i < n_resamp; i++)
        if (resamp[i].down == src_hz / g && resamp[i].up == dst_hz / g)
            return resamp[i].id;
    return -1;
}

static int find_resamp(int id)
{
    int i;
    for (i = 0; i < n_resamp; i++)
        if (resamp[i].id == id)
            return i;
    return -1;
}

unsigned amxr_loss_gain_q16(unsigned loss_db)
{
    if (loss_db >= 64)
        return 0;
    return amxr_loss_q16[loss_db];
}

int amxr_connect(amxr_engine *e, amxr_port *src, amxr_port *dst,
                 unsigned desc)
{
    unsigned src_ch = (desc >> 12) & 0xf;
    unsigned src_line = (desc >> 8) & 0xf;
    unsigned dst_ch = (desc >> 4) & 0xf;
    unsigned dst_line = desc & 0xf;
    unsigned mode = (desc >> 16) & 0xf;
    struct amxr_conn *c;
    int id;

    if (!e || !src || !dst)
        return -1;
    if ((int)src_ch != src->channels || (int)dst_ch != dst->channels)
        return -1;
    if ((int)src_line >= src->channels || (int)dst_line >= dst->channels)
        return -1;
    if (src == dst)
        return -1;

    if (src->rate == dst->rate) {
        if (mode != 0)
            return -1;
        id = 0;
    } else {
        if (src->rate > dst->rate && mode != 1 && mode != 3)
            return -1;
        if (src->rate < dst->rate && mode != 2 && mode != 3)
            return -1;
        id = amxr_resampler_for(src->rate, dst->rate);
        if (id < 0)
            return -1;
    }

    for (c = e->conns; c; c = c->next)
        if (c->src == src && c->dst == dst && c->desc == desc)
            return 0;               /* already connected */

    c = calloc(1, sizeof(*c));
    if (!c)
        return -1;
    c->src = src;
    c->dst = dst;
    c->desc = desc;
    c->loss_db = 0;
    if (id) {
        int k = find_resamp(id);
        if (k < 0) {
            free(c);
            return -1;
        }
        c->taps = resamp[k].taps;
        c->up = resamp[k].up;
        c->down = resamp[k].down;
        c->coeff = resamp[k].coeff;
    }
    c->next = e->conns;
    e->conns = c;
    return 0;
}

int amxr_disconnect(amxr_engine *e, amxr_port *src, amxr_port *dst)
{
    struct amxr_conn **pp;

    for (pp = e ? &e->conns : NULL; pp && *pp; pp = &(*pp)->next) {
        if ((*pp)->src == src && (*pp)->dst == dst) {
            struct amxr_conn *c = *pp;
            *pp = c->next;
            free(c);
            return 0;
        }
    }
    return -1;
}

int amxr_set_loss(amxr_engine *e, amxr_port *src, amxr_port *dst,
                  unsigned desc, unsigned loss_db)
{
    struct amxr_conn *c;
    if (loss_db >= 64)
        return -1;
    for (c = e->conns; c; c = c->next)
        if (c->src == src && c->dst == dst && c->desc == desc) {
            c->loss_db = loss_db;
            return 0;
        }
    return -1;
}

int amxr_get_loss(amxr_engine *e, amxr_port *src, amxr_port *dst,
                  unsigned desc, unsigned *loss_db)
{
    struct amxr_conn *c;
    for (c = e->conns; c; c = c->next)
        if (c->src == src && c->dst == dst && c->desc == desc) {
            *loss_db = c->loss_db;
            return 0;
        }
    return -1;
}

static void hist_push(struct amxr_conn *c, const int16_t *in, int n)
{
    if (n >= c->taps) {
        memcpy(c->hist, in + n - c->taps, c->taps * sizeof(int16_t));
        return;
    }
    memmove(c->hist, c->hist + n, (c->taps - n) * sizeof(int16_t));
    memcpy(c->hist + c->taps - n, in, n * sizeof(int16_t));
}

/* Rational resampler: up/down with a polyphase FIR. */
static void resample(struct amxr_conn *c, const int16_t *in, int in_n,
                     int16_t *out, int out_n)
{
    int n, j, phase;

    /* The module stores the filter blocked by polyphase: phase p occupies
     * coeff[p*taps .. (p+1)*taps). */
    for (n = 0; n < out_n; n++) {
        int num = n * c->down;
        int base = num / c->up;
        int32_t acc = 0;

        phase = num % c->up;
        for (j = 0; j < c->taps; j++) {
            int idx = base - j;
            int16_t x;

            if (idx >= 0)
                x = (idx < in_n) ? in[idx] : 0;
            else
                x = c->hist[c->taps + idx];
            acc += (int32_t)c->coeff[phase * c->taps + j] * x;
        }
        acc >>= 15;
        if (acc > 32767)
            acc = 32767;
        if (acc < -32768)
            acc = -32768;
        out[n] = (int16_t)acc;
    }
    hist_push(c, in, in_n);
}

static void ring_add(amxr_port *p, const int16_t *src, int n, unsigned gain)
{
    int i;
    for (i = 0; i < n && p->count < AMXR_RING; i++) {
        int32_t v = (int32_t)src[i] * (int32_t)gain >> 16;
        int pos = (p->head + p->count) % AMXR_RING;
        int32_t mixed = p->ring[pos] + v;
        if (mixed > 32767)
            mixed = 32767;
        if (mixed < -32768)
            mixed = -32768;
        p->ring[pos] = (int16_t)mixed;
        p->count++;
    }
}

void amxr_service(amxr_engine *e, int frames)
{
    struct amxr_conn *c;

    if (!e || frames <= 0 || frames > 1024)
        return;
    for (c = e->conns; c; c = c->next) {
        int need;
        unsigned gain = amxr_loss_gain_q16(c->loss_db);

        if (!c->src->pull)
            continue;
        if (!c->up) {
            /* identity */
            if (frames > (int)(sizeof(c->in) / sizeof(c->in[0])))
                continue;
            c->src->pull(c->src->ctx, c->in, frames);
            ring_add(c->dst, c->in, frames, gain);
            continue;
        }
        need = (frames * c->down + c->up - 1) / c->up + 1;
        if (need > (int)(sizeof(c->in) / sizeof(c->in[0])))
            continue;
        c->src->pull(c->src->ctx, c->in, need);
        resample(c, c->in, need, c->out, frames);
        ring_add(c->dst, c->out, frames, gain);
    }
}

int amxr_read(amxr_port *p, int16_t *dst, int frames)
{
    int n = 0;
    if (!p || !dst || frames <= 0)
        return 0;
    while (n < frames && p->count > 0) {
        dst[n++] = p->ring[p->head];
        p->head = (p->head + 1) % AMXR_RING;
        p->count--;
    }
    return n;
}

int amxr_queued(const amxr_port *p)
{
    return p ? p->count : 0;
}
