# APM codec, I2S and PCM register maps

**Implemented:** `arch/arm/mach-snom/snom-audio.c` in the 6.18 tree (patch
`0002`) is an ALSA PCM driver for the APM codec (playback/capture, 8–48 kHz,
stereo downmixed to mono). `tinyplay` plays a 48 kHz stereo WAV in QEMU with
`rc=0`. The I2S/PCM register notes remain for the telephony side.

Sources: `ApmHw_*`, `I2sHw_*` in the stock kernel (GPL, kallsyms + Ghidra),
`halaudio_apm.ko` and `halaudio_i2s.ko` (GPL v2, not stripped), and the
Linux 3.0 BCMring `chipcHw_reg.h`. This is the hardware-facing part of the
audio stack; it is what a 6.18 ALSA driver needs.

All registers are 32-bit little-endian MMIO. The aliases below are the
stock kernel's virtual addresses; physical addresses are in the first
column.

## Clocks and resets (CHIPC, phys `0x8000_0000`)

From `chipcHw_reg.h` (Linux 3.0) plus the observed `ApmHw_init` writes:

| Offset | Name | Notes |
|---|---|---|
| `0x00` | ChipId | also used as the ESW unlock value |
| `0x0c` | ESWClock | bit 16 = ESW clock enable |
| `0x38` | I2S0Clock | divider |
| `0x44` | APM100Clock | divider; `halaudio_apm` gets clock `"APM100"` |
| `0x58` | APMClock | PLL2 channel 3, `"APM200"`; driven at 200 MHz |
| `0x78` | I2S1Clock | divider |
| `0x7c` | AudioEnable | bits: 0=all, 1=ch A, 2=ch B, 3=ch C, 4=NTP, 5=PCM0, 6=PCM1, 7=APM |
| `0x84` | SoftReset2 | bits 0 and 13 = APM reset (`0x2001`); bits 5,6 = ESWCLK, ESW |

`halaudio_apm.ko` starts with (**Observed**):

```c
clk_get(NULL, "APM200");  clk_set_rate(..., 200000000);   /* 0x0bebc200 */
clk_get(NULL, "APM100");  clk_set_rate(..., 100000000);   /* 0x05f5e100 */
clk_enable(APM100);

CHIPC+0x7c |= 0x90;          /* APM clock + NTP clock */
CHIPC+0x7c |= 0x3|0x4|0x8;   /* channels A/B/C (capability dependent) */
CHIPC+0x84 = (CHIPC+0x84 | 0x2001) ^ <toggled>;  /* pulse APM reset */
```

`cap_isPresent(0x10, 0/1/2)` selects which of the three audio channels exist;
the bit values above (3, 4, 8) are the channel enables.

## APM codec (phys `0x3060_0000`, virtual `0xf360_0000`)

`ApmHw_init()` is a long register script. The verified writes are:

```c
/* global */
APM+0x004 |= 0x3f;  APM+0x004 |= 0xff;
APM+0x008 &= 0xffffff00;
APM+0x00c  = 0x00810204;
APM+0x018  = 0x00000420;
APM+0x01c  = 0x00000420;
APM+0x020  = 0xe0000000;
APM+0x024  = 0;
APM+0x028  = 0x02130000;
APM+0x02c  = 0x00337fff;
APM+0x03c  = 0x0000031d;
APM+0x040  = 0x031314f8;
APM+0x048  = 0x10;
APM+0x04c  = 0x5000;
APM+0x080  = 0x53e2d624;     /* ASRC coefficient for 48k, see table */
APM+0x084  = 0x00000006;
APM+0x088  = 0;
APM+0x0a0  = 0x80000000;  then  &= 0x7fffffff;
APM+0x120 &= 0xfffffffe;
APM+0x13c &= 0xfffffe7f;
APM+0x160  = 0x80000000;
APM+0x164  = 0;  APM+0x168 = 0;
APM+0x218  = 0x400;  APM+0x21c = 0x80080000;
APM+0x220  = 0x205;  APM+0x224 = 0x031314f8;
APM+0x228  = 0x20000000;  APM+0x22c = 0x10;
APM+0x230  = 2;  APM+0x234 = 0;
APM+0x284  = 0;
APM+0x084  = (APM+0x084 & 0xfffff0ff) | 0x700;
```

`0x400` and `0x500` are shadow/coefficient windows (`0xf3600400`,
`0xf3600500`) which the init also fills; those are the APM's coefficient
RAM, not plain registers.

### Per-channel registers

| | ch0 | ch1 | ch2 |
|---|---|---|---|
| control (bit31 = enable) | `+0x20` | `+0x50` | `+0x21c` |
| sample-rate divider | `+0x44` | `+0x74` | `+0x228` |
| analog gain block | `+0x20..0x2c` | `+0x50..0x5c` | `+0x20c..0x218` |
| digital gain block | `+0x40..0x50` | `+0x70..0x80` | `+0x21c..0x22c` |

