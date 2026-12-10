# `amxr.ko` — the software audio mixer/router

Sources: `amxr.ko` (proprietary, 50 functions, not stripped), the built-in
`amxr_*` character device in the stock kernel (kallsyms), `libamxr.so`
(unstripped), and `amxr_user_hook.ko`.

`amxr` ("audio mixer/router") is **pure ARM software**. It owns a graph of
*ports*; each port belongs to a driver (APM, PCM, I2S, USB) and is fed or
drained by that driver's DMA completion. Connections between ports are mixed
in the ARM core with optional resampling. The EPT DSP is not part of `amxr`.

## `/dev/amxr` ABI

Major 213, magic `'M'` (0x4d). `open()` = allocate client. All arguments are
little-endian ARM structs.

| ioctl | value | argument (bytes) |
|---|---|---|
| `AMXR_QUERY_PORT_BY_NAME` | `0x80244d30` | `{ char name[32]; void *out; }` (36 in, `int` out) |
| `AMXR_GET_PORT_INFO` | `0x80084d31` | `{ int port; void *out; }`, **0x40 bytes** out |
| `AMXR_GET_INFO` | `0x00004d32` | pointer to **0x0c bytes** |
| `AMXR_SET_CNX_LOSS` | `0x80104d33` | `{ int src; int dst; unsigned desc; unsigned loss; }` (16 bytes) |
| `AMXR_GET_CNX_LOSS` | `0x80104d34` | same shape, `loss` copied back |
| `AMXR_CONNECT` | `0x800c4d35` | `{ int src; int dst; unsigned desc; }` (12 bytes) |
| `AMXR_DISCONNECT` | `0x80084d36` | `{ int src; int dst; }` (8 bytes) |
| `AMXR_GET_CNX_LIST_BY_SRC` | `0x800c4d37` | `{ int src; void *buf; int len; }` |
| `AMXR_GET_CNX_LIST_BY_DST` | `0x800c4d38` | `{ int dst; void *buf; int len; }` |

`amxrConnect` is `_IOWR` (direction 3), not `_IOR` as an earlier note said;
`AMXR_DISCONNECT` is 8 bytes, not 12.

The **port handle** returned by `QueryPortByName` is the kernel pointer to
the port object. It is opaque but stable until the port is removed; the
stock daemon passes it back in Connect/Disconnect.

## Port object

`amxrCreatePort(name, desc, client, src_freq, dst_channels, field_a,
dst_freq, src_channels, field_b, &port)` allocates **0x74 bytes**:

```c
struct amxr_port {              /* 0x74 bytes */
    struct amxr_port *next;         /* +0x00 */
    char  name[32];                 /* +0x04 */
    int   src_freq;                 /* +0x24 */
    int   dst_channels;             /* +0x28 -- compared with desc dst ch */
    int   field_2c;                 /* +0x2c */
    int   field_30;                 /* +0x30 */
    int   dst_freq;                 /* +0x34 */
    int   src_channels;             /* +0x38 -- compared with desc src ch */
    int   field_3c;                 /* +0x3c */
    int   field_40;                 /* +0x40 */
    void *src_buf;                  /* +0x44 */
    void *dst_buf;                  /* +0x48 */
    ...
    void *client;                   /* +0x58 */
    ...
    int   port_id;                  /* +0x68 */
};
```

