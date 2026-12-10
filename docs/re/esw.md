# The BCM11107 Ethernet switch (ESW)

**Implemented:** `arch/arm/mach-snom/snom-esw.c` in the 6.18 tree (patch
`0002`) is a working netdev: it sends the two-descriptor switch-tag TX chain,
receives into an LLP ring, and gets a DHCP lease in the QEMU ESW model. The
notes below are the evidence for that driver.

Sources: `bcmring_eth_sla.ko` (proprietary switch HAL, 462 symbols, not
stripped), `bcmring_esw` + `bcmring_net` built into the stock 2.6.27 kernel
(GPL, symbols recovered from kallsyms), and Linux 3.0
`arch/arm/mach-bcmring` for the chip support package definitions.

## Memory map

The stock kernel maps the 0x3000_0000 I/O block at `phys + 0xc300_0000`.
That is why the code uses the `0xf3xx_xxxx` aliases:

| Block | Physical | Kernel virtual | Notes |
|---|---|---|---|
| ESW port registers | `0x3040_0000` | `0xf340_0000` | one 8-byte record per port |
| ESW port/VLAN block | `0x3041_a000` | `0xf341_a000` | untagged VLAN, per-port config |
| ESW global block 1 | `0x3048_0000` | `0xf348_0000` | MAC/global config |
| ESW global block 2 | `0x3049_0000` | `0xf349_0000` | MAC/global config |
| ESW global/status | `0x304a_0000` | `0xf34a_0000` | link, speed, control |
| APM codec | `0x3060_0000` | `0xf360_0000` | audio (see audio-apm-i2s.md) |
| SoC DMA | `0x3000_0000` | `0xf330_0000` | used for packet and audio DMA |
| CHIPC | `0x8000_0000` | `0xf800_0000` | clocks, resets, audio enables |

`bcmring_eth_sla.ko` writes the chip ID (`CHIPC+0x00`) to a lock register
before many ESW register accesses. The decompiler shows this as
`*DAT_xxxx = _DAT_f8000000`; **Observed** that the value written is the chip
ID read from `0x8000_0000`. The exact lock register address was not resolved
(the literal-pool relocation was not followed); see *Unknowns*.

## Switch initialisation (`ethHw_Init`, `0xc0040f14`)

**Observed** sequence, in order:

```c
/* 1. take the ESW out of reset and give it a clock */
CHIPC_SOFTRESET2 (0x80000084)  bits 5,6  -> assert ESW + ESWCLK reset
CHIPC_ESWCLK     (0x8000000c) bit 16    -> enable
chipcHw_setClockFrequency(2, 100000000);       /* 100 MHz, 0x05f5e100 */

/* 2. wait for the switch PLL */
while (!(CHIPC_STATUS (0x80000000) & (1 << 23)))
        ;

/* 3. chip-specific PHY setup (ethHw_chipConfig) */
/* 4. release reset and enable the switch core */
ESW_GLOBAL1 + 0x58 |= 3;
ESW_GLOBAL1 + 0x40 |= (1 << 2) | (1 << 3);
ESW_GLOBAL1 + 0x40 &= ~(1 << 4);
```

`ethHw_switch_reset()` (in `bcmring_eth_sla.ko`) only pulses
`CHIPC_SOFTRESET2 bits 5,6`:

```c
CHIPC_SOFTRESET2 = (CHIPC_SOFTRESET2 | 0x60) ^ 0x60;
```

**Inferred:** bits 5/6 are `ESWCLK` and `ESW`; Linux 3.0's
`chipcHw_reg.h` gives `SOFT_RESET_ESWCLK = 1<<37` and `SOFT_RESET_ESW =
1<<38`, which land in the high word (`SOFTRESET2`) at bits 5 and 6 exactly.

### Clock constants

`ethHw_Init` calls `chipcHw_setClockFrequency(2, 0x05f5e100)`: channel 2 is
the ESW clock, 100 MHz. `bcmring_net_probe` also programs the PHYs' clocks
through the same CHIPC block.

## Port registers

The five physical ports are described by an 8-byte record:

```
ESW_PORT(p) = 0x30400000 + p*8
```

**Observed** bits:

| Bit | Meaning (observed) |
|---|---|
| 0 | MAC A disable (1 = disabled; cleared to enable) |
| 1 | MAC B disable (same polarity) |
| 2 | ? (never touched by the HAL) |
| 3 | ? (never touched by the HAL) |
| 5..7 | STP state (3 bits). The built-in driver writes `state<<5` for 1..5; the HAL module writes `(state+1)<<5` for 0..4. The probe puts both user ports in state 5. |

