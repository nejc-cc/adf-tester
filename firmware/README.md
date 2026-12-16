**English** | [Slovensko](README.sl.md)

# ADF tester firmware

Two PlatformIO projects (VS Code):

| Folder | Chip | Role |
|---|---|---|
| `pico/` | RP2040 (Raspberry Pi Pico) | signal capture (ADC + DMA), IR and white LED control, TIA gain, NTC, measurement processing |
| `esp32/` | ESP32-S3-Zero | WiFi (home network, fallback access point), web interface with chart and export, Nextion display, ambient sensor, measurement storage |

The Pico does everything that is time-critical and sends the ESP32 the computed results and a reduced curve.
The ESP32 never waits for individual samples.

## Building and uploading

- **Pico**: `pio run -d firmware/pico`. The first time over USB (BOOTSEL or the command `{"cmd":"bootsel"}`): `pio run -d firmware/pico -t upload`.
- **ESP32**: `pio run -d firmware/esp32`. The first time over the module's USB-C: `pio run -d firmware/esp32 -t upload`.
  The web interface (`esp32/data/www`) is embedded in the firmware at build time (`embed_www.py`), so `uploadfs` is no longer needed.
- After that you update all three (ESP32, Pico, display) over WiFi: section [Updates over WiFi](#updates-over-wifi).

## Connections (from the schematic)

| Pico | Direction | Meaning |
|---|---|---|
| GP0 / GP1 | UART0 ↔ ESP32 GP13/GP12 | protocol (921600 baud, JSON lines) |
| GP2 | → ESP32 GP11 | READY: 1 = the Pico is idle and accepts commands |
| GP3 | ← SW1, J8, ESP32 GP10 (R20) | START, active low, internal pull-up |
| GP4 | → Q5 | IR_TRIG: 1 = IR on (PWM for modulation); hardware limit ~20 ms when held at 1 |
| GP5 | → Q4 | WLED_OFF: 1 = white LED off |
| GP12 | → U9 | GAIN_LO: 1 = Rf 2.7 kΩ, 0 = Rf 27 kΩ |
| GP13 | → RC | IR_LEVEL: PWM 100 kHz, IR current = 300 mA × duty cycle |
| GP23 | → SMPS | 1 = regulator PWM mode (less noise) |
| GP26 / ADC0 | ← | cassette NTC (R13 10k to ADC_VREF) |
| GP27 / ADC1 | ← | SIG_LO (×1) |
| GP28 / ADC2 | ← | SIG_HI (×101) |

| ESP32 | Direction | Meaning |
|---|---|---|
| GP12 / GP13 | UART1 TX/RX ↔ Pico | protocol |
| GP11 | ← Pico GP2 | READY |
| GP10 | → START (via R20) | only pulls to 0 (open-drain) |
| GP6 | → Q1 | ESP_RUN: 1 = Pico reset |
| GP4 / GP5 | I2C | J9 Qwiic: SHT45 (0x44) or TMP117 (0x48) |
| GP7 / GP8 | UART2 RX/TX | J10 Nextion |
| GP14 / GP15 / GP16 / GP17 | SPI SCK / MOSI / MISO / CS | microSD reader (wires to the module's extra pads) |

### microSD card
The reader is not on the board: wires go to the extra pads of the ESP32-S3-Zero module (GP14–GP16 at the top, GP17 at the
bottom), power to the module's 5V and GND pins (5V is after diode D5, ~4.6 V). A reader with a 3.3 V regulator (e.g. AMS1117
and 74LVC125) goes to 5V, a reader without a regulator to 3V3. GP45 is not suitable (it selects the flash voltage at boot).
- The card (FAT32) is detected at boot (SPI 10 MHz, falling back to 4 MHz). Without it, measurements go to LittleFS as before.
- Measurements made without a card are moved onto it at the next boot with a card.
- On the card the history list (`/m/index.json`) holds the latest 1000 measurements; the files of older ones stay on the card
  (`m/<id>.jsonl`, readable on a PC). When less than 4 MB is left on the card, the oldest ones on the list are deleted.
- If a measurement cannot be written (e.g. the card has been pulled out), the web interface and the display report the `save` error.
- Settings → Device shows whether the card was found and how much space is used.
- The settings in `/cfg` (current helmet, profiles) are also copied to the card (`cfg/`) every time they are saved. If they
  are missing from LittleFS (new flash layout), the ESP32 takes them from the card at boot.

### E-mail
The **By e-mail** button of a measurement: the browser makes the selected attachments (measurement PDF and CSV, helmet
report) and sends them with the subject, summary and note to `POST /api/mail` (multipart: `to` = recipient indices, `subject`,
`text`, files; at most 1.5 MB in total, held in PSRAM). The ESP32 sends them by SMTP in the background; the result comes as
`{"ev":"mail","ok","msg"}`. The sender is `from` from the settings (e.g. `ADF tester <tester@domain>`), the text ends with
"This message was sent automatically by the ADF tester" (»Sporočilo je samodejno poslal ADF tester« in Slovenian).

It reads the settings from the SD card (root folder) at boot, stores them in NVS (namespace `mail`), overwrites the file
with zeros and deletes it:

    smtp.txt                                   prejemniki.txt
    host=smtp.eu.mailgun.org                   name@company.si
    port=465                                   First Last <other@company.si>
    user=<SMTP user>
    pass=<SMTP password>
    from=ADF tester <tester@domain>

- In `smtp.txt` each line applies on its own (missing ones stay as they are); an empty value (`pass=`) clears it.
  `prejemniki.txt` ("recipients") replaces the whole list (at most 10). Lines with `#` are comments. The name may also be
  longer (`smtp*.txt`, `prejemniki*.txt`, e.g. `smtp.txt.txt` from Windows with hidden extensions); encoding UTF-8 or
  UTF-16. Settings → E-mail shows the .txt files that remained on the card after boot.
- Port 465: TLS from the start; other ports (587, 2525): STARTTLS, the tester does not log in without TLS. The server is
  verified against the root certificates in `esp32/src/mail_ca.h` (DigiCert Global Root G2 for Mailgun, DigiCert Global Root CA, ISRG Root X1).
- `GET /api/mail` returns the server, user, sender, recipient list and whether a password is set (not the password).
  Mail can only be sent to addresses on the list. The web interface has no login and NVS is not encrypted: use a separate
  SMTP user just for the tester, so that you can revoke it.
- **Settings → E-mail** shows the settings and sends a test message to the selected recipient.

### Room light
Before a measurement the tester can switch the room light off through Home Assistant (`esp32/src/roomlight.cpp`). This
applies to all commands that use the sensor (`darken`, `open`, `cycle`, `threshold`, `light`, `calibrate`), from the web,
the display, the wizard and the START button:

1. The ESP32 reads the state (`GET /api/states/<entity>`). If it is `on`, it calls `<domain>/turn_off`, waits until Home
   Assistant reports `off` (at most 4 s) and then another `wait_ms` (default 1000 ms, the light may fade out). If it is
   already `off`, it measures right away.
2. It sends the measurement to the Pico. The `meta` line of the measurement has `room_light`: `off` (switched off by the
   tester), `was_off` (it was already off) or `error` (Home Assistant did not answer or did not switch the light off; the
   measurement runs anyway, and the display and the web page report it).
3. When the sensor is free (not `busy`, READY) and there has been no new measurement for `back_s` seconds (default 5), it
   calls `<domain>/turn_on`, but only if it switched the light off itself. A failure is retried every 10 s, at most 6 times.
   If the ESP32 restarts in the meantime (OTA, error), it knows this from RTC memory and switches the light on 15 s after
   boot; after a power loss it does not.

The domain is the part of the entity name before the dot (`light`, `switch`, ...). Enter the address and the token (Home
Assistant: Profile → Security → Long-lived access tokens) on the web page under **Settings → Room light**. The ESP32 stores
them in NVS (namespace `ha`) and never returns the token to the web page; an empty token field keeps the stored one. The
page uses HTTP, so enter the token only on your home network. Instead, you can write them to the SD card; the ESP32 reads
the file at boot, overwrites it with zeros and deletes it, as with e-mail:

    ha.txt
    url=http://192.168.3.10:8123
    token=<long-lived token>
    entity=light.luc_delavnica

A `url` without `http://` gets `http://`; `https://` is verified against the root certificates from `mail_ca.h` (Let's
Encrypt, DigiCert) and the CA certificate you upload on the web page (**CA certificate**: PEM or DER file, certificate only;
NVS key `ca`). You need this if Home Assistant has a certificate from your own CA; the address must match the certificate (name or IP in the SAN). The web page also has the enable switch, the entity, `wait_ms`, `back_s` and **Check the
connection** (only reads the state of the light). `GET /api/roomlight` returns the settings, whether a token is set (not the
token), `off` (the tester switched the light off), `waiting`, the last error and the result of the check; `POST /api/roomlight`
`{"en","url","token","entity","wait_ms","back_s"}` saves (without `token` or with an empty one the stored token stays; a
wrong address or token returns 400 `{"error":"url"}` / `{"error":"token"}`), `{"ca":"<PEM>"}` sets the CA certificate (`""`
removes it; a private key returns 400 `{"error":"key"}`, an invalid certificate `{"error":"ca"}`), `{"check":true}` checks.

**START button**: when the feature is enabled, the ESP32 sends the Pico `{"cmd":"btn_ext","on":true}` (at every Pico start
and settings change, never during a measurement). On a button press the Pico then does not measure by itself but reports
`{"ev":"button","act":"darken","ext":true}`; the ESP32 answers `{"cmd":"button_ack"}` and starts the measurement once it is
dark. If the acknowledgement does not come within 1 s of the button being released (old or hung ESP32), the Pico measures
by itself as before.

## Pico ↔ ESP32 protocol

UART 921600 baud, 8N1. Each message is one line of JSON terminated by `\n`.
The same commands also work on the Pico's USB serial port (115200), which makes testing with a terminal easier.

### Commands (ESP32 → Pico)

| Command | Fields | Response |
|---|---|---|
| `ping` | – | `{"ev":"pong","fw":"..."}` |
| `status` | – | `{"ev":"status",...}` state, NTC, calibration, settings |
| `config` | see settings below, any subset | `{"ev":"config","cfg":{...}}`, saved to flash |
| `light` | – | `{"ev":"light","i_na":...,"gain":"hi"/"lo","code":...}` quick light measurement |
| `calibrate` | – | reference without a helmet: `{"ev":"calibrated","iopen_na":...}` |
| `darken` | – | darkening measurement (also the START button) |
| `open` | – | opening measurement |
| `cycle` | – | darkening and opening in every repetition (see below) |
| `threshold` | – | sensitivity threshold search |
| `abort` | – | aborts the measurement |
| `live` | `wled` (bool), `gain` (`"auto"`/`"hi"`/`"lo"`), `flash` (true = one IR flash), `stop` (true) | live sensor view: `{"ev":"live",...}` every 50 ms, see below |
| `bootsel` | – | the Pico restarts into the USB bootloader |
| `btn_ext` | `on` (bool) | the ESP32 takes over the START button (room light), not saved; no response |
| `button_ack` | – | the ESP32 will start the measurement from the button itself; no response |

### Settings (`config`)

| Field | Default | Meaning |
|---|---|---|
| `ir_ma` | 150 | IR LED current during the flash (0–300 mA) |
| `mod_hz` | 1000 | IR modulation frequency (0 = steady; steady is limited in hardware to ~15 ms) |
| `mod_duty` | 50 | duty cycle of the modulation in % |
| `reps` | 1 | number of repetitions of the darkening measurement (1–16) |
| `ets` | true | repetitions with a shifted trigger (0.5 µs resolution with 8 repetitions) |
| `cap_ms` | 120 | length of the darkening capture (up to 120 ms) |
| `rf_sw_ms` | 20 | switch to Rf 27 kΩ after this time (only if it starts at 2.7 kΩ; 0 = no switch) |
| `gain` | `"auto"` | `"auto"`, `"hi"` (27 kΩ), `"lo"` (2.7 kΩ) |
| `hold_ms` | 300 | time dark before the IR goes off in the opening measurement |
| `open_ms` | 1200 | length of the opening capture |
| `settle_ms` | 1500 | wait after the white LED turns on before measuring the light state (0–5000 ms, all measurements). The LED switching on instantly can trigger the helmet; since the LED then shines steadily, the helmet opens after its delay (0.1–1 s). |
| `btn` | `"darken"` | what the START button runs |

### Events (Pico → ESP32)

- `{"ev":"busy","what":"darken"}`, `{"ev":"progress","run":2,"of":8}`, `{"ev":"done"}`
- `{"ev":"curve","run":0,"seq":0,"last":false,"t":[...],"r":[...],"c":"LLHH..."}`: curve points,
  `t` in tenths of a µs from the trigger, `r` relative photocurrent (light state = 1), `c` channel (L = SIG_LO, H = SIG_HI).
- `{"ev":"result","type":"darken","runs":[{...}],"stats":{...}}`: measurements, see below.
- The combined measurement (`cycle`) sends, for each repetition, the darkening curve (as `darken`) and the opening curve
  with `"part":"open"` (`t` from IR off, 300 points). In the result (`"type":"cycle"`) each repetition has the darkening
  fields, `t_open_start`, `t_open50`, `t_open90`, `hold_ms` (actual time from IR on to IR off) and `r_hold_max` (highest r,
  averaged over 1 ms, while the IR holds the helmet dark). `stats` additionally has `t_open*`, `hold_ms` and `n_opened`.
  Errors `hold_open` (r_hold_max > 0.3: the helmet opened while held dark) and `no_open_some` (it did not reach 90 % within `open_ms`).
- `{"ev":"error","code":"...","msg":"..."}`: the message is in Slovenian and can go straight to the display.
- `{"ev":"button","act":"darken"}`: START button pressed (the Pico starts the `btn` measurement itself; with `btn_ext` it
  adds `"ext":true` and waits for the ESP32, see Room light). The button counts only once START has been released for at
  least 0.5 s after the Pico started. With a slowly rising supply the Pico runs before the ESP32 has its 3.3 V, and the
  protection diode of the unpowered GP10 pulls START to 0 through R20. Previously this started a measurement at every power-up.
- `{"ev":"live","ms":...,"lo":...,"hi":...,"vb":...,"range":"27k","i_na":...,"sat":false,"wled":true,"flash":true}`:
  live view. `lo`/`hi` are ADC codes (averaged over 10 ms, one period of lamp flicker), `vb` is VBIAS in codes,
  estimated from both channels (SIG_HI = VB + 101 × (SIG_LO − VB)). `i_na` is the photocurrent with no zero subtracted, so
  it includes ambient light. `flash` is in the first report after an IR flash.
- `{"ev":"live_end","why":"stop"}`: the live view has ended. `why` is `stop`, `timeout` (60 s without a `live` command),
  `measure` or the name of the command that interrupted it. At the end the white LED and the IR are off.

The live view is not a measurement: the ESP32 does not store it, the `status`, `ping` and `config` commands keep working
during it, and any other command or the START button stops it first. The web page repeats the `live` command every 20 s;
an IR flash lasts 20 ms with the current and modulation from the settings, which is less than one measurement.

## Measurement definitions

All times are from the moment the IR switches on (t = 0). `r(t)` = photocurrent / light-state photocurrent.

| Field | Meaning |
|---|---|
| `t_start` | start of darkening: r falls below 0.9 |
| `t10` | r falls below 0.1 |
| `t3x` | r falls to 3 × the dark state (end of the switch per EN 379) |
| `ts` | switching time per EN 379: ∫ r(t) dt from 0 to `t3x` |
| `r_dark` | dark state (mean of the last quarter of the capture; with modulated IR only the phases without IR, skipping 30 µs after each edge) |
| `ir_add` | IR light that gets past the helmet to the sensor, relative to the light state: in the last quarter, the difference between the phases with and without IR (with steady IR: the dark state from 2 ms to the hardware cut-off minus the tail). The analysis and the curve subtract it wherever the IR is on. |
| `d_od` | change in optical density = log10(1 / r_dark); ΔDIN = 7/3 × `d_od` |
| `din_l`, `din_d` | absolute shade number of the light and dark state (the Pico only after a calibration without a helmet; the ESP32 replaces them when a light state is entered, see Helmet and profiles) |
| `t_open_start`, `t_open50`, `t_open90` | opening measurement: r exceeds 3 × dark, 0.5 and 0.9 (from IR off) |
| `thr_ma` | lowest IR current at which the helmet still darkens |

Transitions are searched for only after the IR switches on. If the dark state is not below 0.3 (the helmet did not
darken), the repetition has no times (`null`) and does not count towards `d_od`. `n_dark` in the result says in how many
repetitions the helmet darkened. If in none, the `no_dark` error follows; if not in all, `no_dark_some`.

Before every measurement the Pico measures the zero (white LED off), then the light state, and selects the TIA range.
It measures the SIG_HI/SIG_LO ratio (nominally 101) and the range ratio (nominally 10) from the data each time,
so resistor tolerance does not affect the result.

## Nextion (NX4832K035, 480 × 320)

Hybrid: you draw the pages and buttons in Nextion Editor following this description; the ESP32 draws the chart with the `fill`, `line` and `xstr` commands.
Graphics (backgrounds, component table, palette), the brief for Claude Design and the procedure in the Editor: [`nextion/CLAUDE_DESIGN.md`](nextion/CLAUDE_DESIGN.md).
On all buttons enable **Send Component ID** for the *Touch Release* event. The ESP32 recognises components by page number
and ID, so the IDs must be exactly as given.

**Brightness and sleep** (web interface, Settings → Display): the ESP32 keeps them in NVS (`ui`: `dim`, `sleep`) and sends
the display `dim=…`, `thsp=…` (seconds without a touch, 0 = never) and `thup=1` at boot, after a .tft upload and when the
display restarts by itself (message 0x88). The display goes to sleep by itself and reports 0x86; a touch wakes it and it
should report 0x87, but on the NX4832K035 this does not arrive reliably, so during sleep the ESP32 asks `get sleep` every
second (serial traffic does not wake the display, `usup` stays 0) and counts as waking only a change (1 or no answer, then
0) or any touch. GET `/api/display` returns in `rx` the last 24 such messages from the display (86, 87, 88, 68 = touch while asleep, p1/p0/p- answers
to `get sleep`, t<page>.<id>.<event>, ?<hex> unknown), repeats with a counter `x<n>`. The display itself does not send the touch that wakes it as a press (just in case, the ESP32 ignores
touches for 800 ms after 0x87); the main page is then redrawn. The START button on the tester wakes the display with
`sleep=0`, a measurement started from the web does not.

**Display language** (web interface, Settings → Display → Display language): English (default) or Slovenian, kept in NVS
(`ui`: `lang`, 1 = English). The ESP32 sends `main.vLang.val=1|0` with the other display settings and on a change, then
opens the current page again: the page pictures switch in the HMI (`nextion/komponente.md`, "Display language"), the texts
the ESP32 writes follow the same setting. The web interface and the documents (PDF, CSV) are in English unless Slovenian is
chosen in the browser.

### Page 0 `main`

| Component | Type | ID | Meaning |
|---|---|---|---|
| `tStat` | Text | 1 | status (e.g. ready ("Pripravljen"), measuring 3/8 ("Merim 3/8"), an error) |
| `tTs` | Text | 2 | t_s (EN 379) |
| `t3x` | Text | 3 | time to 3 × dark |
| `tDin` | Text | 4 | DIN light → dark |
| `tTemp` | Text | 5 | cassette / ambient temperature |
| `bMeasure` | Button | 6 | start a measurement (selected mode) |
| `bMode` | Button | 7 | switch mode: Darkening / Opening / Threshold / Live sensor ("Zatemnitev" / "Odpiranje" / "Prag" / "Senzor v živo") |
| `bSet` | Button | 8 | to the `settings` page |
| `tMode` | Text | 9 | name of the selected mode |
| `bHist` | Button | 10 | to the `history` page |
| `pWifi`, `pPico` | Picture | 11, 12 | WiFi and Pico status (the ESP32 swaps the picture) |
| `pVerdict` | Picture | 13 | t_s verdict against the limit (hidden when there is no verdict) |
| `hGraph` | Hotspot | 14 | touching the chart: transition / full capture |
| `bWiz` | Button | 15 | New ("Nova"): wizard for a new helmet (see Wizard) |

Chart area: x 0–479, y 120–319 (leave it empty, black background).

### Page 1 `settings`

| Component | Type | ID | Meaning |
|---|---|---|---|
| `nIr` | Number | 1 | IR current in mA |
| `nHz` | Number | 2 | modulation frequency in Hz (0 = steady) |
| `nDuty` | Number | 3 | duty cycle in % |
| `nReps` | Number | 4 | number of repetitions |
| `cEts` | Dual-state button | 5 | trigger shift |
| `bSave` | Button | 6 | save and go back |
| `bCal` | Button | 7 | calibration without a helmet |
| `tWifi` | Text | 8 | WiFi line (network and IP); touching it opens the `wifi` page |
| `bBack` | Button | 9 | back without saving |
| `nLim` | Number | 10 | t_s limit in µs for the verdict, 0 = no verdict |

The numbers and `cEts`, `tWifi` have `vscope = global`, because the page is reloaded on return from the keypad.

### Page 2 `numpad`

Numeric keypad scripted in the Nextion (`komponente.md`): touching a number on `settings` opens it with the name,
range and current value; *Confirm* (*Potrdi*) clamps the value to the range and writes it back. The ESP32 is not involved.

### Page 3 `wifi`

| Component | Type | ID | Meaning |
|---|---|---|---|
| `bBack` | Button | 1 | back to `settings` (the values are kept) |
| `cAp` | Dual-state button | 2 | ADF-Tester access point alongside the home network |
| `wSsid`, `wMode`, `wIp`, `wHost` | Text | 3–6 | home network, status, address, device name |
| `wHint` | Text | 7 | instructions |
| `qJoin` | QRcode | 8 | connecting a phone to the access point |
| `qWeb` | QRcode | 9 | web interface address |
| `tJoinOff` | Text | 10 | instead of `qJoin` when the access point is off |

### Page 4 `history`

| Component | Type | ID | Meaning |
|---|---|---|---|
| `bBack` | Button | 1 | back to `main` |
| `hA0` … `hA4` | Text | 2, 4, 6, 8, 10 | time and mode of the measurement |
| `hB0` … `hB4` | Text | 3, 5, 7, 9, 11 | main result; touching a row shows it on `main` |

### Fonts and communication

- **Font 0**: 24 px, for the result and numbers. **Font 1**: 16 px, for texts and chart labels.
  **Font 2**: 16 px Inter Regular, for the temperature and hints (Font Generator cannot go below 16 px). **Font 3**: 40 px, keypad digits only.
  All from Inter Medium, except font 2 (SIL OFL 1.1; the system fonts are proprietary). Coordinates and colours: [`nextion/komponente.md`](nextion/komponente.md).
- Create fonts 0–2 in Font Generator with **utf-8** encoding (the ESP32 sends texts in UTF-8), font 3 with ascii.
  The project encoding (*Device → Display → Character Encoding*) must also be utf-8.
- The utf-8 fonts must contain all ASCII characters 32–126 plus `° ± µ · × č š ž Č Š Ž Δ – → ≤`.
- Communication: 115200 baud (`bauds=115200` in Program.s).
- Enable `Send Component ID` only for *Touch Release*; the ESP32 acts only on the release.

### Usage

- **`bMode`** changes the mode and also sets it for the START button: the button on the enclosure runs the same mode as the
  button on the display. The fourth mode is **Live sensor** ("Senzor v živo"; not a measurement, the START button stays on
  the last measuring mode): `bMeasure` starts it with the white LED, each further press fires an IR flash; touching the chart
  turns the white LED on / off; changing the mode or page stops it.
  `tTs` shows the photocurrent, `t3x` the ADC codes and range, `tDin` the transmittance and DIN relative to the calibration (or the white LED state).
  The chart has a fixed log scale 1 nA–1 mA and scrolls like an oscilloscope (1 pixel per report, ~21 s per screen).
- **`bSet`** opens the settings. The ESP32 fills in the numbers from the Pico's current configuration.
- **`bSave`** reads the numbers (`get nIr.val` …) and sends them to the Pico; the ESP32 stores the t_s limit (`nLim`) itself.
- **`bMask`** (settings) opens the **`mask`** page: the helmet profile (arrows), the known light state and the shade set on
  the helmet during the test (− / + buttons), no helmet ("Brez maske"). The same data as in the web interface, which
  refreshes when it changes.
- **Verdict**: for a darkening measurement with a t_s limit (from the helmet profile or `nLim`) or with a shade set on the
  helmet, a green or red mark appears next to t_s and `tStat` shows the reason ("Pass: t_s ≤ … µs" („Ustreza: t_s ≤ … µs“),
  "Fail: DIN 8.3 is not 9 ± 0.5" („Ne ustreza: DIN 8,3 ni 9 ± 0,5“) …).
  `tDin` shows `DIN 2,0* → 8,9 (nast. 9)` (`nast.` = set); the asterisk means an entered light state (helmet profile), not
  the calibration.
- **Touching the chart** switches the view between the transition and the full capture (label at the top right of the chart).
- **`bHist`** shows the last 5 measurements; touching a row loads it from storage and shows it with the chart.
  The ESP32 keeps measurements on the microSD card or, without one, in the internal LittleFS (~1 MB: about 11 darkening
  measurements with 16 repetitions at ~80 KB each, a combined measurement ~180 KB); the oldest are deleted automatically.
  The full history is in the web interface.
- **Status icons**: WiFi (connected / access point / none) and Pico (responding / not responding).
- **`tWifi`** shows the network and address; touching it opens the `wifi` page.
- The **`wifi`** page shows the home network, status, address and a QR code for the web interface. The `cAp` switch turns
  on the `ADF-Tester` access point (password `adf-tester`) alongside the home network; a QR code for connecting a phone is
  then shown as well.
  Without a home network the access point always stays on; switching it off while in fallback mode retries the home network.
  A new home network is set in the web interface.

## Updates over WiFi

The **Settings → Updates** tab in the web interface:

- **ESP32**: `firmware/esp32/.pio/build/esp32s3zero/firmware.bin` goes straight into the inactive partition (two of
  1.69 MB each, `esp32/partitions.csv`), then the ESP32 restarts. The web interface is part of this firmware.
- **Pico**: `firmware/pico/.pio/build/pico/firmware.bin` (or compressed with `gzip -9`) is stored in the ESP32's PSRAM (the
  file system is almost full of measurements, so it does not go there) and transferred to the Pico over UART
  in 256 B blocks (base64). The Pico writes it to its own LittleFS (512 KB), checks the MD5 and restarts;
  the bootloader of the arduino-pico core installs it. The ESP32 resets the Pico before the transfer.
