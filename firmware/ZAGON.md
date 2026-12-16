**English** | [Slovensko](ZAGON.sl.md)

# First start-up

The procedure goes from simple to complete, so every fault can be found on its own.
You send commands to the Pico in a USB terminal (115200), e.g. `pio device monitor -d firmware/pico`, one per line.

## 1. Power without modules
- The Pico and the ESP32 are not fitted yet. Connect 5 V with a current limit (e.g. 0.3 A) to J1.
- Measure: +5V, +3.3VA (LP5907, 3.30 V), VBIAS at TP3 ≈ 97 mV.

## 2. Pico
- Load `firmware.uf2` (BOOTSEL + USB) or `pio run -d firmware/pico -t upload`.
- The terminal prints `{"ev":"hello",...}` and `{"ev":"config",...}`. The green LED on the Pico blinks briefly every second.
- `{"cmd":"status"}`: without an NTC, `ntc_c` is `null`; with the NTC, it is the room temperature.

## 3. Light and TIA range
- White LED connected, no helmet on the head yet.
- `{"cmd":"light"}` returns the photocurrent and the range. TP1 (TIA) shows 0.1–2.8 V meanwhile.
- If the photocurrent is outside 30–1000 µA, adjust RV1 (on `too_bright` lower the current, on `too_dark` raise it).
- `{"cmd":"calibrate"}` stores the reference without a helmet (needed only for the absolute light state and for helmets
  without an entered light state; the distance must be the same as with the helmet, see the Instructions tab in the
  web interface).
- Web interface, **Settings → Live sensor**: when you switch the white LED on, the value must rise (SIG_LO above VBIAS).
  If both channels drop to ~20 codes, the BPW21 is reversed (on the BPW21-O the tab is the anode, the cathode goes to pad `K`).

## 4. IR
- Oscilloscope on TP4 (1 V/A).
- `{"cmd":"config","ir_ma":100,"mod_hz":0}` and then `{"cmd":"darken"}`: TP4 shows a 0.1 V pulse, ~10–15 ms long (hardware limit).
- `{"cmd":"config","mod_hz":1000}`: a 1 kHz square wave during the capture.

## 5. Helmet
- Helmet on the head, nose foam on the inner lens, tube foam on the outer lens (so the IR LEDs shine into its sensors).
- `{"cmd":"darken"}` returns `curve` lines and `result` with `t3x`, `ts`, `d_od`.
- If the helmet darkens as soon as the white LED turns on (its sensors see the LED), the wait after switch-on
  (`settle_ms`, default 1500 ms) must be longer than the helmet's delay, otherwise the measurement reports `too_dark`.
  The live view shows how long the helmet stays dark.
- `{"cmd":"raw","from":0,"n":600}` prints the raw ADC codes of the first 1.2 ms (even = SIG_LO, odd = SIG_HI) for inspection.

## 6. ESP32 and Nextion
- Load the ESP32 over USB: `pio run -d firmware/esp32 -t upload` (the web interface is built into the firmware).
  Later, updates of the ESP32, the Pico and the display go through the web interface (Settings → Updates).
- Without a stored WiFi network it opens the access point `ADF-Tester` (password `adf-tester`); the page is at
  `http://192.168.4.1`.
- On the **Settings** tab, enter your home network. After the restart the page is at `http://adf-tester.local`.
- Nextion: first make the pages in the Editor per `firmware/README.md`, load the `.tft` from the SD card, then connect J10.
