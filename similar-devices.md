# No Gear4, but something similar?

**[Español](aparatos-parecidos.md)** · English

Few Gear4 units are left. What helps more people is what is inside: **an infrared chip by Universal Electronics (UEI) driven over a serial port**. This guide says which
devices speak something similar, how to recognize them and which part of this work can be reused.

✅ tested here · 📖 read in someone else's code or documents, not tested · ❓ deduction.

## Which part is the Gear4 and which part is the chip

| Layer | Where it is | Useful on another device? |
|---|---|---|
| Home Assistant card and integration | [ir-blaster-unlocked-homeassistant](https://github.com/techthropic/ir-blaster-unlocked-homeassistant) | yes, with any bridge that follows the contract |
| MQTT contract | `impl/contrato-mqtt.md`, and [the simulator](https://github.com/techthropic/ir-blaster-unlocked-homeassistant/tree/main/simulador) to try it without hardware | yes |
| Chip orders | [uei-ir-chip.md](uei-ir-chip.md) | yes, if the chip is from the same family; the header and the length may change |
| Codes per brand and key names | `marcas.md`, `teclas.tsv`, and `marcas.tsv`, which you build yourself | the numbers are UEI's and repeat across its products; what each chip carries does not |
| Bluetooth and Apple iAP | [gear4-bluetooth-protocol.md](gear4-bluetooth-protocol.md) | only on the Gear4, or as an example for another iPhone accessory of that time |

## The Android app that taught us the chip's language

**UEI QuickSet Services SDK**, package `com.uei.quicksetsdk`, version 1.2.41 (2016-11-16). It is UEI's own and ships on phones with infrared. The order table came from it 📖
and was then checked on the Gear4 ✅ where [uei-ir-chip.md](uei-ir-chip.md) says so.

- **It has not been used with the Gear4**: it drives chips wired inside the phone, not over Bluetooth. What matches is the language.
- It is on APKPure. SHA-256 `a54cebaf1a34c3f7799a648529879aecf89e7397a16625626783b08c3386a236`. Compare the hash before trusting your copy.
- It belongs to UEI, with its codes encrypted and a notice that forbids redistributing them: here it is linked, with the classes worth reading, and not copied.
- Where to look: [uei-ir-chip.md](uei-ir-chip.md), "Where to look inside the QuickSet app". There are variants on LG and LeEco phones, not reviewed.

## Known devices

| Device | What is known | What is missing |
|---|---|---|
| **Gear4 UnityRemote PG467** | ✅ everything in this folder. Header `UIB1`, 1-byte length | |
| **Gear4 with hardware x.x.2** | 📖 its firmware expects another header, `BC AC 0D`, and a 2-byte length | someone who has one: order `5D` returns the version |
| **Sony Xperia Tablet Z** | 📖 UEI chip on `/dev/ttyHSL2`, 19200 baud, header `40 41 42 43`; powered on by writing to `/sys/devices/platform/ir_remote_control/enable` | trying the orders its projects do not use: `02` lists keys, `01` sends by number, `11` lists what is loaded |
| **LeEco Le Pro 3** (LEX720, LEX727) | 📖 the developer who studied it says it has a separate UEI chip that sends and learns. It is driven by the `com.uei.control.Service` service, from the `com.uei.quicksetsdk.letv` package, and powered on through `/sys/remote/enable` ([source](https://github.com/johnzweng/QuickSetSDKProofOfConcept)) | root; finding the port and the header |
| **LG Optimus Vu II** | 📖 UEI announced that "Q Remote" uses its infrared microcontroller ([source](https://universalelectronicsinc.gcs-web.com/node/8741), read only in the search engine's summary) | the same |
| **Huawei Mate 9** | 📖 UEI announced that it uses its "infrared blaster firmware" and QuickSet ([source](https://www.rcrwireless.com/?p=152468)). It does not name a chip | knowing whether the chip is UEI's |
| **LeEco Le 2** (X526) and **Le Max 2** (X820) | ❓ the fix made for the Le Pro 3 worked for other users ([source](https://github.com/johnzweng/XposedLePro3Infrared)) | the same as on the Le Pro 3 |
| **LG G2, G3 and V20** | ❓ forum reports say their infrared goes through a UEI service; on the V20, `com.uei.lg.quicksetsdk.irblaster` | knowing which chip they carry |
| **Other LG Optimus and Sony Xperia with infrared** | ❓ UEI says they use QuickSet, without naming models or a chip | everything |

"Uses QuickSet" **does not prove** that the chip is from this family: QuickSet is also just software and a code database. UEI's app knows several families; the newer ones use another language, with XOR 📖.

**Searched without finding a link to UEI** (2026-12-26, short search): Griffin Beacon, VooMote, Logitech Harmony Link and L5 Remote. That does not mean there is none.

**Did you try one, from this list or not?** [Report it](https://github.com/techthropic/ir-blaster-unlocked/issues/new?template=device-report.md), whether it worked or not: those that work move to the tested table.

Free projects for the Tablet Z, by Shane Francis (2013): [lib_sony_ir](https://github.com/BuzzBumbleBee/lib_sony_ir), a C library, LGPL 3 according to its text, and
[SonyOpenIR](https://github.com/BuzzBumbleBee/android_packages_apps_SonyOpenIR), the app that uses it. How to learn (`12`) and send again (`10`) came from there 📖, and it worked ✅.
What was added here is useful to them: the order table, the statuses and the format of a capture.

## Does my device have a chip from this family?

1. **Signs on the outside**: universal remotes, phone accessories or speakers with a list of 4-digit "codes" per brand. If Samsung is `0812` or `2051`, and Sony `0000`,
   the numbering is UEI's. That does not guarantee the chip speaks over a serial port.
2. **Signs on the inside**: the text `UIB1`, `QuickSet` or `UEI` in its firmware or its app.
3. **Ask for the version**, which writes nothing: a `00` to wake it up, 20 ms, and order `0B`. With header `UIB1` the bytes are `55 49 42 31 01 0B`; with `40 41 42 43`,
   `40 41 42 43 00 01 0B` ❓. It replies length, status `00` and two 4-character texts. Measure the port's voltage first: 5 V can damage a 3.3 V chip.
4. **Then `11` and `02`**, which do not write either: what is loaded, and the keys of a device.

⚠ **Do not send `06`, `09`, `0C`, `05` or `22`** while exploring: they erase or write. We do not know whether `09` reaches the factory library, and nobody has a copy.

## How to add another device

1. Copy the chip part and change the header and the length. In the firmware, the chip module (`impl/esp32/main/uei.c`) knows nothing about the Gear4.
2. Write whatever does the transport: serial port, Bluetooth or something else.
3. Follow `impl/contrato-mqtt.md` and announce in `capacidades` only what you tested. The card adapts.
4. Document it like here: what you tested, what you read and what did not work.