- **Display**: the `.tft` from Nextion Editor. The browser sends it in 4096 B blocks, the ESP32 forwards them to the
  display (protocol v1.2, `whmi-wris`). The display can answer with `0x08` and an offset; it then skips the parts it
  already has (e.g. unchanged pictures and fonts), so an update of texts only is fast. Speed 921600 or 115200 baud.
  During the transfer the ESP32 sends nothing else to the display; at the end the display restarts and the ESP32 opens the `main` page.

While the display or the Pico is being updated, the ESP32 does not accept new firmware (response 409 `busy`): a restart would interrupt the transfer.
An interrupted transfer to the display leaves the display without a working program. First try the upload over the web
once more; if the display does not accept the upload, copy only the `.tft` file to the root of a microSD card (FAT32, at
most 32 GB), insert it into the display and power it on. When it reports that the upload is complete, power it off, remove
the card and power it on again.

The first upload after a partition change (`partitions.csv`) must be over USB, because the flash layout cannot be changed over WiFi.
The new layout erases LittleFS; the firmware takes the settings from `/cfg` (helmet, profiles) at boot from the SD card,
where it copies them as they change (see microSD card). Before such an upload, firmware that makes this copy must therefore
have run at least once with the card inserted.

## Web interface

The address is `http://adf-tester.local` or the IP address from the `settings` page; in access point mode it is `http://192.168.4.1`.

