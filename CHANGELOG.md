# Changelog

Versions of the bridge. The [Home Assistant half](https://github.com/techthropic/ir-blaster-unlocked-homeassistant/blob/main/CHANGELOG.md) has its own.

## Unreleased

Documentation only; the firmware is the same as 0.1.0. The README says sooner what this is for, and the brand list has [its own page](docs/brands.md).

## 0.1.0 - 2026-12-26

First public version, beta. Speaks MQTT contract 2.

### Added

- ESP32 firmware for the Gear4 UnityRemote (PG467): send, learn, hold a key and send sequences over MQTT, with updates over the network.
- Linux client that does the same from the terminal, without an ESP32.
- 660 built-in device codes found in the chip, and a program to build your own brand list.
- In English and Spanish: the UEI chip protocol, the Gear4 Bluetooth protocol and similar devices.

### Not tested yet

- Any device other than the PG467 with hardware 1.3.1.
- On Linux, `tecla`, `mantener`, `secuencia` and cancelling: they pass simulated tests only.
- The "button" reason for a disconnection.
