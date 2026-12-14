# Automotive Security Lab

Educational proof-of-concept scaffold for a **Cyber-Physical Systems Security** university project.
It demonstrates the two attack surfaces studied in modern vehicle security research:

| Side | Folder | What it shows |
|------|--------|---------------|
| **CAN bus ("how to take it")** | [`can/`](can/) | The *trust problem*: an ECU that accepts a frame purely because it has the expected arbitration ID, so a rogue node can impersonate a legitimate sender (CAN injection). Runs entirely on a **virtual CAN** bus — no vehicle required. |
| **RKE / sub-GHz radio ("how to get in")** | [`firmware/esp32_cc1101_rke/`](firmware/esp32_cc1101_rke/) | A CC1101-based scaffold for capture / replay experiments against **your own** key fob on a bench. Attack-critical logic is left as documented `TODO`s. |
| **Access Auditor (defensive assessment)** | [`firmware/access_auditor/`](firmware/access_auditor/) | An ESP32 tool that *classifies* the access controls around you — tells a fixed-code RF remote from a rolling-code one, and reads NFC/RFID card families and their risk — so you can measure exposure without attacking anything. |

This project was inspired by the 2023 Toyota RAV4 CAN-injection theft analysis by Dr. Ken Tindell and Ian Tabor
(<https://kentindell.github.io/2023/04/03/can-injection/>).

> [!WARNING]
> **Read [`docs/SAFETY.md`](docs/SAFETY.md) before touching any radio or real vehicle.**
> This is a teaching scaffold, not a weapon. The CAN side is safe to run on virtual CAN today.
> The radio side deliberately leaves the attack-critical logic as documented `TODO`s. RF jamming
> is illegal to transmit in most jurisdictions — the radio work is for a **shielded bench with your
> own fob and a dummy receiver only**, with authorization.

---

## Quick start — CAN side (no hardware needed)

On Linux (or WSL2) with the kernel `vcan` module available:

```bash
cd can
python -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt
sudo ./setup_vcan.sh            # brings up vcan0

# terminal 1: a mock ECU that trusts frame ID 0x3A1
python mock_ecu.py

# terminal 2: watch the bus
python can_sniffer.py

# terminal 3: inject a spoofed frame with the ECU's trusted ID
python can_injector.py --id 0x3A1 --data DEADBEEF
```

The mock ECU will act on the injected frame even though it did not come from the authorized
process — that is the whole point of the demonstration.

### Real CAN hardware (later)

For a real bench, use a **raw SocketCAN interface** (e.g. CANable 2.0, or ESP32/Arduino + MCP2515).
A plain **ELM327 OBD-II dongle cannot inject arbitrary frames** and will not work for this PoC.
Bring the interface up as `can0` and pass `--channel can0` to the scripts.

## Quick start — Access Auditor (the main hardware tool)

Target board: **ESP32 DEVKIT v1 (30-pin)** plus a 2.8" SPI TFT touch display and 3.3 V modules
(CC1101, NRF24, PN532). The full hookup — a wire-colour convention, the power chain, a per-bus pin
map, and a pre-power safety checklist — is in **[`docs/wiring_guide.html`](docs/wiring_guide.html)**
(open it in a browser).

**No-install flashing:** open **<https://mowalid05.github.io/automotive-security-lab/>** in Chrome or
Edge, plug in the ESP32, and click a button — it flashes over USB with nothing to install. Full steps
(and how to flash from your own computer) are in [`docs/FLASHING.md`](docs/FLASHING.md).

Or build / flash with [PlatformIO](https://platformio.org/):

```bash
cd firmware/access_auditor
pio run -t upload        # build + flash over USB
pio device monitor       # watch the self-test (115200 baud)
```

### Verify a single CC1101 first

Before wiring the whole board, confirm one CC1101 is talking to the ESP32:

```bash
cd firmware/cc1101_433_test
pio run -t upload && pio device monitor
```

`VERSION = 0x14` in the monitor means the radio is wired correctly; press a 433 MHz remote near the
antenna and the printed RSSI should jump.

## Quick start — RF scaffold

See [`firmware/esp32_cc1101_rke/README.md`](firmware/esp32_cc1101_rke/README.md) for the original
CC1101 scaffold, the Arduino/PlatformIO toolchain, and how to flash ("burn") it over USB.

---

## Repository layout

```
.
├── can/
│   ├── setup_vcan.sh        # create a virtual CAN interface
│   ├── requirements.txt
│   ├── can_sniffer.py       # candump-style logger
│   ├── can_injector.py      # craft + send / spoof frames
│   └── mock_ecu.py          # a vulnerable ECU that trusts an ID
├── firmware/
│   ├── access_auditor/      # main tool: RF + NFC access-control classifier (PlatformIO)
│   ├── cc1101_433_test/     # single-CC1101 bring-up / wiring check
│   └── esp32_cc1101_rke/    # original CC1101 scaffold (skeleton, TODOs)
└── docs/
    ├── wiring_guide.html    # full hookup: colours, power chain, pin map, safety checklist
    └── SAFETY.md            # legal + safety ground rules — read first
```

## License

MIT — see [`LICENSE`](LICENSE). Educational use. You are responsible for complying with the law.