- **New helmet**: the wizard (see Wizard).
- **Measurement**: helmet data, starting measurements, a live chart (DIN or optical density, transition or full capture)
  and the summary. **Darkening + opening** measures both in every repetition (IR on, hold, IR off). The chart also has an
  "Opening" view, the **Repetitions** table (also for darkening) shows each repetition, and the "Deviations" row lists the
  repetitions that differ from the rest (more than 4 robust standard deviations from the median and at least 10 %, for the
  dark state 0.15 OD), that did not darken, opened while held dark or did not open. The hold lasts at least about 1 s,
  because the Pico processes the darkening capture in the meantime. On the Nextion this is the fourth mode (Mode button).
- **Language**: SL / EN at the top right (the browser remembers it). It also applies to exports; in English the CSV uses
  commas and a decimal point.
- **Comparison with the requirements** below the summary: for each criterion the measured value, the requirement, its
  source and the verdict. t_s against the limit (helmet profile at 23 °C, otherwise the limit from the display; without a
  limit it is not rated), the dark state against the shade set ± 0.5 (with a reference: the entered light state or the
  calibration). For information only: the light state from the calibration against the profile, and the opening delay
  against the range in the profile. The overall verdict counts only t_s and the dark state. The same table is in the
  CSV/XLSX, the PDF and the report.