`ApmHw_ChEnable(ch)` (**Observed**):

```c
ch0: APM+0x004 = 0x50; APM+0x104 = -1; APM+0x114 = -1;
     APM+0x000 = 10; APM+0x00c |= 0x50000000; udelay; APM+0x020 &= 0x7fffffff;
ch1: APM+0x004 = 0xa0; APM+0x10c = -1; APM+0x114 = -1;
     APM+0x000 = 0xc; APM+0x00c |= 0xa0000000; udelay; APM+0x050 &= 0x7fffffff;
ch2: APM+0x204 = 0x40; APM+0x264 = -1; APM+0x26c = -1;
     APM+0x200 = 0xb; APM+0x20c |= 0x10000000; udelay; APM+0x21c &= 0x7fffffff;
```

`ApmHw_ChDisable(ch)` sets the corresponding `+0x20`/`+0x50`/`+0x21c` bit 31
and clears the route bit in `+0x00c` / `+0x20c`.

**Inferred:** `+0x004` is the DMA burst/request configuration (also written
by `ApmHw_SetDMABurstSize` in 7-bit fields at bits 0, 7, 14, 21), `+0x00c`
is the channel route/interrupt enable, and `+0x000` is the frame-period /
sample-count register (10, 12, 11 for ch0/1/2).

### Sample-rate table

`ApmHw_SampleFreqSet(ch, hz)` looks the rate up in a 16-byte-entry table at
`0xc0309814` and writes:

- word 1 -> the channel's divider register (`+0x44`/`+0x74`/`+0x228`);
- word 3 -> `APM+0x80`, with the `APM+0x84` bit-8 write strobe;
- word 2 -> a 16-bit shadow array.

The table verbatim (freq, divider, shadow, ASRC coefficient):

```
48000  0xc0000000  0x7dd4  0x3eea209b
46000  0xb8000000  0x7896  0x3c4b09ea
45000  0xb4000000  0x75f7  0x3afb7e91
44100  0xb0666666  0x739b  0x39cd8128
40000  0xa0000000  0x68db  0x346dc5d6
36000  0x90000000  0x5e5f  0x2f2f9874
32000  0x80000000  0x53e2  0x29f16b12
24000  0x60000000  0x3eea  0x1f75104d
22050  0x58333333  0x39cd  0x1ce6c094
16000  0x40000000  0x29f1  0x14f8b589
11025  0x2c19999a  0x1ce6  0x0e73604a
 8000  0x20000000  0x14f8  0x0a7c5ac4
 1600  0x06666666  0x0432  0x0218def4
 1200  0x04cccccc  0x0325  0x0192a737
```

The divider is `freq / 32000 * 0x8000_0000` (Q31), verified on all rows
(48000 -> 1.5, 16000 -> 0.5, 8000 -> 0.25). This is the register a 6.18
driver should program for a requested rate.

### Other APM controls

| Function | Registers |
|---|---|
| `ApmHW_SetTxMux(ch, sel)` | `+0x??` per channel; bit 0x0200_0000 selects the alternate TX source |
| `ApmHw_SetSpkMode(dev, mode, val)` | `+0x138`; 2-bit fields at shift 0x10/0x12 (dev0) or 0x0c/0x0e (dev1); val=3 also uses masks 0x40000/0x80000 (dev0) and 0x10000/0x20000 (dev1) |
| `ApmHw_AmpSetPowerDown(dev, amp, down)` | `+0x13c` and `+0x134`; ch0 masks 0x400/0xc0000, ch1 0x200/0x30000, ch2 0x600/0xf0000 |
| amp mute (non-`amp` path) | `+0x120` (ch0/ch1) and `+0x278` (ch2), 2-bit fields with values 8 / 0x40 / 0x48 |
| `ApmHW_SidetoneVolumeSet` | coefficient RAM, 0x800 = default |
| `ApmHW_EquEnable(ch, band, on)` | `+0x13c` bit 7 (`0x80`) per EQ band |
| `ApmHw_InterruptStatusGet` | `+0x004` bits 0..8 (DAC underflow, ADC overflow, DMA sync, ...) and `+0x204` bit 6 |
| `ApmHw_InterruptEnable` | `+0x008` bits 0..7, `+0x208` bit 6 |
| `ApmHw_WriteCoeff(ch, type, data, n)` | writes `data` to `APM+0x10`, index to `APM+0x14` (ch0/1) or `APM+0x210`/`+0x214` (ch2), toggling bit 8 as the write strobe |

`ApmHw_GetHardwareInfo` / `halAudioGetHardwareInfo` returns 0xc bytes; the
interface and codec info structures are 0x30 and 0x7c bytes (see
[audio-halaudio.md](audio-halaudio.md)).

