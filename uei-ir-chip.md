# UEI (Universal Electronics) infrared chip: serial protocol

**[Español](chip-uei.md)** · English

The IR chip inside the Gear4 UnityRemote speaks UEI's "QuickSet" protocol. It is documented on its own because it is useful for other devices with chips from the same company.
Verified on 2026-12-25 on a PG467 (hardware 1.3.1), through its Bluetooth link: the UART itself was never probed.

**How sure is each fact.** ✅ tested on the device · 📖 read in someone else's code (sources below), not tested here · ❓ deduction.

## Frame

`header | length | order | data`, with no checksum. The length counts order + data. A `00` goes before each order: it wakes the chip up and also stops a
continuous transmission (the Gear4 firmware sends it by itself).

| Header | Length | Where |
|---|---|---|
| `55 49 42 31` (`UIB1`) | 1 byte | ✅ Gear4 with hardware x.x.1 |
| `BC AC 0D` | 2 bytes | 📖 Gear4 with hardware x.x.2 (`vm.app`) |
| `40 41 42 43` | 2 bytes | 📖 QuickSet app over a serial port; Sony Xperia Tablet Z (the header is sent separately, with a pause) |
| `4A 53 50 56` | 2 bytes | 📖 QuickSet app, third attempt when asking for the version |
| `4D 69 6E 69` (`Mini`) | 2 bytes | 📖 QuickSet app, initial value |

UART at 19200 baud in the app and on the Tablet Z 📖; not measured on the Gear4. The app waits 20 ms after the `00`.

Reply: `length (1) | status | data`. The length counts status + data.

## Orders

| Order | Data | What it does | |
|---|---|---|---|
| `01` | device (2), key, mode, `00 00` | send a key. Mode `80`: one burst of several frames (a TV goes up 3 volume steps), replies when done. Mode `00`: sends without stopping until a `00`, and then replies status `0` | ✅ |
| `02` | device (2) | lists the device's keys, 1 byte each | ✅ |
| `03` | device (2) | returns 2 bytes of unknown meaning: `03 2C` with `0000`; `03 2A` with `0001` and `0173`, which do not exist | ✅ ❓ |
| `04` | device (2) | returns 2 bytes of unknown meaning | 📖 |
| `05` | memory (2) | learn into one of the chip's memories. **Writes**. Not tested: there is no way to know beforehand which memory is free (below) | 📖 ❓ |
| `06` | memory (2) | ⚠ erases a learned memory | 📖 ❓ |
| `09` | `01` / `02` / `03` | ⚠ **erases** everything / what was learned / what was loaded and learned | 📖 |
| `0A` | 1 byte | returns 2 bytes of unknown meaning | 📖 |
| `0B` | none | version: two 4-character texts | ✅ |
| `0C` | device (2) | ⚠ erases a loaded device | 📖 |
| `10` | memory (2), mode, data | send the data of a capture (below) | ✅ |
| `11` | none | lists the devices loaded with `22` (not the factory ones): count and 2 bytes per device | ✅ (empty) |
| `12` | memory (2) | learn and return the data: waits for a button press on a remote | ✅ |
| `22` | device (2), data | load the codes of a device. **Writes** | 📖 |

The app does not use `03`, `04`, `05`, `06`, `0A`, `10` or `12`: they are in the class but nothing calls them, so their names come from their shape and from
`lib_sony_ir`. **`12` was first taken for a read, and it is not one.** Whether it also writes the memory it names is unknown.

**Sending from a memory does not work on the Gear4** ✅ (2026-12-25): `10 | memory | 80`, the app's form without data, replies status `7` (invalid format) for `0001`, which is
the one named when learning, and for `0000`, `0002`, `0003`, `0010`, `0020` and `00FF`. It does not tell empty from used. ❓ The Gear4 cuts the chip's power
after 20 s without use, so it was repeated 1 s after learning "mute" with `12 00 01` (correct capture, `E0E0F00F`):
`7` again, and also after 5 s. ❓ `12` returns the data and does not leave it available in that memory; `10` may also need another form.

Status, low 4 bits 📖 (✅ `0` and `1`): `0` ok · `1` invalid device · `2` invalid type · `3` invalid key · `4` invalid FDRA · `5` out of memory ·
`6` learning timed out · `7` invalid format · `8` already loaded · `9` low voltage · `A` invalid learning memory.
Bit `80` means "locked".