- **Export**: CSV (semicolon, decimal comma), XLSX (summary with the repetitions table, the curve and, for a combined
  measurement, the opening as well) and PDF (A4 with the chart; for a combined measurement with the darkening and opening charts).
  **Helmet report (PDF)** combines the latest darkening, opening and threshold measurements of the same helmet (same serial
  number or, without one, the same model) with the verdict. The TIA range is only in the CSV/XLSX (raw data), not in the PDF
  and the report. Everything is generated in the browser, so no internet connection is needed. **Language** (Slovenian,
  English or both) applies to the documents regardless of the interface language; English files have the suffix ` (EN)`
  (English CSV: comma and decimal point). The same choice is offered when exporting from the history.
  The file name is `customer, model, serial number` from the helmet data (model without manufacturer and article number,
  empty parts are left out); the helmet report has only that, a single measurement also adds its type and number
  (`…, zatemnitev 199.pdf`), without helmet data `ADF zatemnitev 199.pdf`. E-mail attachments keep the diacritics (RFC 2231
  `filename*`, RFC 2047 in `name`, and for old programs also `filename` without diacritics).
  The PDF uses Helvetica with WinAnsi and a width table; č, ć, đ, Δ and ≤ are a base character with a drawn caron or stroke,
  so they do not depend on the fallback font of the PDF reader.
