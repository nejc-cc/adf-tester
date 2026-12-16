**English** | [Slovensko](README.sl.md)

# ADF tester – darkening time meter for welding filters

Measures how fast an auto-darkening welding filter (ADF) switches from the light to the dark state
(goal: ~µs resolution for a switch on the order of 70 µs, range up to DIN 2 → DIN 12 ≈ 19 000×).

## Architecture

```
IR LED ──► ADF sensors            white LED ──► [ ADF ] ──► BPW21 ─► TIA (x1) ─► SIG_LO ─┐
  ▲                                                                    └► x101 ─► SIG_HI ─┤
  │ IR_TRIG                                                                               ▼
Raspberry Pi Pico (RP2040): ADC + DMA, 2 channels (~250 kS/s/channel), averaging of N measurements
  │ UART
ESP32: web interface (chart, history on microSD, CSV / XLSX / PDF export in the browser), Nextion display, e-mail
```

## Hardware – `hardware/`

| File | Description |
|---|---|
| `ADF_tester.kicad_pro`, `ADF_tester.kicad_sch` | KiCad 10 project, one A3 sheet |
| `ADF_tester.pdf` | schematic export |
| `fp-lib-table` | project library `project_parts` → `../libraries/footprints/project_parts.pretty` |

ERC: **0 errors, 0 warnings.** Footprints are from the standard KiCad library, except WAGO 254
(`libraries/`, taken from the ESP32 CAN project, where it is proven on a manufactured board;
the WAGO 254-846 3D model (CC BY-ND 4.0) is not in the repository because of its licence, see PCB – status).

### Schematic blocks
- **5 V supply** – J1 = 2× WAGO 254-846 (pin 1 +5V, pin 2 GND; end plate 254-400 optional), PTC fuse 2 A, TVS SMAJ5.0A, 470 µF 25 V.
  The TVS and PTC protect against reverse polarity only briefly, or with a supply that delivers > 4 A: a 2–3 A supply does
  not trip the PTC, and the TVS then conducts continuously (~3 W) and overheats. Check the polarity before connecting; do the
  first power-up with a lab supply (~0.5 A).
  Separate low-noise LDO **LP5907-3.3** (+3.3VA) for the analogue section.
- **Photodiode + TIA** – BPW21 → OPA365 (TIA, Rf 27k ‖ 15p; with U9 also 3k ‖ 47p) → SIG_LO.
  A second OPA365 ×101 → SIG_HI. A third OPA365 as a VBIAS buffer ≈ 97 mV (the output never sits at 0 V).
  Test points TP1–TP5 for an oscilloscope.
- **Raspberry Pi Pico** – VSYS supplied through a Schottky diode (USB and 5 V can be connected at the same time),
  ADC_VREF = 3.0 V (LM4040), ADC filters 1k/1n, NTC (J4) for the temperature of the **ADF cassette**
  (the speed of the liquid crystal depends strongly on temperature; EN 379 measures at −5, 23 and 55 °C).
