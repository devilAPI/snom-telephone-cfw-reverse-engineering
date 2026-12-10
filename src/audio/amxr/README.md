# Open replacements for the closed audio modules

Three portable pieces replace the parts of the stack that are closed and
small enough to re-implement:

| Path | Replaces | Status |
|---|---|---|
| `src/audio/amxr/` | `amxr.ko` software mixer/router | tested on the host |
| `src/audio/apm/` | the register layer of `ApmHw_*` (GPL driver, source unavailable) | tested against a fake register file |
| `src/net/esw/` | the control layer of `bcmring_eth_sla.ko` | tested against a fake register file |

They are libraries, not kernel modules. A kernel driver (ALSA SoC for APM,
netdev for ESW) can include them unchanged; a userspace daemon can use the
mixer as-is. The alternative was guessing at register writes; these encode
what the binaries actually do (see `docs/re/`).

## `amxr`

```c
amxr_engine *e = amxr_engine_new();
amxr_port *mic = amxr_port_create(e, "halaudio.apm1", 16000, 1, pull, ctx, 80);
amxr_port *spk = amxr_port_create(e, "halaudio.apm0", 16000, 1, NULL, NULL, 80);
amxr_connect(e, mic, spk, 0x1010);      /* mono, line 0, no resampling */
amxr_set_loss(e, mic, spk, 0x1010, 6);  /* -6 dB */
amxr_service(e, 80);                    /* one 5 ms frame */
amxr_read(spk, buf, 80);
```

Supported: ports, the connection descriptor, the 14 resampler filters with
the stock coefficients, Q16 loss 0..63 dB, mix/add. Not implemented:
multichannel mix (validated, but only channel 0 is mixed) and the EPT side.

## `apm`

```c
struct snom_apm_io io = { mmio_read, mmio_write, bar };
snom_apm_init(&io);
snom_apm_set_rate(&io, 0, 16000);
snom_apm_channel_enable(&io, 0);
```

Covers the verified init script, per-channel enable/disable, the recovered
sample-rate table, TX mux, speaker mode, amp power and the interrupt
status/enable bits. Missing: the DMA FIFO address (documented in
`docs/re/audio-apm-i2s.md`) and the analog gain calibration curves.

## `esw`

```c
struct snom_esw_io io = { esw_read, esw_write, chipc_read, chipc_write, bar };
snom_esw_init(&io);
snom_esw_port_enable(&io, 0, 1);
snom_esw_stp_set(&io, 0, 3);            /* forwarding */
```

Covers switch core release, port enable, STP, link/speed decode, untagged
VLAN and MII command encoding, including the snom port swap. Packet DMA and
the MII done-bit are not implemented yet.

## Tests

```sh
tests/re.sh
```

The tests use fake register files and assert the exact writes/decodes from
the reverse-engineering notes; they also exercise the resampler on constant
DC and check the 2:1 / 1:2 paths.

## Limitations

- One mutex-free engine; not thread-safe. Call `amxr_service`/`amxr_read`
  from one thread (or lock around them).
- A source with several outgoing connections is pulled once per connection.
  The stock module services a port once and fans out; that is the next
  improvement if a graph with shared sources is used.
- Mono only in the mix path; the descriptor channel fields are validated but
  multichannel extract/deposit is not implemented.
- It never touches the kernel; a `/dev/amxr` CUSE or misc shim is still
  needed for the stock `media_daemon` to open the device.