- **History**: stored measurements with the helmet and verdict, search by helmet, serial number, customer or type
  (microSD card or LittleFS, see microSD card). With the checkboxes (Shift + click selects a range, the checkbox in the
  header selects all shown) **Export selected (ZIP)**: `povzetek.csv` with a row for each measurement plus, as chosen, the
  CSV and/or PDF of each measurement (the chart in the PDF is always the transition in DIN, as in the report); with the
  language "both" you get two ZIP files.
  **Merge into one helmet** (at least two selected): measurements of the same helmet without a serial number get a common
  label in the Serial number field (suggested: ADF-<number of the first measurement>, or a serial number one of them
  already has; different ones are not merged). Empty helmet fields that apply to the whole helmet (manufacturer, model,
  article number, owner, light state, t_s limit) are filled in from the other selected measurements (first those with a
  serial number, then the newest); existing values are not changed. The helmet report and the search then treat them as
  one; each corrected measurement is rated again (`/api/editmask`). If all are already under the same number and complete,
  nothing changes and it says so.
  **Delete selected** after confirmation. Deleting is not possible during a measurement (writing to flash would stop the link with the Pico).
- **By e-mail**: the tester sends the measurement PDF and CSV and the helmet report to recipients on the list (see E-mail).
  Language of the attachments and text: Slovenian, English or both (attachments in both languages, the text first in
  Slovenian, then in English).
