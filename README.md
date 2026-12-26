# IR Blaster Unlocked

**[Español](README.es.md)** · English

![Home Assistant talks MQTT to an ESP32, which talks Bluetooth to the old device, which sends infrared to the TV. It can also be driven straight from a Linux PC](docs/how-it-works-en.png)

**Orphaned infrared hardware, working again.** Many universal remotes and phone accessories carry an infrared chip made by Universal Electronics (UEI). When the vendor's app disappears, the hardware
becomes a paperweight, even though the chip is fine. This project documents how to talk to that chip and gives you a bridge that puts it on MQTT and Home Assistant: no cloud, no original app.

> **This project has two halves. You probably want both.**
> 1. **This repo**: the bridge (ESP32 firmware), the chip's language and the device list.
> 2. **[ir-blaster-unlocked-homeassistant](https://github.com/techthropic/ir-blaster-unlocked-homeassistant)**: the Home Assistant integration and the remote-control card.
>
> They speak [MQTT contract 2](impl/contrato-mqtt.md). Bridge 0.1 works with integration 0.1. Using an AI assistant? Point it at [AGENTS.md](AGENTS.md).

## Is this what you are looking for?

- You have a **Gear4 UnityRemote** (also written *Gear4 Unity Remote* or *Gear 4 Unity Remote*, model PG467), the 2010 Bluetooth universal remote for iPhone, iPod touch and iPad, and **its app is no longer available**. This makes it work again without the app and without an iPhone.
- You have a phone, tablet or remote with an infrared blaster by **Universal Electronics (UEI)**, or one that uses its **QuickSet** software, and want to know how the chip is driven.
- You want to **learn and send infrared codes over MQTT** or from Home Assistant with that hardware.

It is not related to *Unity Remote*, the app of the Unity game engine.

**Two ways to use it:**

| | With an ESP32 | From a Linux PC |
|---|---|---|
| Good for | leaving it running at home | trying it, learning buttons, studying the chip |
| Driven from | Home Assistant or any MQTT client | the terminal |
| Needs | an ESP32 board and an MQTT broker | Bluetooth on the PC |
| Start at | [Install with an ESP32](#install-with-an-esp32-gear4) | [Use it from Linux](#use-it-from-linux-gear4) |

**Status: beta.** One person, one device, a few days of use. Not affiliated with, or endorsed by, Gear4, Universal Electronics, Sony or any other brand named here; the names only identify hardware.

## Devices

| Device | Status | Notes |
|---|---|---|
| **Gear4 UnityRemote PG467**, hardware 1.3.1, firmware 0.25.0 | ✅ **Tested**: sends, learns, 660 built-in codes | Bluetooth to infrared, 2010. The firmware here supports it |
| Gear4 UnityRemote, hardware x.x.2 | ❓ Needs testing | Its firmware expects another header (`BC AC 0D`) |
| Sony Xperia Tablet Z | ❓ Needs testing | UEI chip on a serial port, header `40 41 42 43` |
| LeEco Le Pro 3 | ❓ Needs testing | UEI chip that sends and learns, according to a developer who studied it; needs root |
| LG Optimus Vu II | ❓ Needs testing | UEI announced it carries their infrared microcontroller |
| Huawei Mate 9 | ❓ Needs testing | UEI announced their "infrared blaster firmware"; the chip is not named |
| LeEco Le 2 and Le Max 2 · LG G2, G3 and V20 · other Sony Xperia | ❓ Hints only | They run UEI's QuickSet software; which chip they carry is unknown |

**The firmware only drives the Gear4 today.** For anything else you get the documentation and a portable C module (`impl/esp32/main/uei.c`), and you would have to write the transport.
The televisions that obeyed were two Samsung sets; other brands' codes are listed by the chip but have not been tried.

### Tried it on another device? Tell us

**Listed or not, if it worked, [report it](https://github.com/techthropic/ir-blaster-unlocked/issues/new?template=device-report.md)** and we will add it to the table: that is how the count of resurrected devices grows. If it failed, that helps too: it
saves someone else the attempt. [similar-devices.md](similar-devices.md) explains how to recognize the chip safely and where each row comes from.

## What it does

![A Gear4 UnityRemote next to the ESP32 board that drives it](docs/gear4-esp32.jpg)

*The 2010 Gear4 UnityRemote and the ESP32 board that replaces its app.*

- Sends a key by code (`T0812`, volume up), holds it, or sends a sequence, over MQTT.
- Learns a button from another remote, stores it in the ESP32 and repeats it.
- Handles reconnection, power saving and battery level of the Gear4.
- Tells why the connection dropped: button, batteries, rest, or no notice.
- Updates over the network.

![The remote-control card in Home Assistant](https://raw.githubusercontent.com/techthropic/ir-blaster-unlocked-homeassistant/main/docs/looks-en.png)

*What you end up with: the card from the [other half](https://github.com/techthropic/ir-blaster-unlocked-homeassistant).*

## Install with an ESP32 (Gear4)

You need the Gear4, an **original ESP32** (WROOM-32, 4 MB; the S3, C3 and C6 lack classic Bluetooth), [ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32/get-started/) and an MQTT broker.
Fresh batteries matter: below 3.0 V in total the Gear4 shuts down and looks broken.

```bash
git clone https://github.com/techthropic/ir-blaster-unlocked && cd ir-blaster-unlocked/impl/esp32
# first load ESP-IDF in this terminal:  . ~/esp/esp-idf/export.sh
idf.py build && idf.py -p /dev/ttyUSB0 flash     # erases whatever the ESP32 had
cp red.env.ejemplo red.env                       # WiFi, broker and update key; never commit it
pip install pyserial && python3 configurar.py    # stores them in the board
python3 consola.py -r -s 15                      # restarts it, so they take effect; watch it connect
```

The scripts run on Linux and macOS and use `/dev/ttyUSB0`; for another port add `-p PORT`. If the port is denied on Linux, add yourself to the `dialout` group.

Pair: hold the Gear4 button about **5 seconds**, until it blinks slowly, then run `python3 consola.py -s 60 emparejar`.
⚠ **Let go at the slow blink. Around 15 seconds it erases its whole configuration.**

Try it with `python3 consola.py bateria`, and then in front of a Samsung television: `python3 consola.py "pulso 032C 06 0064"` (volume up). Continue with the
[Home Assistant half](https://github.com/techthropic/ir-blaster-unlocked-homeassistant), using `ir/gear4` as base topic. More in [impl/esp32/README.md](impl/esp32/README.md) (Spanish).

## Use it from Linux (Gear4)

No ESP32, no broker: the PC talks to the Gear4 over Bluetooth. It is a terminal tool; **the Home Assistant card needs the ESP32**. Use one at a time: turn the ESP32 off first.

```bash
sudo apt install bluez python3-dbus python3-gi     # Debian and Ubuntu
cp env.ejemplo .env                                # both Bluetooth addresses
cd exploracion
python3 gear4_ctl.py bateria                       # battery; the first run also pairs
python3 gear4_ctl.py tecla T0812 vol+              # one key press; also "mantener" (hold) and "secuencia" (sequence)
python3 gear4_ctl.py aprender my-button            # learns a button from another remote
python3 gear4_ctl.py emitir my-button              # and repeats it
```

To pair, hold the button 5 seconds, until the slow blink, and let go. Never commit `.env`. `bluetoothctl scan on` shows the Gear4's address while it blinks slowly; `bluetoothctl list` shows the PC's. Only the ESP32 does MQTT, stays connected all the time and changes the Gear4's settings.
**The session, learning and sending were used with the real device. `tecla`, `mantener`, `secuencia` and cancelling are new on Linux: they pass simulated tests but still need a try on the device.**

## Be careful with the chip

- **Never send chip orders `06`, `09` or `0C`**: they erase. **`05` and `22`** write. Nobody has a backup of what is inside. The firmware does not offer them.
- On the Gear4, avoid `05` (powers it off until you press the button), `7A` (drops the connection) and `50` (factory reset).
- Infrared gives no feedback: "accepted" means the bridge sent it, not that the television obeyed.
- Keep your broker private: whoever can publish to it can press your buttons.

## Brands: why the list is missing, and how to build yours

The chip knows **660 device codes** ([equipos-de-fabrica.tsv](equipos-de-fabrica.tsv)) but not their brand names. The brand-to-code list comes from crossing 29 public lists and manuals.
**It is not included**: several of those documents expressly forbid reproduction, and we found no equivalent list under a license compatible with this one. What we publish is our own program, which downloads the
public lists to your computer and builds the table for you. Check that your use of those documents is allowed where you live.

```bash
sudo apt install poppler-utils                   # pdftotext
python3 -I exploracion/armar_marcas.py --bajar   # downloads the lists and writes marcas.tsv
```

Some of those links may die with time: the program warns and goes on with the rest. Then, from the Home Assistant repo cloned next to this one, run `python3 actualizar_datos.py` to add the brands to the integration.
Without them everything still works: the wizard tries codes by device type. Sources and method: [marcas.md](marcas.md).

## Documents

The first three are in English and Spanish. The rest are in Spanish; the byte tables read the same in any language, and translations are welcome.

| | |
|---|---|
| [uei-ir-chip.md](uei-ir-chip.md) | **in English**: the chip's orders, replies and capture format. Useful beyond the Gear4 |
| [similar-devices.md](similar-devices.md) | **in English**: which devices may carry the same chip, and how to recognize it safely |
| [gear4-bluetooth-protocol.md](gear4-bluetooth-protocol.md) | **in English**: the Gear4's Bluetooth link, Apple's iAP1 and its own commands |
| [impl/contrato-mqtt.md](impl/contrato-mqtt.md) | what a bridge must do to work with the card |
| [preguntas-abiertas.md](preguntas-abiertas.md) | what we do not know yet |
| [exploracion/](exploracion/README.md) | the Linux client, research tools and [what did not work](exploracion/lo-que-no-funciono.md) |

## Who makes this

**Techthropic** is a documentary channel **in Spanish** about how technology shapes culture, power and daily life, and about what happens when the machines we bought stop obeying us. Bringing
back a device its maker abandoned is that story in small. If it helped you, come by:

**[YouTube](https://www.youtube.com/@Techthropic)** · [Instagram](https://www.instagram.com/techthropic) · [TikTok](https://www.tiktok.com/@techthropic) · [X](https://x.com/techthropic)

## License and credits

GPL-3.0-or-later. Built with Claude (Anthropic) as coding assistant. Thanks to Shane Francis ([lib_sony_ir](https://github.com/BuzzBumbleBee/lib_sony_ir)), whose work pointed to UEI, and to the JP1 community at
hifi-remote. The instruction table in `exploracion/xapdis.py` follows [SamL98/xap2](https://github.com/SamL98/xap2). Apps and manuals are not included, only linked.

**The Gear4's original firmware is not here either**: it belongs to its owners and we have no permission to hand it out. If you own one, `exploracion/dfu_leer.py` makes your own copy over USB, read-only, and
[firmware-inspeccion.md](exploracion/firmware-inspeccion.md) explains what we found inside. Loading it back has not been tried.