- **Nextion display** – NX4832K035 (3.5", 480×320, touch) on **J10** (JST XH 4-pin, in the order of the connector on the Nextion):
  1 = +5V, 2 = Nextion TX → ESP32 GP7 (RX2), 3 = Nextion RX ← ESP32 GP8 (TX2), 4 = GND.
  No level shifter is needed: the Nextion's TX is 3.3 V and its RX is 5 V tolerant. Before connecting it for the first time,
  measure TX at idle (~3.3 V).
  It is powered from the board's +5V (up to a few hundred mA), not through the ESP32 module. The power supply should provide
  ≥ 2.5 A if the white LED is driven to maximum.
- **Ambient temperature** – Qwiic/STEMMA QT connector **J9 on the ESP32** (GP4 = SDA, GP5 = SCL, pull-ups R30/R31 4.7k)
  for an SHT45 (temperature + humidity) or TMP117. It is powered with 3.3 V from the LDO on the ESP32 module, not from the
  Pico's 3V3, so that it does not disturb ADC_VREF.
  Put the sensor on a cable, away from Q3 and R16, which heat up. J7 (Pico I2C0, GP8/GP9) remains as a spare.
  **GNDA** (the ADC's analogue ground) is connected to GND only through the Pico's AGND pin.
- **ESP32-S3-Zero (U10) on the board** – Waveshare, on 2× 1×9 female headers (removable, USB-C for programming).
  It is powered from +5 V through the Schottky diode **D5 (1N5819HW, SOD-123)**, because the module has USB VBUS tied
  directly to its 5V pin (no diode) – without D5, USB-C would power the whole board during programming, or the power supply
  and USB would “fight”.
  The 5V pin therefore sees ~4.45–4.7 V; the 3.3 V comes from the LDO on the module (ME6217C33, 800 mA, dropout ≤ ~0.3 V
  at 250 mA), which is enough.
  An additional regulator (LD29150) is not needed.
  **Module rework:** on CHIP_PU (EN) the module has only R2 10 kΩ to 3V3 and the RST button, no capacitor. With a slow
  supply ramp (e.g. switching on a lab supply) the ESP32 therefore hangs (the RGB LED stays dark); with a fast one it
  boots (verified 2026-11-19). Fix: 10 µF (spare CL21A106 0805) between RESET and GND; τ = 10 kΩ · 10 µF
  ≈ 100 ms covers ramps of up to a few 100 ms. EN is accessible only on the **RESET** button (next to USB-C, on the side
  of the TX/RX/13/12 pins) and on R2; the bottom pins of the module are GPIOs (GP45 is a strapping pin, connect nothing
  to it). Capacitor: one end to the USB-C shell (GND according to the module schematic – check 0 Ω to the GND pin first),
  the other with a short insulated wire to the RESET button terminal on the EN side (unpowered: ~10 kΩ to the 3V3 pin,
  not 0 Ω to GND). This keeps the module removable. Another option is the GND end of **C27** on the board (next to the
  5V/GND pins, the end towards the module's GND pin; the other end of C27 is 5 V), with a ~2 cm wire across the module.
  Not on the BOOT button – that would hold IO0 low at power-up. Added and verified 2026-11-19: even with a slow power-up
  of the lab supply, the ESP32 boots every time.
  Connections: GP13 = RX1 ← Pico TX, GP12 = TX1 → Pico RX, GP11 = READY (input), GP10 = START (through R20),
  GP6 = ESP_RUN (Pico reset through Q1), GP4/GP5 = SDA/SCL (Qwiic J9), module 3V3 → J9, GP7/GP8 = RX2/TX2 (Nextion J10).
  UART0 (GP43/44) is deliberately left free, because the ROM prints messages there at boot.
- **Measurement start** – SMD button SW1, enclosure button (J8, JST XH) **or** the ESP32 (GP10 through R20 1k); all in
  parallel on GP3, active low.
  The ESP32 can also start a measurement with a UART command (the measurement buttons on the web page and the display), without this line.
- **Automatic gain switching (U9, TMUX1101)** – GAIN_LO (GP12) switches the 3k ‖ 47p branch in parallel with 27k ‖ 15p:
  GAIN_LO = 0 → Rf 27k (weak light, up to ~100 µA, ~300–390 kHz), GAIN_LO = 1 → Rf ≈ 2.7k (strong light, ~1 mA, ~950 kHz).
  The FW measures the light state and selects the range (target: TP1 ~2–2.8 V). The default (R29 pull-down) is high gain.
  The TMUX1101 has 3 pA of leakage, so it does not spoil measurements at nA. Previously there was a manual jumper JP1 here.
- **IR LED – adjustable current sink** – OPA365 (U8) + SI2300DS (Q2) + 1 Ω (R23): current = V(IR_LEVEL)/1 Ω = 0–300 mA.
  IR_LEVEL is PWM (~100 kHz, GP13) through an RC network (R24/R26/C26, 0–0.3 V). IR_TRIG closes Q5 (a series switch on
  the setpoint); C12/R10 limit the pulse to ~20 ms in hardware. TP4 = IR current (1 V/A), handy for an oscilloscope and
  for an exact t0.
  Use: the ADF's sensitivity threshold and how the switching time depends on the flash intensity. 2 LEDs in series;
  at >200 mA only short pulses.
- **White LED** – linear current sink (MCP6001 + IRLR024N + 0.47 Ω), no PWM, adjustable 175–940 mA with RV1,
  off by default (WLED_OFF, pull-up R19 4.7k).
  WLED_OFF = 1 only pulls the setpoint to ~0 V, so up to ~13 mA still flows (MCP6001 offset ±4.5 mV + Rds of Q4 × 85 µA,
  divided by 0.47 Ω).
  That would spoil the “LED off” zero that the FW subtracts in the dark state. Hence the **100 Ω in parallel with the white LED**
  (on the LED plate, until then soldered across J6): with the residual current it sees ≤ 1.3 V and the LED stays dark;
  with the LED on it takes ~30 mA and ~0.1 W (0805 is sufficient).

### Pico GPIO
| GPIO | Function | GPIO | Function |
|---|---|---|---|
| GP0 | UART TX → ESP32 | GP8 / GP9 | I2C0 SDA / SCL (Qwiic J7, spare) |
| GP1 | UART RX ← ESP32 | GP26 / ADC0 | NTC (ADF cassette) |
| GP2 | READY → ESP32 | GP27 / ADC1 | SIG_LO (×1) |
| GP3 | START (SW1 or ESP32, active 0, internal pull-up) | GP28 / ADC2 | SIG_HI (×101) |
| GP4 | IR_TRIG (1 = IR on) | GP12 | GAIN_LO (1 = low gain) |
| GP5 | WLED_OFF (1 = off) | GP13 | IR_LEVEL (PWM ~100 kHz) |
| GP23 (internal) | = 1 → regulator PWM mode (less noise) | | |

## What else you need (besides the Pico, ESP32 and BPW21)

Full list for TME with symbols, stock and prices (2026-10-29), plus a list for the cart: [`fab/NAROCILO_TME.md`](fab/NAROCILO_TME.md).

### On the board (key parts, TME stock 2026-10-19)
| Part | Qty | TME | Note |
|---|---|---|---|
| OPA365AIDBVR | 4 | 2638 pcs, 1.84 € | TIA, ×101, VBIAS, IR sink |
| TMUX1101DBVR | 1 | 162 pcs, 1.64 € | TIA gain switching |
| LP5907MFX-3.3/NOPB | 1 | 1554 pcs, 0.54 € | analogue 3.3 V |
| LM4040D30IDBZR | 1 | **only 20 pcs**, 0.99 € | ADC reference |
| MCP6001T-I/OT | 1 | 944 pcs, 0.25 € | LED current sink |
| IRLR024NTRPBF | 1 | 10225 pcs, 0.62 € | D-PAK, ~1.2 W |
| SI2300DS-T1-GE3 | 1 | 3604 pcs | IR current sink (AO3400A cannot be ordered) |
| 2N7002 (e.g. 2N7002-DIO) | 3 | in stock | Q1, Q4, Q5 |
| SS14 (e.g. SS14-TSC) | 2 | 213 pcs | |
| 1N5819HW-7-F | 1 | 21749 pcs, 0.33 € | D5, ESP32 supply (SOD-123) |
| SMAJ5.0A (e.g. SMAJ5.0A-BOU) | 1 | 116 pcs | |
| MF-MSMF200-2 | 1 | **only 9 pcs** | PTC 1812, 2 A |
| BLM21PG221SN1D | 1 | in stock | ferrite bead |
| Bourns 3296W-1-502LF | 1 | 2728 pcs, 1.68 € | multi-turn trimmer 5k |
| WAGO 254-846 (+ 254-400) | 2 (+ 1) | 5428 pcs, 0.53 € (min. 2) / 254-400 currently out of stock | J1: +5V and GND; end plate optional, on the pin 1 side |
| JST XH 2-pin (B2B-XH-A) | 4 | 71343 pcs, 0.07 € | J4 NTC, J5 IR LED, J6 white LED, J8 enclosure button |
| JST XH 4-pin (B4B-XH-A) | 1 | 48491 pcs, 0.11 € | J10 Nextion, pins in Nextion order (1:1 cable) |
| C&K PTS645 SMD 6×6 | 1 | – | SW1 (footprint SW_SPST_PTS645Sx43SMTR92) |
| Female header 1×10, 2.54 mm (ZL262-10SG), cut to 1×9 | 2 | 1×9 (ZL262-9SG) out of stock | socket for the ESP32-S3-Zero; cut end towards USB-C (pin 1) |
| Male header 2.54 mm | 2× 1×20 + 2× 1×9 | – | only if the Pico is not a Pico H or the ESP32-S3-Zero is not the -M variant (with headers) |
| JST SH 4-pin vertical (BM04B-SRSS-TB) | 2 | 3274 pcs, 0.39 € | Qwiic I2C: J7 (Pico) and J9 (ESP32), SMD, cable from above |
| Passives 0805, 2× 2512, electrolytics | – | – | see the BOM in KiCad |

C9, C10, C17, C18, C25 must be **C0G/NP0**. 2512: R11 (3R3), R16 (0R47), R23 (1R).

### Connectors and cables (TME stock 2026-10-21, prices excl. VAT)
| Connector | On the cable | Qty | TME | Note |
|---|---|---|---|---|
| J1 +5V / GND (WAGO 254) | bare wire 0.5–2.5 mm² (AWG 20–12) | 2 wires | – | e.g. 0.75 mm² from the power supply, no ferrule |
| J4, J5, J6, J8 (XH 2-pin) | **LCM-100-SYNC** (Mechatronix): 1 m, XHP-2 on both ends, AWG 22 | 2 | 54 pcs, 2.07 € | cut each cable in half → 4 pigtails of 50 cm, no crimping; AWG 22 is enough even for the white LED |
| ↳ or crimp your own | XHP-2 + SXH-001T-P0.6 (AWG 28–22) | 4 + 8 | 71104 pcs, 0.06 € / 338626 pcs, 0.03 € | |
| J10 Nextion (XH 4-pin) | 2× XHP-4 + 8× SXH-001T-P0.6, 4 wires AWG 26–22, wired **1:1** | 2 + 8 | 41822 pcs, 0.05 € | or the original Nextion cable: keep the display end, replace the other with XHP-4 if needed; check +5V/GND with a multimeter before the first power-up |
| J9 (and spare J7) Qwiic (SH 4-pin) | ready-made Qwiic / STEMMA QT cable **≥ 200 mm** | 1 (+1) | **TME does not carry them** | order together with the sensor (Adafruit, SparkFun, Pimoroni …); it is ~165 mm to the slots in the base, so 50–150 mm is not enough |
| ↳ or crimp your own | SHR-04V-S-B + SSH-003T-P0.2H (AWG 32–28) | 1 + 4 | 18907 pcs, 0.08 € / 117769 pcs, 0.15 € (0.04 € from 10) | the contacts are tiny, crimping is a pain |
| Crimping tool (if you crimp) | Engineer PA-09 (FUT.PA-09): AWG 32–20, covers XH and SH | 1 | 352 pcs, 48.37 € | original JST crimping tools (WC-110 for XH) cost ~490 € |

Without crimping (2× LCM-100-SYNC + the original Nextion cable + a ready-made Qwiic cable), the cables cost ~4 € at TME.

### Off the board
- **White LED** 1–3 W on an aluminium star + heatsink (+ optionally a lens to concentrate the light onto the BPW21).
  In parallel with the LED a **100 Ω 0805 resistor** (spare RC0805FR-07100R), so that the LED is really dark at
  WLED_OFF = 1 (see Schematic blocks).
- **IR LED** 2× TSAL6100 (940 nm, ±10°) or SFH 4550 (860 nm, very narrow beam ±3°).
- **NTC 10k** (e.g. NTCLE100E3103JB0) – attached next to the ADF cassette.
- **Ambient sensor**: Qwiic/STEMMA QT module SHT45 or TMP117 on J9 (ESP32) + Qwiic cable (see above).
- **Display**: Nextion NX4832K035 on J10 (cable: see above).
- **5 V / ≥ 2 A power supply** with two bare wires into WAGO J1.
- **Enclosure** ([`ohisje/README.md`](ohisje/README.md)): a printed head that you put the welding helmet on.
  - The PCB sits in the head on a sled, the BPW21 in a sealed nose next to the inner lens.
  - The white LED in a tube (it does not shine on the ADF sensors) and the IR LEDs are on a stand in front of the helmet.
  - The Nextion has its own enclosure.
- Recommended: an oscilloscope for the first start-up (TP1, TP2, TP4, TP5 = GND).

## Checked against experience from the ESP32 CAN project
- **Polarity** (from the netlist, not from the symbol): D1 K→+5V, D2 A→+5V / K→VSYS, D4 K→gate / A→GND,
  D3 (BPW21) A→GND / K→TIA, electrolytics + to +5V, SOT-23 FET 1=G 2=S 3=D, D-PAK 1=G 2=D 3=S. ✔
  **BPW21-O: the tab on the case = anode.** Verified 2026-11-18 on the assembled board: with the tab next to `K`, the light
  of the white LED pushed the TIA output to 0 V (photocurrent in the wrong direction), and the multimeter conducts when + is
  on the lead next to the tab.
  Earlier we inferred the opposite from ams-OSRAM's “Package marking: Cathode”; KiCad's original footprint
  (tab at pin 1 = anode) was correct.
  In `TO-5-2_Window_LargePads` the tab (silkscreen, Fab, courtyard, 3D) and the `K` mark are at pad 2 (K → TIA), so
  **the tab on the silkscreen is on the wrong side** – it has to be moved to pad 1 in the footprint. Until then: insert the
  cathode into pad `K`; the tab is opposite the mark. Before soldering, check with a multimeter (diode test, window covered):
  ~0.5 V with the red probe on the anode.
- **BPW21 sensor (ams-OSRAM, TME: BPW21-O)** – the V(λ) filter is the right one for EN 379, which defines DIN shades
  by luminous transmittance.
  A speed of 1.5 µs is enough, because the ADC (2–4 µs) is slower and helmets switch in 30–100 µs.
  At 850–1000 nm it still has ~10–14 % sensitivity, but the holder is designed so that IR gets neither through the
  cassette nor around it.
  The FW can still take a control capture with IR only (white LED off) and warn if the IR crosstalk is above the noise.

  An alternative in the same package is the Vishay BPW21R (420–675 nm), but check its capacitance and speed before swapping.
  In the light state, aim for 0.3–1 mA of photocurrent; sensitivity varies up to 3× between parts.
- **Power scenarios**
  - 5 V on J1 only: everything works (Pico via D2 → VSYS);
  - USB on the Pico only: only the Pico works (programming); the analogue section and the LEDs are unpowered
    (D2 blocks back-feeding). However, through GP0 (TX) and GP2 (READY), which idle high, the Pico powers the ESP32
    through its protection diodes → when working on the Pico over USB, keep the board powered on J1 or remove the ESP32
    from its socket;
  - ESP32 on its own USB, board unpowered: the ESP32's TX powers the Pico through the protection diodes of GPIO1 → when
    programming the ESP32, keep the board powered;
  - the ESP32-S3-Zero has no diode between USB VBUS and the 5V pin (verified in the Waveshare schematic) → D5 on the
    board; USB-C on the ESP32 and the power supply can be connected at the same time.
- **States at power-up**: WLED_OFF has pull-up R19 4.7k (LED off; during reset, boot and in BOOTSEL the RP2040 has a 50–80 kΩ
  pull-down enabled, which would overpower 100k), IR is capacitively coupled (it cannot stay on), RUN has a pull-down on
  the gate of Q1, START has an internal pull-up (the ESP32 should drive it as open-drain). ✔
- **Resistor power**: R16 0.42 W in 2512; R11 0.3 W and R23 0.09 W during the pulse at 300 mA (2512); the rest < 0.05 W. ✔

## PCB – checklist
**Manufacturing (JLCPCB, based on experience from the ESP32 CAN project)**
- 2 layers with a continuous ground plane on the bottom are enough; 4 layers (Sig/GND/PWR/Sig) are better for the TIA
  and cheap at JLC. HASL is enough (no fine pitch), ENIG optional.
- If you order assembly (PCBA): **Part Placement Confirmation = Yes**; the 3D preview after upload is not the real placement.
  JLC rotated SOT-23 and JST by 180° and SOIC by +90° → check everything in the placement confirmation.
  JLC assembles from LCSC (not TME) → add an “LCSC Part #” column to the BOM. Put hand-soldered parts in a separate BOM/CPL.
- JLC adds edge rails if SMD parts are right at the board edge; intentional cut-outs on Edge.Cuts → mention them in the Remark.
- Import into Slovenia (DHL): IOSS covers VAT; from 2026-07-01 there is also a 3 € customs duty per tariff code.

**KiCad 10**
- The basic rules are in `.kicad_pro` (board.design_settings.rules), net classes in `net_settings`; fill in the `track_widths` list.
- Custom rules in `.kicad_dru`: one wrong property breaks the whole file; `kicad-cli pcb drc` skips it **silently**
  → check with a “canary”.
- R16, Q3 and J1 carry ~1 A. On this board they have thermal relief (gap 0.4 mm, spokes 0.5 mm), which is enough for this current
  and makes hand soldering easier; `zone_connection solid` would only be needed at a higher current.
- U8/Q2/R23 (IR sink): short loop, R23 with a Kelvin connection to R27; adjust C25 if needed (speed/stability).
- Refill the zones (B) before DRC and gerbers; `kicad-cli pcb export gerbers --check-zones`.
- JLC: track/clearance 0.10 mm, via 0.15 mm, PTH annular ring ≥ 0.20 mm. Gerbers: Protel extensions, no X2, format 4.6;
  drill Excellon mm, PTH/NPTH separate.
- Export script: `fab/make_fab.py`.

**Layout**
- TIA: keep the −IN node at U2 as short as possible (BPW21, R3/C9, R4/C10 and U9 right next to U2); around it a
  **guard ring at VBIAS potential**;
  the GAIN_LO control line should not run alongside the −IN node;
  continuous ground under the TIA; digital signals away from it. After soldering, **clean off the flux** (residues leak at nA).
- Route GNDA separately to the Pico's AGND pin.
- Q3 and R16 need copper for cooling (~1.2 W).
- BPW21 on the side of the board that faces the ADF.
- J1 (WAGO 254): the body protrudes 1.7–4.2 mm beyond the board edge; on the pin 1 side leave 1.5 mm for the end plate
  and place it as the footprint `project_parts:TerminalBlock_WAGO_254_EndPlate` (same x, y, rotation as J1) so that
  DRC catches a collision.
- M3 holes: ~6.5 mm to the edge for a washer; outline with round dimensions and parallel edges.
- 3D/STEP for the enclosure: `kicad-cli pcb export step`; check 3D models by their pins, not by the bounding box.

## PCB – status
- `hardware/ADF_tester.kicad_pcb`: 170 × 50 mm, 4 layers (F.Cu / In1 GND / In2 +5V and +3.3VA / B.Cu), rounded corners, 4× M3.
  `ADF_tester_3D_top.png` is a 3D view from the top.
- **Routed:** 0 unrouted connections, DRC with no errors and no warnings.
  Parity with the schematic: footprints and nets match; only the descriptive fields differ (Description, Datasheet,
  MPN) – in KiCad, F8 (Update PCB from Schematic) transfers them.
  Since 2026-11-05 the values of R19 (100k → 4.7k) and C1 (10 V → 25 V) and the MPN of J1 also differ. The values are only on F.Fab,
  so F8 does not change the gerbers; until you run it, `make_fab.py` (DRC with `--exit-code-violations`) reports 3 parity warnings.
- D5 is next to the ESP32 (anode with a via to the +5V plane on In2). The fifth hole, added by hand, has been renamed to
  **H5** (previously a duplicate H4 – because of this, the export for Freerouting did not work).
- Routing procedure: every SMD pad on GND/+5V/+3.3VA has a short fan-out with a via into the inner plane (script);
  the signals were routed by Freerouting 2.5.0 (Java 25). Vias on power nets are 0.8/0.4 mm.
- BPW21 at the narrow end (pads Ø2.4 mm, leads parallel to the edge so that it can be bent outwards), TIA right next to it.
  **Mounting on the assembled board:** the leads lie flat on the top side of the board and run over the narrow edge;
  the case lies with its axis in the plane of the top copper, the window looks outwards along the board, the back of
  the flange is ~5 mm in front of the edge.
  The nose in the head enclosure (`ohisje/glava`, parameters `bpw_gap` and `bpw_z`) is made for this mounting.
  The 3D model in KiCad is still from the original plan: bent 90° outwards, axis 5.5 mm above the board, window 1.5 mm beyond the edge.
  It is a generic TO-5 with a 6.6 mm case; the real BPW21 is shorter (3.0–3.4 mm from the flange to the front face, datasheet p. 8).
  That is why in Fusion the model overlaps the nose of the head; this is not an error.
- STEP for the enclosure (Fusion):
  `kicad-cli pcb export step --subst-models --user-origin 100x150mm -f -o hardware/ADF_tester.step hardware/ADF_tester.kicad_pcb`.
  The origin is the bottom-left corner of the board (X right, Y up, Z out of the top side). The file is not in git
  (the WAGO model must not be shared).
  F1 (PTC 1812, 4.5 × 3.2 mm, low) and EP1 (WAGO 254-400 end plate) have no model.
  The −IN node is ~15 mm long and has no guard ring; for the nA range this is acceptable, shorten it in KiCad if you like.
- ESP32-S3-Zero in the middle of the top edge: a 12 × 4.5 mm cut-out and a copper-free area under the antenna; USB-C
  points towards the middle, the strip below it is clear.
- Raspberry Pi Pico (RP2040, no antenna): footprint `project_parts:RaspberryPi_Pico_THT_NoAntenna` without the antenna
  area of the Pico W.
- FB1 is on the +5V part of the inner plane, R17/R19 on the +3.3VA part, so that they can connect to the plane with a via.
- The symbol and footprint for the ESP32-S3-Zero are in `libraries/` (dimensions from the Waveshare drawing:
  18 × 23.5 mm, rows 15.24 mm apart, first pin 1.59 mm from the edge).
  The 3D model of the module is `libraries/3dmodels/ESP32-S3_Zero.step` (source: GitHub Person20020/Waveshare_ESP32-S3-Zero).
  This model and the `WAGO_254-846.stp` model (wago.com) are not in the repository because of their licences:
  download them into `libraries/3dmodels/`, otherwise KiCad leaves them out of the 3D view and the STEP export.
  The footprint also includes the 1×9 female headers (8.5 mm) and the module's male headers (2.5 mm spacer).
  The underside of the module is therefore 11 mm above the board, which matters for the 3D-printed holder
  (`kicad-cli pcb export step`).
- **Silkscreen:** labels 1.0 mm / 0.15 mm (TP4 and the J9/J10 box 0.9 mm), horizontal or vertical (readable from the
  bottom/right), right next to their part, not under part bodies, not over pads and at least 0.5 mm apart.
  - Connectors show their function and pinout:
    - J1: `+5V` / `GND` next to the terminals.
    - J5 `IR LED` and J6 `BELA LED`: `+` / `-` next to the pins.
    - J7: `GND 3V3 SDA SCL` in pin order.
    - J4: `NTC`.
    - J8: `TIPKA`.
  - Test points show their signal (`TP1 TIA`, `TP2 x101`, `TP3 VBIAS`, `TP4 I_IR 1V/A` on two lines, `TP5 GND`).
  - Under the ESP32 there is a `USB-C` label for the correct orientation (visible when the module is removed).
  - Combined texts use `${REFERENCE}` / `${VALUE}`, so they stay in sync with the schematic.
    All texts are part of the footprints and move together with the parts.
  - J9 and J10 are too close together for labels next to each connector, so they share a label block (a box with both
    pinouts and lines to the connectors) below them.
  - The silk outlines of A1 (Pico), U10 (ESP32) and EP1 are trimmed at the board edge or at J1. The same is fixed in the
    `project_parts` library.
- **Manufacturing:** gerbers, stencil, assembly drawing and parts list are in `fab/`; ordering instructions are in
  `fab/NAROCILO_JLCPCB.md`.
  Rerun `fab/make_fab.py` after every board change.

## Status

1. **PCB** – manufactured and assembled, works. The assembled board has two reworks (see Schematic blocks):
   10 µF on EN of the ESP32-S3-Zero module and 100 Ω in parallel with the white LED (on the LED plate, R19 is 4.7k).
   Open: in the `TO-5-2_Window_LargePads` footprint the BPW21 tab on the silkscreen is on the wrong side (see above).
2. **Firmware** (`firmware/`, description and protocol: [`firmware/README.md`](firmware/README.md)) – runs on the hardware:
   - `pico/`: ADC capture via DMA, IR triggering at an exact sample, range switching and calculation of the times per EN 379;
   - `esp32/`: web interface with a chart, history on microSD and CSV / XLSX / PDF export (Slovenian or English),
     helmet report, e-mail, helmet profiles, new-helmet wizard, room light through Home Assistant and
     updates of the ESP32, Pico and display over WiFi;
   - `nextion/`: the display project is generated from `spec.json`, with display brightness and sleep.
3. **Enclosure** – head for the helmet, LED stand and display enclosure: [`ohisje/README.md`](ohisje/README.md).

## Licence

Everything is open, with attribution: firmware and software MIT, electronics CERN-OHL-P-2.0, enclosure and documentation
CC BY 4.0; the Inter font on the display is under OFL 1.1, the icons under Apache 2.0. Details: [`LICENSE.md`](LICENSE.md).