- **Settings**: Pico parameters, light measurement, calibration without a helmet, live sensor view, WiFi, Pico restart,
  e-mail and updates.
- **Instructions**: setting up the helmet with a sketch (seen from above), settings on the helmet, helmet data, choosing a
  measurement, results, calibration at the same distance (counting lead-screw turns) and problems with the error messages. Under **Device** there is a log of the last 8 ESP32 boots (see below).

### Wizard

Guides you through testing one helmet; in the web interface (**New helmet** tab) and on the display (**New** ("Nova") button on the `main` page).

1. **Manufacturer** and 2. **Model** from the profiles or entered (without a profile: light state and t_s limit optional).
3. **Serial number** and **customer (owner)**; for a known serial number the customer is taken from the last test.
   In the web interface also a note (e.g. sensitivity, delay) and how many tests this helmet already has.
4. **Shade** set on the helmet: the manual range of the profile (otherwise 5–14) or no shade.
5. **Preparation**: room temperature, shade and manual mode, welding mode, helmet on the head, tube on the lens
   (checkboxes in the web interface; the test starts when all are ticked).
6. **Test**: the data become the current helmet (`/api/mask`), then **Darkening + opening** (in the web interface
   optionally darkening only, and the sensitivity threshold as well).
7. **Result**: overall verdict, t_s and dark state; then the report (PDF) or e-mail (web), the chart, the next helmet of
   the same model (model, customer and shade are kept) or a new helmet.

