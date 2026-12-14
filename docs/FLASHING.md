# Flashing the ESP32

Two ways to put the firmware on the board. The **web flasher** needs no installs and is the
easiest — use it from your friend's computer if your own USB is giving you trouble.

---

## A · From your friend's computer (web flasher, no installs)

1. On the friend's computer, open **Google Chrome** or **Microsoft Edge** and go to:

   **https://mowalid05.github.io/automotive-security-lab/**

2. Plug the ESP32 into that computer with a USB cable.
3. Click **Connect & flash CC1101 test**.
4. In the popup, pick the serial port (`CP2102` / `CH340` / `USB-SERIAL`) → **Connect** → **Install**.
   - If it won't connect: hold the **BOOT** button on the ESP32, click Connect, then release.
5. When it finishes, open **Logs & Console** in the same popup to read the output.
   - `VERSION = 0x14` → the CC1101 is wired correctly.
   - Press a 433 MHz remote near the antenna → the `RSSI` number jumps.

Firefox, Safari and phones cannot flash over USB — it must be Chrome or Edge on a computer.

---

## B · From your own computer (when your USB works)

Everything is already set up on your machine in `C:\CY\physical\flash\`. Plug in the ESP32 and run:

```powershell
powershell -ExecutionPolicy Bypass -File C:\CY\physical\flash\flash.ps1
```

That flashes the CC1101 test and opens the serial monitor automatically (115200 baud).
For the full auditor later:

```powershell
powershell -ExecutionPolicy Bypass -File C:\CY\physical\flash\flash.ps1 -Image access_auditor.bin
```

You can also use the web flasher in section A from your own computer — it works the same way.

---

## C · Build from source (developers)

```bash
cd firmware/cc1101_433_test      # or firmware/access_auditor
pio run -t upload
pio device monitor               # 115200 baud
```
