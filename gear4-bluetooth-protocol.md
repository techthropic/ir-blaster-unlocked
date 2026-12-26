# Gear4 UnityRemote: Bluetooth protocol

**[Español](protocolo.md)** · English

**What prevails:** the live device, then the code. Checked against the device on 2026-12-25. ✅ tested on the device · 📖 read in the firmware, not tested.

How it was obtained: SDP and the iAP handshake live from Linux (`exploracion/iap_saludo.py`). The original app could not be found: the commands come from the firmware, and those of the IR chip from an app by its maker.

## Transport

Classic Bluetooth (3.0, CSR chip), not BLE. It announces itself as `UnityRemote`. A single SDP service: `Wireless iAP`, UUID
`00000000-deca-fade-deca-deafdecacaff`, RFCOMM channel 1. It pairs without a code. According to the manual: up to 8 paired
hosts, one connected at a time, and it reconnects by itself to the last one.

**Once paired, it is the one that calls**: it looks on the host for the iPhone's service, UUID `00000000-deca-fade-deca-deafdecacafe`, and connects. The PC has
to publish that service and keep the key (`Bonded: yes`). **It can also be called** on its channel 1, but only while it is available (below).

## Connection, power saving and battery

Firmware states (variable `0x404`, changed at `01644`). Verified on 2026-12-25 except where it says 📖 (read).

| State | What it does |
|---|---|
| 2 | off: radio silent. Sleeps after 30 s 📖. **Only the button wakes it** (or the `61` schedule 📖) |
| 3 | pairing, 300 s (`51`) 📖 |
| 4 | **available: it accepts being called**. 20 s after each failed attempt 📖; 10 min after `07` 📖 |
| 5 | pause between attempts: does not answer |
| 6 | calling the last host |
| 7 / 8 | connected / with a data session |

- **Reconnection cycle**: it calls; if that fails it waits, and each wait is 1 s longer up to 19; then 22, 23, 26, 27… up to 39, and back to 18 (`5F`, `0095c`) 📖. ⚠ 40 is not a cap: it only wraps around if the count
  lands exactly on it. With 41 it skips it and the wait keeps growing. It restarts when
  a session opens. With the factory settings it turns off after 2 h without a connection (`55`) 📖; on this unit, 18 h (`FD 20`) since 2026-12-25.
- ⚠ **A paired PC that does not publish the service makes it waste its attempts**: the PC answers the call, the Gear4 does not find the service, hangs up and
  lengthens the pause. That was the "slow reconnection"; listening more often on the PC did not help.
- **What works: publishing the service and calling it at the same time** (`iap_saludo.py --ambos`). If the two calls cross, the link drops: try again.
- **Rest (`07`)**: it hangs up, does not call and stays available (tested at 200 s; the firmware says 10 min and then back to the cycle 📖).
- **With the connection open the link goes to sleep by itself** (sniff: 12.5, 25, 40 and 70 ms) and wakes up when something is sent. With batteries at 2.6 V it went
  silent, which was avoided with `hcitool lp MAC RSWITCH`; with good batteries it is not needed (tested with 28 s of silence).

**Battery**: `5E` returns the voltage of the three batteries in tenths (`28` = 40 = 4.0 V, `1A` = 2.6 V). The `A1` notice carries the same value, and only
arrives when it is low. Thresholds (`00401`) 📖: 3.6 V, 3.3 V and **3.0 V, where it turns off**. This matches the drops at 2.6 V.

## Session

Apple's iAP1. Frame: `[FF] 55 | length | lingo | command | transaction id (2) | data | checksum`; the checksum makes
the sum from `length` equal 0 modulo 256. The Gear4 leaves out the initial `FF`. It speaks first, as soon as the channel opens:

| Step | The Gear4 sends (lingo 0) | Reply to it |
|---|---|---|
| 1 | `38` StartIDPS | `02` ACK, status 0 |
| 2 | `39` SetFIDTokenValues (identification) | `3A` acknowledging each token |
| 3 | `3B` EndIDPS, status 0 | `3C` IDPSStatus 0 |
| 4 | `15` accessory certificate, 8 sections, after asking for it with `14` | `02` ACK per section; `16` status 0 at the end |
| 5 | `18` signature (128 bytes), 0.36 s after the `17` challenge (20 bytes + `01`) | `19` status 0 |
| 6 | `41` status 0, after `3F` (session 1, protocol 1) | nothing: the session stays open |
| 7 | `42` session data | `02` ACK; ours goes in `43`, and it acknowledges with `41` |

