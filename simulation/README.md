# AI-Fx580VNX V8 keypad-to-screen simulation

Click a key to send its matrix event through the TCA8418 model to the ESP32-S3. The firmware decodes the event and sends a monochrome framebuffer over SPI to the virtual 2.13-inch screen. The screen shows the last pressed key. Holding or releasing a key does not trigger another refresh.

## Run it in Wokwi

1. Open this folder in VS Code with the [Wokwi extension](https://docs.wokwi.com/vscode/getting-started).
2. Build the firmware using the steps below. The repository includes the two custom chip binaries. Then run **Wokwi: Start Simulator** from the command palette.
3. Wait for `DISPLAY Ready` in the serial monitor. Click a button or use the number keys. Try **7**, **+**, **=**, **SHIFT**, and **M+**. The monitor identifies the key and its TCA event code, then reports the completed refresh.
4. Click **ON / reset** to restart the demo. Hold **Hold BUSY** while pressing a key to force a display timeout. Release it, then press a key again to confirm recovery.

The same project works with the Wokwi CLI. With a configured `WOKWI_CLI_TOKEN`, run the scenario to capture the display and serial output.

```sh
wokwi-cli lint .
wokwi-cli . --scenario tests/wokwi-scenario.yaml \
  --serial-log-file build/wokwi-serial.txt --timeout 12000
```

## Rebuild and verify

Activate ESP-IDF 5.4.2, then build from this folder.

```sh
idf.py set-target esp32s3
idf.py build
```

Set `WASI_SDK_PATH` to the extracted WASI SDK 35 directory to rebuild the custom models. The host protocol test also needs Node.js. It runs the same firmware application logic and compiled chip models against a test I/O harness, so it does not require Wokwi credentials.

```sh
scripts/build-chips.sh
scripts/test-protocol.sh
python scripts/layout.py --check
```

`keys.json` comes from the 49 matrix switches in the pinned V8 PCB. In Wokwi, **ON** uses GPIO7 to restart the demo when the button is released. **BOOT** is the separate programming switch. To compare the checked-in matrix against the upstream CAD, pass the downloaded [pinned board file](https://raw.githubusercontent.com/ThVerstappen/AI-Fx580VNX/34ed839c4199434b2c309551e688299fa98666de/Hardware/FX580_Main_EPD_LAYOUT_V8/FX580_Main_EPD_LAYOUT_V8.kicad_pcb) to `python scripts/layout.py --check --pcb path/to/board.kicad_pcb`.

The host test checks the FIFO, all 49 distinct screen labels, press and release behavior, refresh timing, overflow, stuck-BUSY recovery, and reset. The included `evidence/` captures and transcript come from that test harness. The ESP32-S3 firmware compiled with ESP-IDF 5.4.2. In Wokwi for VS Code, the serial terminal and display showed **7**, **+**, **=**, and **M+**, and **ON / reset** returned the display to `READY`. The automated Wokwi CLI scenario requires a CLI token. See [sourcing and prototype costs](sourcing-and-costs.md) for the fabrication investigation.

## Model coverage

The TCA8418 model implements the register subset used by the demo, with digital row scanning and a 10-event FIFO. The display models full-frame monochrome writes using a [Waveshare 2.13-inch V4 reference](https://github.com/waveshare/e-Paper/tree/master/Arduino/epd2in13_V4). The V8 CAD specifies a connector and signals but does not identify the production panel. Panel selection, e-paper voltage generation, battery, USB, and calculator functions are outside this simulation.