Ports 0 and 1 are the two external PHYs on the D375. Port 8 is the CPU/IMP
port and uses the global block instead. **The snom board swaps ports 0 and
1** relative to the Broadcom reference design; the module exports:

```c
int ETH_PORT_MASK_SNOM_SWAP(int port) {
    if (port > 1) return 1 << port;
    return port == 0 ? 2 : 1;     /* port 0 -> mask 2, port 1 -> mask 1 */
}
```

`bcmring_net_probe` calls `ethHw_stpStateSet(0,5)` and `(1,5)` — the
built-in driver's 1..5 encoding, so 5 is the last state (the module's 4,
usually "blocking"/disabled) — and then enables the ports through the normal
link/STP path.

## Port enable

**Observed** (`ethHw_port_enable_set`, module):

```c
/* port 0/1 */
reg = ESW_PORT(port);
if (!enable) reg |= 3; else reg &= ~3;   /* both MAC-disable bits */
/* port 8 (CPU) uses a global register (bits 6,7 / 0x80) */
```

The driver also writes the chip ID lock before touching the port record.
Note the polarity: `ethHw_port_enable_set(port, 0)` *sets* bits 0/1 (both
MACs disabled); a non-zero argument clears them.

## MII / PHY access

**Observed** (`ethHw_miiGet` / `ethHw_miiSet`, kernel `0xc00405b0` /
`0xc0040664`):

```
MII_CMD   = ESW_GLOBAL + 0x08
MII_DATA  = ESW_GLOBAL + 0x10   (write)
MII_READ  = ESW_GLOBAL + 0x18   (read, low 16 bits)
MII_OP    = ESW_GLOBAL + 0x20   (0x0d=write, 0x0e=read,
                                 0x1d=write indirect, 0x1e=read indirect)
```

Command word:

```c
cmd = (reg & 0x7f) << 1 | (phy + 0x10) << 8;    /* direct  */
cmd = (reg & 0x7f) << 1 | (phy + 0x80) << 8;    /* indirect (reg & 0x40000000) */
```

Then `MII_OP = opcode` and poll `miiAccessDone()`; timeout returns
`-EIO` (`0xfffffff7`). The PHY address is always 0 in the D375 code; the ESW
exposes the PHYs through the virtual "phy" index 0x10/0x80.

`ethHw_chipConfig` (**Observed**) walks ports 0..1 and:

- if the port is not present (`cap_isPresent(1,p) == 0`): power the PHY down;
- otherwise clear bit 8/9 of MII register 9 or 0x15 (1000BASE-T control),
  program MII reg 0x17, and write `0x2800` to MII reg 0x1c, then overwrite
  it with a chip-specific value.

## Link and speed

**Observed**:

```c
link[port]  = (ESW_GLOBAL + 0x800) & (1 << port);
speed2[port]= (ESW_GLOBAL + 0x820) >> (port*2) & 3;
             /* 0 = 10M, 1 = 100M, 2 = 1000M */
```

`ethHw_portLinkStatusChange` reads the same 0x800 register and compares with
the previous snapshot.

## VLANs

**Observed** (`bcmring_eth_sla.ko`):

```c
/* untagged VLAN for port p */
reg = 0x3041a080 + p*0x10;      /* virtual 0xf341a080 + p*0x10 */
reg = (reg & ~0xfff) | (vid & 0xfff);
```

VLAN creation/destruction is bookkeeping in the module (`vidList` at
`.bss+4`, 4096 bytes, one byte per VID). The port membership bitmap is
programmed through the `ethHw_cmd` ioctl commands (0x87..0x8f, see below),
not through a switchdev API.

## L2 table

`ethHw_l2_addr_t_init` initialises a 0x34-byte entry:

```
+0x00  u32  flags
+0x04  u8[6] MAC
+0x0a  u16  VLAN
+0x0c  u32  port mask
...
+0x30  u32
```

The entry is written through `ethHw_arlEntrySet` (kernel `0xc0040a18`),
which drives the ARL registers (`bcmring_esw` low-level, not decoded line by
line here). The HAL also exports search/iterate calls
(`ethHw_l2_search_start/next`) used by the `esw` char device.

## The `esw` character device

`bcmring_esw` registers **major 230**, name `esw`
(`esw_probe`, `0xc01918e0`). `esw_ioctl` (`0xc0191928`) forwards a command
number and an argument array to a callback installed with
`esw_cmd_register()`; `bcmring_eth_sla.ko` installs `ethHw_cmd` at load
time. Commands **Observed** in `ethHw_cmd`:

| cmd | operation |
|---|---|
| `0x80` | switch_control_get |
| `0x81` | switch_control_set |
| `0x82`/`0x83` | stat_get / stat_get32 |
| `0x84` | stat_clear |
| `0x85`/`0x86` | port_phy_set/get |
| `0x87` | vlan_init |
| `0x88`..`0x8f` | vlan create/destroy/port add/remove/get |
| ... | mirror, rate, cosq, l2, stp, cfp (full list in `ethHw_cmd`) |

This is how userspace configures the switch today. A 6.18 replacement would
either keep this char ABI (small shim) or use `switchdev`/`devlink`.

## Packet path (`bcmring_net`, built into the kernel)

**Observed** structure:

- `bcmring_net_probe` (0xc01a770c) allocates `alloc_etherdev_mq(0x270, 1)`,
  reads the MAC from the board data, calls `ethHw_Init()`, enables the MACs,
  and configures both PHYs (MII regs 0x0e, 0x18, 0x04, 0x00).
- `bcmring_net_open` (0xc01a90e0) allocates a TX kfifo and a coherent
  descriptor area, then programs the DMA controller and the ESW MAC.
- `bcmring_net_hard_start_xmit` only enqueues the skb pointer into the kfifo
  and schedules a tasklet; the tasklet does the DMA.
- The driver uses the **`dmacHw_*` CSP DMA API** (`dmacHw_initDma`,
  `dmacHw_initChannel`, `dmacHw_setDataDescriptor`,
  `dmacHw_initiateTransfer`, `dmacHw_transferCompleted`,
  `dmacHw_getInterruptStatus`), the same API whose GPL source is in Linux
  3.0 `arch/arm/mach-bcmring/csp/dmac/`.

That is the important find for the 6.18 port: **the DMA engine driver is
already GPL source** (1,934 lines in Linux 3.0). Porting `dmacHw.c` /
`dmacHw_extra.c` and the `dmacHw_reg.h` header gives both the Ethernet and
the audio drivers their DMA backend without re-writing it from disassembly.

### Register windows used by the MAC

`bcmring_net_open` resolves these literals (**Observed**):

| Alias | Physical | Use |
|---|---|---|
| `0xf3300000` | `0x30000000` | DMA controller channel registers (`+0xc8`, `+0xcc`, `+0xe0`, `+0xe8`, `+0xf0`, `+0xf4`, `+0x100`...) |
| `0xf3480000` | `0x30480000` | MAC config (`+0x38`, `+0x40`, `+0x50`, `+0x58`) |
| `0xf3490000` | `0x30490000` | MAC config |
| `0xf341a000` | `0x3041a000` | per-port VLAN / MAC records |
| `0xf3400300` | `0x30400300` | port record area |

The exact descriptor layout was not recovered; it is in the GPL-sourced
`dmacHw` code and in the net driver. See [porting-plan.md](porting-plan.md).

## Unknowns / next steps

1. The chip-ID "lock" register address (a relocation in the module literal
   pool that was not followed).
2. The full ESW MAC/DMA register semantics; recover from the GPL
   `bcmring_net` source or by decompiling `bcmring_net_open` register by
   register (the aliases above are the map).
3. The mapping of the 3-bit STP field to 802.1D states (the encoding is
   known, the semantic labels are inferred).
4. Whether the second external port is wired on all D375 variants.

## Driver status (`snom-esw.c`)

The in-tree driver implements the control path and the packet protocol
above. Current limitations, in order of importance for hardware bring-up:

1. **PHY/MDIO setup is not repeated in the driver.** It relies on the
   bootloader/default switch state, sets the IMP MAC registers and brings the
   ports up. The MII routines in this document are the basis for adding
   `phylib`/`mdiobus` support.
2. **Carrier is asserted at `ndo_open`.** A link poll (ESW global `0x800`,
   speed at `0x820`) should replace it before trusting cable state.
3. **One frame in flight per direction.** The DMA ring is one descriptor for
   RX and a per-frame transfer for TX. This is enough for DHCP/SSH/VoIP
   control traffic; the stock ring/NAPI path is the next performance step.
4. **No L2/VLAN/mirror offloads.** The `esw` character device and the
   `ethHw_cmd` command set are not exposed; the switch forwards with its
   default L2 learning.
5. **Hardware validation pending.** QEMU passes (DHCP lease, TX/RX via the
   real descriptor chain); the phone is the remaining test.