⚠ **Authentication cannot be skipped.** Without the `19` it never reaches its state `0x74`: it accepts opening the session, but does not answer data.
There is no need to validate the certificate or the signature, only to accept them. **`16`, `17` and `19` repeat the transaction id of the `14`**; with a
new one it drops them silently (filter at `0671c`).

Identification received: name `UnityRemote`, manufacturer `Gear4`, model `PG467`, firmware `0.25.0`
(`00.19.00` hex), hardware `1.3.1`, app protocol **`com.gear4.unityremote`** (index 1), app prefix
`BE8VB59LH6`, serial number (omitted).

## Gear4 messages and commands

**Verified against the device (2026-12-25): the frame, its XOR, the reply, `01`, `02`, `07`, `5D`, `5E`, reading the settings and the `A0` and `A1` notices**, inside the iAP session
`com.gear4.unityremote`. ⚠ **Everything else comes from reading `vm.app` (firmware 0.25.0) and is untested.** Addresses: words inside
the code, as in `exploracion/xapdis.py`.

Frame in both directions: `AA 55 | LEN | CMD | data | XOR`. `LEN` counts CMD + data + XOR (total - 3). The XOR covers from `LEN`
to the last data byte, without `AA 55` (`01225`). Dispatcher: `01235`, table at constant `0x74EE`.

Reply: `AA 55 | LEN | 20 | CMD | status | data | XOR` (`013b8`).

Statuses: 0 ok · 1 unknown command · 2 invalid parameter · 3 invalid length · 4 bad header · 5 bad XOR · 6 "received, in
progress": arrives after 250 ms if the IR chip has not answered; the final result comes in another reply · 8 timed out (both verified) · 7 busy · 9 index out of range · A could not
save · B missing value · C out of memory · D (only with `06`).

| CMD | Data | What it does | Type |
|---|---|---|---|
| 01 | IR chip frame | passes it untouched to the IR chip, waits up to 6.2 s | IR, **verified** |
| 02 | IR chip frame | the same, waits up to 31.5 s: the one for learning | IR, **verified** |
| 03 | time in ms (2, < 31,500) + frame | the same, with that wait; when it ends it sends the `00` to the chip (`0178b`): ✅ with order `01` in mode `00` and 100 ms: a tap of a single signal (2026-12-26). `04` does not stop it | IR, **verified** |
| 04 | none | cancels what was requested with `02`: sends the `00` to the chip. It is the only one accepted while the chip is busy (`01270`). It does not reply itself: the `02` does, in 0.1 s, with chip status `06` (timed out) ✅ | IR |
| 05 | none | ⚠ **turns the Gear4 off** and erases the schedule (`012b8`) 📖: only the button brings it back. This page used to say it restarted the chip: that was wrong | **do not use** |
| 06 | 1 byte | only replies status D | ? |
| 07 | none | **rest**: hangs up and stays available for 10 min without calling | **verified** |
| 50 | none | **restores the factory values** and changes state | **do not use** |
| 51 / 52 | 2 bytes | saves / reads the seconds in pairing mode (`01 2C` = 300) | settings; `52` **verified** |
| 53 / 54 | 2 bytes | saves / reads the seconds available before turning off if it was not reconnecting (`00 1E` = 30) | settings; `54` **verified** |
| 55 / 56 | 2 bytes | saves / reads the auto power-off without a connection, in seconds. ⚠ It only acts in state 5; with the last byte of `5F` at 1, whether it expires there depends on the moment 📖 (`exploracion/firmware-inspeccion.md`); with 180 s and 280 s without a connection it did not turn off, nor with 64800 s and 25 min ✅ (`1C 20` = 7200, factory value). It multiplies by 1000 unsigned (`015b9`): the maximum is `FF FF`, 18 h 12 min, and `0` would mean turning off right away 📖 | settings; **both verified** (it saves and reads back; the effect has not been seen) |
| 57 / 58 / 59 | index + 2 / index / none | saves / reads one / reads all 16 free values, 2 bytes each. `57 0F 12 34` changed only that one, and it was set back to zero ✅ | settings |
| 5A / 5B | length + text / none | saves / reads the Bluetooth name | settings |
| 5C | none | reads 2 bytes of persistent key `0x25A` | read |
| **5D** | none | **versions**: firmware (`00 19 00` = 0.25.0), hardware (`01 03 01` = 1.3.1), 8 bytes from the IR chip | read, **verified** |
| 5E | none | **battery voltage**, in tenths of a volt | read, **verified** |
| 5F / 60 | 5 bytes | saves / reads the reconnection cycle: maximum pause, threshold, step, step after the threshold, and whether it stays available between attempts (`28 12 01 02 01`) | settings; **both verified** (it saves and reads back) |
| 61 / 62 | active, hour, minute, 2 more hours | saves / reads the on and off schedule ("Auto-Connect Time" in the manual): current time and start and end hours. Off on this unit | settings; **both verified** (it saves and reads back; the effect has not been seen) |
| 63 / 64 | 0 or 1 | saves / reads whether it retries without pauses after losing the connection (`006e3`). ⚠ **Leave it at 0**: with 1 it did not reconnect to the ESP32 ✅ | settings; **both verified** |
| 7A | none | reads key `0x1BE`, up to 10 words. According to BlueZ's `csr.h` it is the UART speed (baud = value / 0.004096), not the serial number. `vm.app` does not set the speed anywhere | **do not use**: no reply, and the Gear4 dropped the connection (one try) |

