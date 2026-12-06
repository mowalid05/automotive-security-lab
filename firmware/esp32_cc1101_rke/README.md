# ESP32 + 2× CC1101 — RKE research scaffold

A skeleton for sub-GHz capture / replay / RollJam / RollBack experiments against
**your own** key fob on a shielded bench. Read [`../../docs/SAFETY.md`](../../docs/SAFETY.md) first.

## Why this hardware

- **CC1101** is a sub-GHz transceiver chip (covers 315 / 433 / 868 / 915 MHz fob bands). It is
  *not* a board — it rides on an MCU over SPI.
- **ESP32** drives it: fast enough for RF edge timing, enough RAM to buffer raw captures, and it
  handles **two** CC1101s on one SPI bus (RollJam needs two radios live at once — one jams, one records).
- Alternatives: Arduino Nano/Uno (more tutorials, slower); Flipper Zero (one built-in CC1101 — great
  for Replay demos, needs an external second CC1101 for true RollJam).

## Wiring

Shared SPI bus, each radio gets its own chip-select and GDO0:

| Signal | ESP32 GPIO |
|--------|-----------|
| SCK  | 18 |
| MISO | 19 |
| MOSI | 23 |
| Radio A (TX/jammer) CS | 5 |
| Radio A GDO0 | 2 |
| Radio B (RX) CS | 15 |
| Radio B GDO0 | 4 |
| VCC | **3.3 V** (not 5 V) |
| GND | GND |

## Toolchain & flashing ("burning")

1. Install the **Arduino IDE** (or **PlatformIO** in VS Code).
2. Add ESP32 board support (Boards Manager → "esp32").
3. Install the **ELECHOUSE_CC1101** library (Library Manager).
4. Open `esp32_cc1101_rke.ino`, select your board + COM port.
5. Click **Upload**. The firmware flashes over the same USB cable — no external programmer.
   (If upload stalls, hold the **BOOT** button as it starts.)
6. Open Serial Monitor at **115200 baud** and use the menu (`s` sniff, `r` replay, etc.).

## What is implemented vs. left as TODO

| Implemented | Left as documented TODO (authorized bench only) |
|---|---|
| SPI + CC1101 init for 2 radios | Functional jamming carrier (`doRollJam`) |
| Raw OOK edge capture via GDO0 interrupt | Rolling-code resync sequence (`doRollBack`) |
| Raw replay by bit-banging | Manufacturer-specific counter logic |
| Serial menu / state machine | |

The gaps are deliberate — see the safety doc. Validate all timing on an oscilloscope before trusting replay.
