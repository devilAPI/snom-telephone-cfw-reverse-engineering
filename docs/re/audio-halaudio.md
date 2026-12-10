# `halaudio.ko` and `/dev/halaudio`

Sources: `halaudio.ko` (proprietary, 35 functions, not stripped),
`libhalaudio.so` (unstripped, thin ioctl shims), and the built-in
`halaudio_*` character driver in the stock kernel image (kallsyms and
Ghidra). The interface drivers `halaudio_apm.ko`, `halaudio_i2s.ko`,
`halaudio_pcm.ko` are GPL v2 and are described in
[audio-apm-i2s.md](audio-apm-i2s.md).

## Role

`halaudio.ko` is the **framework**, not the hardware driver. It keeps three
lists:

- **interfaces** (a hardware block: APM, PCM, USB, ...), each with one or
  more **codecs** (channels);
- **codecs** (a mono/stereo stream endpoint), each owned by an interface;
- **clients** (one per `open()`), each holding a `cid`/`fmt` pair and a few
  gain handles.

The character device itself (`open/read/write/ioctl/release`) is built into
the kernel (`halaudio_probe` at `0xc0014124`, `halaudio_ioctl` at
`0xc0197124`, `halaudio_write` at `0xc0197624`, `halaudio_read` at
`0xc0197798`). It exports the `halAudio*` symbols that `halaudio.ko`
provides. The stock `media_daemon` and `libhalaudio.so` only use
`/dev/halaudio`, so a re-implementation only has to match the ioctl ABI.

## `/dev/halaudio` ABI

Major 233. `open()` returns a client handle (the fd is the handle).
Magic is `'A'` (0x41). Sizes below are taken from the kernel's
`_IOC_SIZE` field and from the copy-in/copy-out lengths in `halaudio_ioctl`
— several are **larger than the ioctl number suggests**, so this table is
the authoritative one.

| ioctl | value | argument |
|---|---|---|
| `HAL_IOCTL_LOCK_CODEC` | `0x00004130` | `int cid` |
| `HAL_IOCTL_UNLOCK_CODEC` | `0x00004131` | `int cid` |
| `HAL_IOCTL_GET_GAIN_INFO` | `0x80084132` | `{ int cid; int which; }` in, **0x214 bytes** out |
| `HAL_IOCTL_SET_GAIN` | `0x80084133` | `{ int cid; int which; }` in, **0x214 bytes** in |
| `HAL_IOCTL_ALTER_GAIN` | `0x80084134` | `{ int cid; int which; }` in, **0x214 bytes** in |
| `HAL_IOCTL_SET_POWER` | `0x00004135` | **scalar** power level (0/1/2), passed as the ioctl arg, not a pointer |
| `HAL_IOCTL_GET_POWER` | `0x00004136` | pointer to `int` |
| `HAL_IOCTL_READ` | `0x80084137` | `{ int cid; int fmt; }`; then `read(fd, buf, n)` |
| `HAL_IOCTL_WRITE` | `0x80084138` | `{ int cid; int fmt; }`; then `write(fd, buf, n)` |
| `HAL_IOCTL_SET_SUPERUSER` | `0x00004139` | scalar 0/1 |
| `HAL_IOCTL_SET_FREQ` | `0x8008413a` | `{ int cid; int hz; }` |
| `HAL_IOCTL_GET_FREQ` | `0x8008413b` | `{ int cid; }` in, `int` out |
| `HAL_IOCTL_SET_EQU` | `0x800c413c` | `{ int cid; int ch; void *parms; }`; **0x208 bytes** copied from `parms` |
| `HAL_IOCTL_GET_EQU` | `0x800c413d` | `{ int cid; int ch; void *parms; }`; **0x208 bytes** copied out |
| `HAL_IOCTL_GET_HARDWARE_INFO` | `0x0000413e` | pointer to **0x0c bytes** |
| `HAL_IOCTL_GET_INTERFACE_INFO` | `0x8008413f` | `{ int iface; void *out; }`; **0x30 bytes** out |
| `HAL_IOCTL_GET_CODEC_INFO` | `0x80084140` | `{ int cid; void *out; }`; **0x7c bytes** out |
| `HAL_IOCTL_ENABLE_INTERFACE` | `0x80084141` | `{ int iface; int enable; }` |
| `HAL_IOCTL_QUERY_INTERFACE` | `0x80244142` | `{ char name[32]; void *out; }`; `int` out |
| `HAL_IOCTL_QUERY_CODEC` | `0x80244143` | `{ char name[32]; void *out; }`; `int` out |

The `_IOC` encoding is the standard ARM one:
`_IOC(dir, 'A', nr, size)` = `dir<<30 | size<<16 | 'A'<<8 | nr`.