Unsolicited notices, same frame: `A0` versions (when the session opens, same data as `5D`), `A1` the battery, if low, `A2` the reason for the goodbye (never seen; the bridge publishes it as `ultimo_corte` and `gear4_ctl.py` shows it) 📖 `01604`: `01` low battery, `02` turned off, `03` rest.

The 8 bytes from the IR chip are **two 4-character versions** (`017bf` copies them separately from the reply to order `0B`); on this
unit both have the same value. It is not a serial number.

### IR chip

The radio chip talks to it over UART and does not interpret the IR. Before each order it sends a `00` (wake up). There are two frame families, and **it does not
detect which one applies: the third number of the hardware version chooses it** (`00b16` reads it from the configuration, `0181e` decides):

| Hardware | Frame | Ask for the version |
|---|---|---|
| x.x.**1** (this unit, 1.3.1) | `UIB1` (`55 49 42 31`), 1-byte length, order, data | `55 49 42 31 01 0B` |
| x.x.**2** | `BC AC 0D`, 2-byte length, order, data | `BC AC 0D 00 01 0B` |

The Gear4 commands `01`/`02`/`03` carry **the complete chip frame, header included** (`016da`), and the chip's reply arrives raw, from its
length byte, inside the `20` reply (`000d2`):

    → AA 55 0E 01 | 55 49 42 31 07 | 01 00 00 08 80 00 00 | EE     send T0000, key 08
    ← AA 55 04 20 01 06 23                                          received, in progress
    ← AA 55 06 20 01 00 | 01 00 | 26                                the chip: length 1, status 0

**Orders, statuses, keys and capture format: [uei-ir-chip.md](uei-ir-chip.md).** That is UEI's protocol, shared with other devices.

- **Learning goes through `02`** (waits up to 31.5 s); through `01` it times out after 6 s. Everything else, through `01`.
- A continuous transmission does not reply: after 6 s the Gear4 reports status `8`, and the next order stops it.
- Right after the session opens the chip does not answer: wait about 4 s (seen once without a reply).
- While it waits, the Gear4 replies `7` (busy) to another order for the chip.

`vm.app` has three more frames, of the `BC AC 0D` family: `00 02 | 0A 00` (sent on an internal event), and `00 07 | 01 01 73 0B 00 00 00` and
`00 07 | 01 01 73 0E 80 00 00`, in unused branches: sending keys 3 and 6 of device `T0371`, which does not exist on this unit.

## USB

`22a2:0002`: standard Bluetooth HCI adapter (interfaces 0 and 1, `btusb`) plus DFU (interface 2). The DFU descriptor
declares upload and download, with 1023-byte transfers. Reading works; writing has not been tested. In DFU mode only one
interface remains, with the same `22a2:0002` and protocol 0, and `dfu-util` 0.11 does not recognize it: use `exploracion/dfu_leer.py`.