On the display the lists are on the `profiles` page (title `tTitle`, rows `r0`–`r5`), text is entered on the
`kbd` page (capital letters, digits, `- / * .`, space). If the test fails, the result offers a repeat or a return to the preparation.

### Boot log

For the last 8 boots the ESP32 keeps in NVS (namespace `boot`) the reason (`power` = power-on or the RST button, `brownout`,
`panic`, watchdog …) and the step that `setup()` reached (`fs`, `store`, `mask`, `net`, `ambient`, `ui`, `web`, `pico`);
after 10 s of running it writes `running`. A boot that hung or crashed shows up with its last step after the next reset.
A boot in which the chip does not start the code at all (the RGB LED on the module stays dark) leaves no record – then only
the ROM log on UART0 helps (pin TX/GP43, 115200 baud). Do not watch it through the module's USB-C, because USB powers the
module and changes the power-up.
`/api/status` returns `reset` (the reason for this boot) and `boots` (`[{"n","reason","stage"}]`, newest first).

### Helmet and profiles

The **Helmet** box on the Measurement tab: profile, manufacturer, model, article number, serial number, customer (owner,
`owner`), known light state
(DIN), shade set on the helmet during the test, t_s limit and note. The ESP32 stores them (`/cfg/mask.json`) and attaches
them to every new measurement (`meta` line, `mask` field). Profiles (`/cfg/profiles.json`) hold the model data; at the
first boot the default optrel profiles are loaded (`esp32/src/mask_profiles.h`: light state, manual / automatic range, t_s
at 23 and 55 °C, opening delay, EN 379 / ISO 16321 class). You pick a profile, correct it and save it with **Save as profile**.