`libhalaudio.so` confirms every number; for example
`halAudioQueryCodecByName` copies 32 bytes of name into a stack struct, stores
the output pointer at `+0x20`, and calls `ioctl(fd, 0x80244143, &struct)`.

### Read/write format (`fmt`)

`halaudio_ioctl` stores the two words of Read/Write in the per-fd client
struct (`client+0x14` = cid for write, `client+0x18` = fmt for write; read
uses `+0x0c`/`+0x10`). `halaudio_write`:

| `fmt` | kernel behaviour |
|---|---|
| 1 | S16 little-endian, passed unchanged |
| 2, 3 | 8-bit companded, expanded through a lookup table |
| anything else (including 0) | treated as S16 big-endian: every 16-bit sample is byte-swapped |

This is the bug documented in `docs/sound.md`; `fmt=1` is the correct value
for LE samples. A replacement driver must preserve this quirk or the stock
`media_daemon` will send BE by default.

### Power levels

`halAudioSetPower(fd, level)`:

- `0` = off: sleep, disable every interface, then run each interface's
  power-manage op with `1` (power down);
- `1` = idle: enable interfaces, then power-manage with `1`;
- `2` = full: enable interfaces, power-manage with `0`.

A client holding level 2 keeps the APM clock/DMA/amp alive even if the
process that brought the route up dies — this is what `snd_hal` relies on.

### Superuser

`SetSuperUser(1)` increments a global counter and marks the client; only
superusers may write to a codec that has an owner. The counter is in
`.bss` (`gSuperUsers`) and is not per-client.

## Internal object model (`halaudio.ko`)

**Observed** sizes and offsets (Ghidra, params renamed):

```c
struct halaudio_interface {        /* 0xa4 bytes */
    struct halaudio_interface *next;   /* +0x00 */
    void   *sem;                       /* +0x04 */
    char    name[32];                  /* +0x08 */
    int     codec_count;               /* +0x2c */
    int     id;                        /* +0x30 */
    int     frame_period_us;           /* +0x34 */
    void   *codec_sem;                 /* +0x48 */
    u8      info[0x58];                /* +0x4c, copied from halAudioAddInterface */
    int     power;                     /* +0x40 (inferred) */
    int     enabled;                   /* +0x44 (read as "interface enabled") */
};

struct halaudio_codec {            /* 0x70 bytes */
    struct halaudio_codec *next;       /* +0x00 */
    void   *sem;                       /* +0x04 */
    char    name[32];                  /* +0x08 */
    int     index;                     /* +0x64 (channel index, passed to write) */
    int     id;                        /* +0x68 (matches the ioctl cid) */
    struct halaudio_interface *iface;  /* +0x60 */
    /* op slots at +0x54 (write) ... */
};
```

`halAudioAddInterface(desc, codec_count, name, id, frame_period_us, ...)`
requires `desc[2]`, `desc[3]`, `desc[4]` to be non-NULL (the three mandatory
operations), copies `0x58` bytes of the descriptor into the interface, then
allocates one codec per channel. Names default to `"<iface>.<n>"` unless the
interface supplies a naming callback.

**Inferred from call sites:** interface op slots used by the power path are
`iface[0x15]` (suspend), `iface[0x16]` (resume), `iface[0x17]` (shutdown),
`iface[0x18]` (power-manage); codec write is `codec[0x15]`. These are
pointer-sized fields, so the indices are `+0x54`, `+0x58`, `+0x5c`, `+0x60`
in the codec and `+0x54..0x60` in the interface — the same layout for both
objects, which is why the decompiler shows identical indices.

## What an open replacement needs

1. A char device with the ioctl table above (major 233 optional; use a
   dynamic major and a udev rule, or keep 233 for the stock app).
2. The `fmt` quirk, the per-client cid, and the superuser counter.
3. A codec registry equivalent to `halAudioAddInterface`: an interface has
   N codecs; `enable` and `set_freq` fan out to the interface driver.
4. A backend. On 6.18 this should be an in-kernel ALSA card (APM codec +
   I2S), a virtio-snd card in QEMU, or a userspace CUSE daemon for
   development.

The userspace-facing part is small enough to implement as a library
(`libsnomhal`) even before the kernel driver exists; the games can use it
directly instead of `libhalaudio.so`.

## Verified device state (stock firmware)

From `docs/sound.md`, `/proc/halaudio` on an idle D375:

```
Interfaces: APM id=0 codecs=2 frame_period=5000 enabled=1 ; PCM id=1 ... ; USB id=2 ...
Codecs:     APM CH0 cid=0 ; APM CH1 cid=1 ; PCM CH0 cid=2 ; USB cid=3
Clients:    media_daemon powerlevel=2
```

This is consistent with `halaudio_apm.ko` creating `halaudio.apm0` and
`halaudio.apm1` as two codecs on one interface with a 5 ms frame period.