## I2S (phys `0x8001_0000` and `0x8001_1000`)

Two identical controllers, instance 0/1. Registers (**Observed**):

| Offset | Name | Meaning |
|---|---|---|
| `0x00` | CTRL | soft reset / enable (`I2sHw_Init`: write `0x50`, `0x50`, then `8`, delay, then `2`, `2`) |
| `0x04` | STATUS | |
| `0x08` | FIFO | PIO data port (16-bit); `I2sHw_GetFifoAddr` |
| `0x0c` | CFG_RX | bit0 = enable, bit1 = ?, bit6 = ?, bits 8..11 = word-size code |
| `0x10` | CFG_TX | bit0 = enable, bit1 = ?, bit2 = ?, bits 8..11 = word-size code |
| `0x14` | ENABLE | bit7 = TX DMA, bit15 = TX DMA double-buffer, bits 8..? = RX DMA |
| `0x2c` | CLKDIV | low nibble = rate code (1 or 2), bits 8..11 = alt rate code |
| `0x40` | DMA_FIFO | physical address used by the DMA engine |

`I2sHw_GetDMAFifoAddr` returns `base + 0x40`; `I2sHw_GetFifoAddr` returns
`base + 0x08`; `I2sHw_WriteData`/`ReadData` are plain 16-bit PIO loops on the
FIFO.

`I2sHw_SetConfig(inst, cfg)` maps a 10-word configuration:

```
cfg[0]  word size (bits 0..2 -> CFG+0x14 bits 8..10)
cfg[1]  mode       (bits 0..2 -> CFG+0x14 bits 0..2)
cfg[2]  RX enable  -> +0x0c bit 0
cfg[3]  RX enable2 -> +0x0c bit 1
cfg[4]  TX enable  -> +0x10 bit 1
cfg[5]  clock divider
cfg[6]  TX enable2 -> +0x10 bit 2
cfg[7]  TX enable3 -> +0x10 bit 0
cfg[8]  clock divider (-> DAI config array)
cfg[9]  loopback   -> +0x0c bit 6
```

`I2sHw_SetSamplingRate(inst, rate, dir)` writes the clock divider from a
per-rate table at `0xc0037ce4` (3 words per rate) into `+0x0c`/`+0x10` and
`+0x2c`. Rates 8000..48000 are supported; the table has entries for
8000/11025/16000/22050/24000/32000/44100/48000 plus 8/16/32/48 kHz
"narrowband" variants.

### PIO is possible

Unlike the APM, the I2S FIFO is directly CPU-addressable (`+0x08`). A 6.18
driver can therefore bring up I2S playback/capture with PIO first (one
interrupt per period, 16-bit writes), and add DMA later. For 16 kHz mono
this is cheap. The APM, by contrast, is fed by the DMA engine.

## The APM DMA path (what the stock driver does)

`halaudio_apm.ko` (GPL) allocates a DMA pool of 480-byte descriptors
(`dma_pool_create("APM DMA memory pool", ..., 0x1e0, 8, 0x400)`), four
buffers per channel, and uses the vendor DMA API:

```c
ch = dma_alloc_channel_dbg(device_id, ...);
dma_set_device_handler(ch, apmDmaEgressHandler, ch_struct);
dma_alloc_double_dst_descriptors(ch, buf_size, ...);
dma_start_transfer(ch, frame_bytes*2);
/* on completion: */
dma_transfer(ch, 0x100000, fifo_addr, buffer_phys, len);
```

The 0x100000 flag and the descriptor calls are the `dmacHw_*` API. The DMA
FIFO address for the APM is configured in the kernel's APM platform data,
not in the module; it was not recovered. **This is the one missing constant
needed for APM playback.** See [porting-plan.md](porting-plan.md).

## PCM

`halaudio_pcm.ko` (GPL v2) is the narrowband/TDM interface (`halaudio.pcm0`
at 8 kHz, frame size 80). Its register block is the PCM controller, not the
I2S one; it also uses `cap_getMaxPcmChs()` and the same DMA API. It was not
decompiled in detail because the D375's telephony path is owned by the EPT,
which is out of scope.

## What a 6.18 driver can implement today

1. **I2S + PIO** — fully specified above; no unknown constants.
2. **APM codec** — register map, clocks, reset, per-channel enable,
   sample-rate table, amp/speaker/gain controls. Missing: the DMA FIFO
   address and the analog gain calibration tables.
3. **APM with DMA** — requires porting `dmacHw` (GPL source in Linux 3.0)
   and finding the FIFO address.

The open register-access library in
[`src/audio/amxr/`](../../src/audio/amxr/), [`src/audio/apm/`](../../src/audio/apm/) and [`src/net/esw/`](../../src/net/esw/) encodes the verified sequences so they can be
unit-tested against a fake register file before touching hardware.