## Devices and keys

Device = 4 bits of type + 12 of number, in hexadecimal: `0173` is `T0371`. 📖

| Type | Letter | Type | Letter |
|---|---|---|---|
| `0` | T, TV | `6` | Y, DVD |
| `1` | C, cable or IPTV | `7` | R and M, audio |
| `2` | N, video accessory | `8` | A, amplifier |
| `3` | S, satellite | `9` | D, CD |
| `4` | V, VCR | `A` | H, home control |

Letters A and D were corrected by comparing with public lists: 24 of the 28 `D` devices are CD players (`marcas.md`). The QuickSet app names them differently.

Numbers from 4096 up subtract 4096 and use another type: `B` TV, `C` cable, `D` accessory, `E` satellite, `5` DVD, `F` audio and CD.

## Where the codes are

✅ **The chip carries a factory library.** Among TVs 0 to 255, these answer `02`: `T0000`, `T0150`, `T0156`, `T0171`, `T0178` and `T0250`, each
with its keys. **`11` does not show it**: it only lists what was loaded later with `22`. The full list is made by `exploracion/barrer_equipos.py` and saved in
`equipos-de-fabrica.tsv`: ✅ 660 devices, after asking for all 65,536 numbers (2026-12-26). This chip lacks types `B` to `F`: for their 20,480
numbers it replies `2`, "invalid type". Type `5` exists, but is empty.

