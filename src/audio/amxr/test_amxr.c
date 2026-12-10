/*
 * Host-side tests for the portable amxr re-implementation.
 * Build: make -C src/audio/amxr test
 */
#include "amxr.h"

#include <assert.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

struct feed {
    int pos;
    int16_t value;      /* constant feed */
    int ramp;           /* 0 = constant, 1 = ramp */
};

static void feed_pull(void *ctx, int16_t *dst, int n)
{
    struct feed *f = ctx;
    int i;
    for (i = 0; i < n; i++) {
        if (f->ramp)
            dst[i] = (int16_t)(f->pos & 0x3fff);
        else
            dst[i] = f->value;
        f->pos++;
    }
}

static void test_identity(void)
{
    amxr_engine *e = amxr_engine_new();
    struct feed f = { .ramp = 1 };
    amxr_port *src = amxr_port_create(e, "src", 16000, 1, feed_pull, &f, 80);
    amxr_port *dst = amxr_port_create(e, "dst", 16000, 1, NULL, NULL, 80);
    int16_t out[80];

    assert(amxr_connect(e, src, dst, 0x1010) == 0);
    amxr_service(e, 80);
    assert(amxr_queued(dst) == 80);
    assert(amxr_read(dst, out, 80) == 80);
    for (int i = 0; i < 80; i++)
        assert(abs(out[i] - (int16_t)(i & 0x3fff)) <= 1);
    amxr_engine_free(e);
    puts("ok identity");
}

static void test_decimate(void)
{
    amxr_engine *e = amxr_engine_new();
    struct feed f = { .value = 1000 };
    amxr_port *src = amxr_port_create(e, "src", 16000, 1, feed_pull, &f, 160);
    amxr_port *dst = amxr_port_create(e, "dst", 8000, 1, NULL, NULL, 80);
    int16_t out[80] = {0};

    /* 1 source ch, 1 dest ch, mode 1 (down) */
    assert(amxr_connect(e, src, dst, 0x00011010) == 0);
    amxr_service(e, 80);
    assert(amxr_read(dst, out, 80) == 80);
    /* skip the FIR group delay, then the DC gain must be ~1 */
    for (int i = 30; i < 80; i++)
        assert(abs(out[i] - 1000) < 30);
    amxr_engine_free(e);
    puts("ok 2:1 decimation");
}

static void test_interpolate(void)
{
    amxr_engine *e = amxr_engine_new();
    struct feed f = { .value = 1000 };
    amxr_port *src = amxr_port_create(e, "src", 8000, 1, feed_pull, &f, 40);
    amxr_port *dst = amxr_port_create(e, "dst", 16000, 1, NULL, NULL, 80);
    int16_t out[80] = {0};

    /* mode 2 (up) */
    assert(amxr_connect(e, src, dst, 0x00021010) == 0);
    amxr_service(e, 80);
    assert(amxr_read(dst, out, 80) == 80);
    for (int i = 40; i < 80; i++)
        assert(abs(out[i] - 1000) < 30);
    amxr_engine_free(e);
    puts("ok 1:2 interpolation");
}

static void test_loss(void)
{
    amxr_engine *e = amxr_engine_new();
    struct feed f = { .value = 10000 };
    amxr_port *src = amxr_port_create(e, "src", 16000, 1, feed_pull, &f, 80);
    amxr_port *dst = amxr_port_create(e, "dst", 16000, 1, NULL, NULL, 80);
    int16_t out[80];

    assert(amxr_connect(e, src, dst, 0x1010) == 0);
    assert(amxr_set_loss(e, src, dst, 0x1010, 6) == 0);
    amxr_service(e, 80);
    amxr_read(dst, out, 80);
    /* 6 dB = x0.501 */
    for (int i = 0; i < 80; i++)
        assert(abs(out[i] - 5012) < 5);
    amxr_engine_free(e);
    puts("ok 6 dB connection loss");
}

static void test_rejects(void)
{
    amxr_engine *e = amxr_engine_new();
    struct feed f = { .value = 0 };
    amxr_port *a = amxr_port_create(e, "a", 16000, 1, feed_pull, &f, 80);
    amxr_port *b = amxr_port_create(e, "b", 16000, 1, NULL, NULL, 80);
    amxr_port *c = amxr_port_create(e, "c", 16000, 2, feed_pull, &f, 80);

    assert(amxr_connect(e, a, b, 0x1010) == 0);        /* valid */
    assert(amxr_connect(e, a, b, 0x2010) == -1);       /* src ch mismatch */
    assert(amxr_connect(e, a, c, 0x1010) == -1);       /* dst ch mismatch */
    assert(amxr_connect(e, a, b, 0x00011110) == -1);   /* idle rate + mode 1 */
    assert(amxr_connect(e, a, c, 0x2010) == -1);       /* both mismatch */
    (void)c;
    amxr_engine_free(e);
    puts("ok descriptor validation");
}

static void test_rate_map(void)
{
    assert(amxr_resampler_for(16000, 16000) == 0);
    assert(amxr_resampler_for(16000, 8000) == 5);
    assert(amxr_resampler_for(8000, 16000) == 8);
    assert(amxr_resampler_for(48000, 16000) == 4);
    assert(amxr_resampler_for(16000, 48000) == 9);
    assert(amxr_resampler_for(48000, 32000) == 6);
    assert(amxr_resampler_for(48000, 40000) == 7);
    assert(amxr_resampler_for(32000, 48000) == -1);  /* no 2:3 filter */
    assert(amxr_resampler_for(48000, 44100) == -1);
    puts("ok resampler mapping");
}

int main(void)
{
    test_identity();
    test_decimate();
    test_interpolate();
    test_loss();
    test_rejects();
    test_rate_map();
    puts("all amxr tests passed");
    return 0;
}