The exact meaning of every field was not recovered. The ones `amxrConnect`
uses are `+0x38` (source channel count), `+0x28` (destination channel
count), and `+0x34`/`+0x24` (the port's destination and source rates).

## Connection descriptor

`amxrConnect(src, dst, desc)` validates the descriptor before creating the
connection. **Observed** bit layout:

```
desc bits 12..15  source channel count (must equal src->channels)
desc bits  8..11  line/format selector (must be < source channels)
desc bits  4..7   destination channel count (must equal dst->channels)
desc bits  0..3   destination line (must be < dst channels)
desc bits 16..19  resampling direction/mode:
                    0 = no resampling
                    1 = "down" (dst rate < src rate)
                    2 = "up"   (dst rate > src rate)
                    3 = "cross" (special case)
```

`0x1010` — the descriptor `media_daemon` uses for mono→mono — decodes as
source 1 channel, dst 1 channel, lines 0/0, no resampling. That matches the
`/proc/amxr` graph.

The function refuses a connection when the source or destination port does
not exist, when the channel counts do not match, or when the requested
resampling mode is inconsistent with the two rates.

## Resampler

`amxr_check_resample_rates(src_hz, dst_hz, &id)` accepts only rates whose
ratio is one of the filter ratios below. The 14-entry table is in `.data`
(`gResampTable`, 0x118 bytes) and was dumped verbatim:

| entry | id | taps/phase | down | up | FIR data offset |
|---|---|---|---|---|---|
| 0 | 4 | 60 | 3 | 1 | `0x118` (decim3to1) |
| 1 | 9 | 32 | 1 | 3 | `0x190` (resamp1to3) |
| 2 | 5 | 46 | 2 | 1 | `0x250` (decim2to1) |
| 3 | 6 | 28 | 3 | 2 | `0x2ac` (resamp3to2) |
| 4 | 7 | 24 | 6 | 5 | `0x31c` (resamp6to5) |
| 5 | 8 | 18 | 1 | 2 | `0x40c` (resamp1to2) |
| 6 | 13 | 20 | 4 | 5 | `0x454` (resamp4to5) |
| 7 | 3 | 60 | 4 | 1 | `0x51c` (decim4to1) |
| 8 | 2 | 60 | 5 | 1 | `0x594` (decim5to1) |
| 9 | 1 | 60 | 6 | 1 | `0x60c` (decim6to1) |
| 10 | 10 | 24 | 1 | 4 | `0x684` (resamp1to4) |
| 11 | 11 | 24 | 1 | 5 | `0x744` (resamp1to5) |
| 12 | 12 | 24 | 1 | 6 | `0x834` (resamp1to6) |
| 13 | 0 | 0 | 1 | 1 | — (identity) |

The coefficients are signed 16-bit FIR taps in `.data`; `tools/re/` can dump
them. They are stored **blocked by polyphase**: phase `p` occupies
`coeff[p*taps .. (p+1)*taps)`, and each phase sums to ~32768 (Q15). The
table's `taps` column is the number of taps *per phase*, so the array length
is `taps*up` (e.g. id 9: 32 taps x 3 phases = 96 coefficients). A
connection at rate `src:dst = down:up` uses phase `(n*down) % up` and
`coeff[phase*taps + j] * x[(n*down)/up - j]`. The tables are reproduced in
[`src/audio/amxr/amxr_coeffs.h`](../../src/audio/amxr/amxr_coeffs.h) for the
open replacement.

`amxr_check_resample_rates` maps integer ratios:

```
src/dst = 2 -> id 5     src/dst = 3 -> id 4     src/dst = 4 -> id 3
src/dst = 5 -> id 2     src/dst = 6 -> id 1
dst/src = 2 -> id 8     dst/src = 3 -> id 9     dst/src = 4 -> id 10
dst/src = 5 -> id 11    dst/src = 6 -> id 12
```

The `down:up` columns are the *direction of the filter*: id 6 is 3:2
(downsample), id 7 is 6:5 (downsample), id 13 is 4:5 (upsample). The module
also maps 40 kHz -> 48 kHz to id 13 even though the rate ratio is 6:5, not
4:5; that is a genuine inconsistency in the vendor code. The open
implementation maps rates by the reduced `down:up` pair and rejects pairs
with no matching filter (including 32 kHz -> 48 kHz), which is safer than
reproducing the vendor bug.

## Mixing

The mix functions are all `void` and operate on one frame at a time:

- `amxr_straight_through_mix` — copy/add one channel when rates and channel
  counts match;
- `amxr_extract_and_deposit_mix` — pick channel `n` from a multichannel
  source and deposit into channel `m` of a multichannel destination;
- `amxr_convert_to_mono_mix` — sum N channels into one;
- `amxr_duplicate_mono_mix` — copy one channel to N;
- `amxrCVectorAdd`, `amxrCVectorMpyQ16`, `amxrCVectorMacQ16` — Q16
  vector add / multiply / multiply-accumulate.

Each connection has a **loss** value (`amxrSetCnxLoss`), looked up in the
Q16 gain map (`q16GainMap`, 0x80 bytes in `.rodata`). The loss is applied
as a Q16 multiply on every sample; it is how `media_daemon` implements the
mixer gains (e.g. the 0x1010 connection at unity).

`amxrServiceUnsyncPort(port)` is called by a driver when it has a frame for
a port that is not driven by the frame-sync path; it walks the port's
connections and mixes into the destinations.

## Ports seen on a live D375

```
halaudio.apm0 <-> ept.bind0     (16000 Hz, 1ch, fs=160)   active
halaudio.apm1 <-> ept.bind1     (16000 Hz, 1ch, fs=160)   active
halaudio.pcm0 <-> ept.bind_nb0  ( 8000 Hz, 1ch, fs=80)    active
halaudio.usb                    (no connections)
```

(`docs/sound.md`.) The two APM codecs are the analog codec channels; PCM0 is
the narrowband telephony path; the EPT ports are created by `ept_core.ko`.

## `amxr_user_hook.ko`

A stock but normally unloaded module that exposes **major 236**
(`/dev/amxruser`) and lets userspace tap an `amxr` port:

| ioctl | value | meaning |
|---|---|---|
| `AMXRUSER_BIND` | `0xc0044500` | bind a port and inject 160 bytes into it |
| `AMXRUSER_READ` | `0xc0044501` | `{ port, buf }` copy one 160-byte (5 ms) frame |
| `AMXRUSER_SYNC` | `0xc0044502` | wait for the frame sync |

This is the recommended capture path for testing a replacement mixer: bind
`amxruser.bind1`, connect `halaudio.apm1` to it with descriptor `0x1010`, and
read frames. (See `docs/sound.md` for the verified capture procedure.)

## What an open replacement needs

`amxr` is the easiest closed module to replace because it is ordinary
software. The portable implementation in
[`src/audio/amxr/`](../../src/audio/amxr/) reproduces:

- ports with name, rate, channel count and a frame callback;
- connections with the descriptor bit layout above;
- the 14-entry resampler table and the FIR coefficients (dumped from the
  module);
- Q16 mix/add/mac and the per-connection loss;
- unsynchronised-port servicing.

It is deliberately userspace (no kernel API), so it can be unit-tested on a
PC and then used by either a CUSE `/dev/amxr` daemon or a thin kernel
wrapper. The EPT side (`ept.bind*`) is not implemented.

## Unknowns

- Exact meaning of every port field (`+0x2c` ... `+0x70`).
- The `q16GainMap` index↔dB mapping (the table is dumped, the calibration is
  not).
- Whether `amxrConnect` accepts more than the four channel-count/line nibbles
  documented above (the code only reads those bits).
- Threading: the module uses `gosSem*` and interrupt-disable sections; the
  open implementation uses one mutex and documents the change.