The ESP32 adds a verdict to the darkening result (again when you later correct the helmet data with **Correct helmet data**):

- **Known light state** (`din_light`): `din_l` = the entered value, `din_d` = `din_l` + the measured ΔDIN, `din_src` = `"known"`.
  Each measurement thus calibrates itself; the distance between LED and sensor does not matter. The values from the Pico's
  calibration stay in `din_l_cal` / `din_d_cal`. Without an entered light state the calibration applies (`din_src` = `"cal"`).
- **Dark-state measuring range**: the dark state is read on SIG_HI (×101). When it would be less than 10 ADC counts above
  zero (light state from `i_l_na`, 27 kΩ range or after switching to it), the result gets `dark_over` = true, `d_od_max`
  (the ΔOD that would still give 10 counts) and `din_d_min` = `din_l` + 7/3 · `d_od_max`. The interface shows
  "> `din_d_min`" and `shade_ok` is not set. With ~30 µA of light-state photocurrent the limit is ~DIN 11.5 for a helmet
  with light state 2.
- **`eval`**: `shade_set` and `shade_ok` (|`din_d` − set| ≤ 0.5 DIN, transmittance band per EN 169 / EN 379),
  `ts_max` and `ts_ok` (t_s ≤ limit; limit from the helmet, otherwise `nLim` from the Nextion). ShadeTronic must be off for the shade to be rated.

| API | Method | Meaning |
|---|---|---|
| `/api/mask` | GET | `{"cur":{...},"profiles":[...]}` |
| `/api/mask` | POST (JSON) | new current helmet |
| `/api/profiles` | POST `{"op":"save","profile":{...}}` / `{"op":"delete","maker","model"}` | profiles |
| `/api/editmask?id=N` | POST (JSON) | correction of the helmet data of a stored measurement (rewrites `meta`, `result` and the history entry) |
| `/api/display` | GET / POST `{"dim":10–100,"sleep_s":0 or 3–65535,"lang":"en"\|"sl"}` (any of them) | display brightness, sleep and language (GET adds `asleep` and the `rx` log) |
| `/api/roomlight` | GET / POST `{"en","url","token","entity","wait_ms","back_s"}` or `{"check":true}` | room light through Home Assistant (see above) |
| `/api/m?id=N` or `?ids=N,M,…` | DELETE | deletes one or more measurements (one index rewrite); 409 during a measurement; when done, event `{"ev":"deleted","n":…}` |