The numbers are those of UEI's universal remotes (One For All), documented by the JP1 community: `T0000` is Sony
([table](https://hifi-remote.com/sony/Sony_efctable.htm)) and `T0250`, Panasonic
([example](https://hifi-remote.com/wiki/index.php/The_WHAT_and_WHY_of_JP1)). The brand name is not in the chip: it comes from matching
the number against public lists (`marcas.md`; `marcas.tsv` is not included, and `marcas.md` explains how to build it).

✅ **Samsung: `T0812` (`032C`) and `T2051` (`0803`)**, volume + and −, obeyed by two Samsung TVs (2026-12-25, sent from the ESP32).
`E0E09E61` opens the home menu (built, 2026-12-25).

There are three places, and this is how they split the work:

| Where | What it holds | How it is used |
|---|---|---|
| Chip, factory | codes of the most common devices ❓ | `01` with the number and the key. Nothing to upload |
| Chip, loaded | devices that are not in the factory set | `22` uploads them **once** and they stay; `11` lists them; `0C` erases them |
| Phone (and internet) | the brand → numbers map, and the data of the devices to upload | the app chooses and uploads |

In the QuickSet app 📖: when a device is used it asks `11`; if it is missing, it takes its data from the collection (`QSgetCodesetBinary`) and sends it with `22`. If the chip
replies "out of memory", it erases the unused ones and retries; if it replies "already loaded", it goes on. The collection is inside the app in several files, and
it can also query a UEI server (`QSonline…`).

❓ The Gear4 app probably did the same: The Register and TidBITS mention a database of hundreds of brands inside the app, and the device in the
firmware's examples (`T0371`) is not in the chip. It could not be checked without the app.

**The uploaded data is encrypted, or looks like it**: `S2097.bin`, the only loose device in the QuickSet app (satellite 2097, 196 bytes), is
indistinguishable from random data, and so is the collection. Its license notice forbids redistributing it. **There is no need to touch it**: for a device that is not
in the chip, learn its keys or build them from open databases (below).

Key names according to the app 📖 (those `T0000` has; the full list, up to `F4`, is in `com.uei.control.core.ao`):

| | |
|---|---|
| Power | `01` Power · `02` On · `03` Off |
| Channel and volume | `04` Channel + · `05` Channel − · `06` Volume + · `07` Volume − · `08` Mute · `15` Last channel |
| Digits | `09` to `11` = 1 to 9 · `12` = 0 · `13` Enter · `14` +100 |
| Inputs | `16` Input · `17` External · `3E` to `47` Input 1 to 10 · `49` to `4C` HDMI 1 to 4 |
| Menus | `21` Menu · `23` Guide · `24` Exit · `25` Back · `26` to `29` up, down, left, right · `2A` OK · `2B` Page + · `2C` Page − · `2E` Info |
| Picture and sound | `2F` Format · `30` SAP · `31` Surround · `35` to `3D` PIP |

## Capture data

What `12` returns, after the reply's length. ✅ with a Samsung remote; the units were deduced from its known timings.

| Bytes | What it is |
|---|---|
| 1 | status |
| 2 | `00 01` (the requested memory?) |
| 1 | length of what follows |
| 2 | carrier period, in 1/8 µs |
| 1 | number of pairs |
| 4 × pairs | mark (2) and space (2), in units of 2 µs |
| 1 | number of indexes |
| rest | 4-bit indexes: the order in which the pairs are sent |

**To send it**: order `10`, data `00 01 | 90 |` and the capture without its status byte. ✅ The TV obeyed all three times.
`lib_sony_ir` uses mode `10` and sends a `00` afterwards.

Example, Samsung mute (`E0E0F00F`, 38.1 kHz, header 4514/4528 µs, bits of 576/1684 and 576/552 µs):

    00 00 01 39 00 d2 08
    00 90 ff 6f  01 20 5f a3  08 d1 08 d8  01 20 03 4a  00 90 01 e8  01 20 01 14  00 90 01 5b  00 90 00 d0
    2a 23 33 55 55 53 33 55 55 53 33 35 55 55 55 53 33 31 47 60 47 60

`exploracion/ir_uei.py` decodes it. **It also builds frames without having the remote** (`ir_uei.py --samsung E0E0E01F OUTPUT.hex`). ✅ The
TV obeyed volume + and − built this way (2026-12-25). Open databases to take codes from: Flipper-IRDB, probonopd's `irdb` and LIRC.

## Sister devices and apps

| What | Relation | Where |
|---|---|---|
| **UEI QuickSet Services SDK** 1.2.41 (2016-11-16), `com.uei.quicksetsdk` | UEI's own app, source of the order table | APKPure. SHA-256 `a54cebaf1a34c3f7799a648529879aecf89e7397a16625626783b08c3386a236`, certificate `CN=DPG, O=Universal Electronics Inc.` |
| QuickSet variants on LG and LeEco phones (`com.uei.quicksetsdk.letv`) | not downloaded. According to XDA, on LG phones it includes control of the chip | XDA thread 2860631 |
| **`lib_sony_ir`** (Shane Francis, 2013, LGPL 3) | C library for the Xperia Tablet Z, `/dev/ttyHSL2`. Its README says the chip is from UEI. The use of `12` and `10` comes from it | `github.com/BuzzBumbleBee/lib_sony_ir` |
| **`SonyOpenIR`** | Android app on top of that library, branch `cm-10.1`, commit `dc81ca7` | `github.com/BuzzBumbleBee/android_packages_apps_SonyOpenIR` |
| Tablet Z thread on XDA | project background; it has no orders | thread 2334396 |

Unresolved difference: `lib_sony_ir` calls `11` the version, while on the Gear4 and in the app it is `0B` (`11` lists devices).

### Where to look inside the QuickSet app

The code is obfuscated, but the log messages are not.

| Class | What it has |
|---|---|
| `com.uei.driver.x` | serial driver: frames, orders, statuses |
| `com.uei.driver.SerialDataComm` | serial port, 19200 by default |
| `com.uei.driver.k`, `l` and `com.uei.protocol.*` | newer family (Bluetooth LE and others): 2-byte length, order, data and XOR; orders from `50` and `80`. Not the Gear4's |
| `com.uei.protocol.q` | chips it knows: MAXQ610, 612, 613, 61C, 61H and 622, HCS08RC16/32/60 and others. ❓ The Gear4's may be one of them |
| `com.uei.control.core.p` | device encoding |
| `com.uei.control.core.ao` | key names |
| `com.uei.quickset.QSNativeLib` | native library: `QSgetCodesetBinary` returns the data of a device, probably what `22` loads |
| `assets/qs_dac*`, `p5_dac*`, `dac8` | the code collection, encrypted; the header of `dac8` says "UEI_Core_WW_database" (the `.mp3` files are not audio) |

The app and its codes belong to UEI: they are linked, not redistributed.

## Unresolved

The questions live in `preguntas-abiertas.md` (in Spanish).
