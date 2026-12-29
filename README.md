# PocketBrowse

PocketBrowse is an open source, text-first web browser prototype for Flipper Zero. It uses an ESP32-S2 Wi-Fi companion over UART to fetch pages, then displays readable text on the Flipper's 128 × 64 screen.

> **Prototype status:** this is an early developer preview. It is not a full HTML/CSS/JavaScript browser. Page rendering, URL entry, TLS validation, and board-to-board wiring depend on the firmware and hardware configuration described below.

## Hardware

- Flipper Zero running firmware with the external app API used by this FAP.
- An ESP32-S2 Wi-Fi board that can run the bridge sketch and connect to the Flipper's UART. The Flipper has no built-in Wi-Fi.
- A 3.3 V UART connection with common ground. Confirm the correct pins for your particular board before wiring; do not connect 5 V UART signals.

The app defaults to the Flipper USART at 115200 baud. The bridge uses `Serial` at the same speed. Some Wi-Fi Devboard revisions reserve or remap UART pins; adjust the bridge's serial configuration to match your hardware.

## Build the Flipper app

1. Clone the official [Flipper Zero firmware](https://github.com/flipperdevices/flipperzero-firmware) and follow its build setup.
2. Copy `flipper_app/pocketbrowse` into the firmware tree's `applications_user/` directory.
3. From the firmware root, build the FAP with `./fbt fap_pocketbrowse` (Windows users can run `fbt.exe fap_pocketbrowse`).
4. Install the resulting `.fap` through the firmware's normal app deployment flow or copy it to the SD card's `apps/Tools` folder.

## Flash the ESP32 bridge

1. Open `esp32_bridge/pocketbrowse_bridge.ino` in Arduino IDE or PlatformIO.
2. Install the Espressif Arduino core for ESP32 and set the board to your ESP32-S2 model.
3. Copy `secrets.h.example` to `secrets.h` and set your Wi-Fi network name and password there. `secrets.h` is ignored by Git, so credentials stay out of commits.
4. Flash the sketch, connect UART TX/RX crossed plus ground, and reboot both devices.

## Use

Open **PocketBrowse** from the Flipper Apps menu. Press OK to enter a URL, then OK again to load it. Up/Down scroll the text and Back exits the app. The bridge accepts only `http://` URLs in this prototype; HTTPS is deliberately rejected until certificate validation is configured for the target board.

The bridge limits responses to 8 KiB and strips HTML tags with a basic text extractor. Sites that require JavaScript, complex markup, cookies, authentication, or HTTPS will not work as expected.

## Protocol

The Flipper sends one UTF-8 URL followed by `\n`. The ESP32 replies with `BEGIN <status>`, the response body as text lines, and `END`. The app displays a bounded rolling text buffer. This protocol is intentionally simple for debugging with a serial monitor.

## Safety and privacy

Requests go from the ESP32 directly to the selected site. The bridge does not upload browsing history or save credentials. HTTP traffic is unencrypted, so use it only for public test pages. Do not enter secrets or personal information.

## License

MIT. See [LICENSE](LICENSE).
