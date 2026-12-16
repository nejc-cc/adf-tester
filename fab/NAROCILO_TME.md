**English** | [Slovensko](NAROCILO_TME.sl.md)

# TME order – parts for the board, cables and off-board parts

TME stock and prices as of 29 October 2026, in EUR excluding VAT, for the quantity in the "Order" column.
The list covers the whole BOM from KiCad (`ADF_tester_BOM.csv`, 94 parts), except for the exceptions listed below.

**Total in the cart: ~€44.80** (board €38.18, cables €4.14, off-board €2.48).

[`TME_kosarica.txt`](TME_kosarica.txt) contains the TME symbols with quantities (symbol and quantity on each line, separated by a space) for quickly adding them to the cart.
It does not contain the 254-400 end plate, because TME does not have it in stock, nor the crimping parts for the Nextion cable (marked "optional").

## Not on the list

- **Raspberry Pi Pico (A1) and ESP32-S3-Zero (U10)**: you already have them. The ESP32-S3-Zero is not available at TME.
- **Test points TP1–TP5**: loops of Ø0.8–1 mm wire (e.g. cut-off resistor leads); the holes are Ø1.5 mm.
- **Qwiic cable (≥ 200 mm) and ambient sensor** (SHT45 or TMP117): TME does not have them; order both together from Adafruit, SparkFun or Pimoroni.
  It is ~165 mm to the slots in the base of the enclosure, so a 50–150 mm cable is not long enough.
- **Male 2.54 mm headers**: 2× 1×20 for the Pico (except the Pico H) and 2× 1×9 for the ESP32-S3-Zero (except the -M version). Check what you have.
- **Nextion NX4832K035 display** and a **5 V / ≥ 2 A power supply**.
- **20 mm star for the white LED** (3535, Cree XP-E/XP-G layout): TME does not have one (OSMCPCB8060A/B are for LEDs with leads).
  A tested one is the copper DTP star on AliExpress, variant "20mm 3535 XPE 3V" (listing 32727123202).

## Warnings

- **WAGO 254-400** (end plate for J1): **out of stock** at TME (0 pcs, sold in packs of 10).
  The terminal block also works without it; only the side of the last module stays open. At 5 V this is not dangerous. Order it when it is back in stock, or elsewhere.
- The **1×9 female header** (ZL262-9SG) is out of stock. Instead there is the **ZL262-10SG** (1×10): cut it through the tenth contact with a sharp knife or a small saw.
  When soldering, turn the cut end towards the USB-C end of the module (pin 1); at the other end is the board edge.
  I do not recommend round (turned) 1×9 headers, because the square pins of the ESP32 module are too thick for them.
- **Low stock, order soon:** LM4040D30IDBZR (20 pcs), MF-MSMF200-2 (9 pcs), LCM-100-SYNC (50 pcs), MCP6001T (152 pcs), TMUX1101 (162 pcs).
- **R19 is 4.7k** (previously 100k): it takes the spare 4.7k piece; 100k now has 6 spares. The third 100 Ω piece goes in parallel with the white LED
  (on the LED plate or across J6), so that the LED is really dark at WLED_OFF = 1. The order quantities therefore did not change.
- C9, C10, C17, C18 and C25 must be **C0G/NP0** (see README). All the chosen 15 pF, 47 pF, 220 pF and 1 nF parts are C0G. C20 is the same as C17/C18 (1 nF C0G), to save one row.
- **C1** (470 µF 25 V) is Ø10 × 16 mm. There are 24 mm of space in front of the board (the tallest part is the WAGO at 16.4 mm), so it fits.
  The electrolytics are 25 V (instead of 10–16 V) because those are in stock in the right diameter and pitch.
- **R11** (3.3 Ω, 2512) is sold by TME in a minimum quantity of 10 pieces.
- For the small 0805 resistors and capacitors the quantity is rounded up where that is cheaper or almost the same price (TME has price breaks). That way you have at least one spare.
- The **white LED** PB2H-5MVE-HWFCR9A is an SMD 3535 without a star. Underneath it has three pads: cathode, a central thermal pad
  (electrically isolated) and anode, the same as the Cree XP-E/XP-G. A 20 mm star "for XP-E/XPG/3535" fits, preferably a copper DTP one.
  Stars for LEDs with leads ("1W 3W 5W", round centre), for 3030, 5050/XM-L or XHP do not fit.
  The datasheet forbids soldering with a soldering iron: paste on all three pads, heat the star from below (hot plate or hot air).
  On the board the white LED current sink is adjustable to 175–940 mA (~2.8 W at 940 mA); the LED takes up to 1.5 A, but without a heatsink for 1 s at most.

### Semiconductors and other parts

| TME symbol | MPN | Description | Refs | Needed | Order | Stock | € |
|---|---|---|---|---|---|---|---|
| `OPA365AIDBVR` | OPA365AIDBVR | op amp, SOT-23-5 | U2, U3, U4, U8 | 4 | 4 | 2469 | 7.36 |
| `MCP6001T-I/OT` | MCP6001T-I/OT | op amp, SOT-23-5 | U5 | 1 | 1 | 152 | 0.25 |
| `LM4040D30IDBZR` | LM4040D30IDBZR | 3.0 V reference, SOT-23 | U6 | 1 | 1 | **20** | 0.99 |
| `TMUX1101DBVR` | TMUX1101DBVR | analog switch, SOT-23-5 | U9 | 1 | 1 | 162 | 1.64 |
| `LP5907MFX-3.3/NOPB` | LP5907MFX-3.3/NOPB | LDO 3.3 V, SOT-23-5 | U1 | 1 | 1 | 7203 | 0.54 |
| `IRLR024NTRPBF` | IRLR024NTRPBF | N-MOSFET 55 V, DPAK | Q3 | 1 | 1 | 10185 | 0.62 |
| `SI2300DS-T1-GE3` | SI2300DS-T1-GE3 | N-MOSFET 30 V, SOT-23 | Q2 | 1 | 1 | 3569 | 0.58 |
| `2N7002-7-F` | 2N7002-7-F | N-MOSFET 60 V, SOT-23 | Q1, Q4, Q5 | 3 | 3 | 8586 | 0.52 |
| `SMAJ5.0A-13-F` | SMAJ5.0A-13-F | TVS 5 V, SMA | D1 | 1 | 1 | 6003 | 0.23 |
| `SS14-TSC` | SS14 (Taiwan Semi) | Schottky 40 V 1 A, SMA | D2, D4 | 2 | 2 | 213 | 0.64 |
| `1N5819HW-7-F` | 1N5819HW-7-F | Schottky 40 V 1 A, SOD-123 | D5 | 1 | 1 | 19290 | 0.33 |
| `BPW21-O` | BPW 21 (ams OSRAM) | photodiode V(λ), TO-5 | D3 | 1 | 1 | 221 | 9.78 |
| `MF-MSMF200-2` | MF-MSMF200-2 | PTC 2 A, 1812 | F1 | 1 | 1 | **9** | 0.17 |
| `BLM21PG221SN1D` | BLM21PG221SN1D | ferrite bead 220 Ω, 0805 | FB1 | 1 | 2 | 102581 | 0.17 |
| `3296W-1-502LF` | 3296W-1-502LF | multi-turn trimmer 5k | RV1 | 1 | 1 | 2509 | 1.68 |
| `PTS645SM43SMTR92` | PTS645SM43SMTR92 LFS | push button 6×6 SMD | SW1 | 1 | 1 | 9275 | 0.22 |

Total: €25.71

### Resistors

| TME symbol | MPN | Description | Refs | Needed | Order | Stock | € |
|---|---|---|---|---|---|---|---|
| `RC0805FR-0733K` | RC0805FR-0733KL | 33k 1 % | R1 | 1 | 10 | 65078 | 0.10 |
| `RC0805FR-071K` | RC0805FR-071KL | 1k 1 % | R2, R6, R7, R8, R15, R18, R20, R24, R27 | 9 | 10 | 365758 | 0.18 |
| `RC0805FR-0727K` | RC0805FR-0727KL | 27k 1 % | R3 | 1 | 2 | 31526 | 0.15 |
| `RC0805FR-073K` | RC0805FR-073KL | 3k 1 % | R4 | 1 | 2 | 22675 | 0.08 |
| `RC0805FR-07100K` | RC0805FR-07100KL | 100k 1 % | R5, R12, R28, R29 | 4 | 10 | 167445 | 0.15 |
| `RC0805FR-07220R` | RC0805FR-07220RL | 220 Ω 1 % | R9 | 1 | 2 | 25548 | 0.08 |
| `RC0805FR-0710K` | RC0805FR-0710KL | 10k 1 % | R10, R13 | 2 | 3 | 460676 | 0.23 |
| `RC0805FR-07100R` | RC0805FR-07100RL | 100 Ω 1 % | R14, R26 + in parallel with the white LED (off-board) | 3 | 3 | 141358 | 0.16 |
| `RC0805FR-0739K` | RC0805FR-0739KL | 39k 1 % | R17 | 1 | 2 | 2063 | 0.18 |
| `RC0805FR-074K7` | RC0805FR-074K7L | 4.7k 1 % | R19, R21, R22, R30, R31 | 5 | 5 | 202623 | 0.14 |
| `RC0805FR-0747R` | RC0805FR-0747RL | 47 Ω 1 % | R25 | 1 | 2 | 90580 | 0.16 |
| `PWR2512-3R3-1%` | PWR12FTFA3R30 (Viking) | 3.3 Ω 1 %, 2512, 1.5 W | R11 | 1 | 10 | 1260 | 2.01 |
| `ERJ1TRQFR47U` | ERJ-1TRQFR47U | 0.47 Ω 1 %, 2512, 1 W | R16 | 1 | 1 | 2424 | 0.98 |
| `RC2512FK-071RL` | RC2512FK-071RL | 1 Ω 1 %, 2512, 1 W | R23 | 1 | 1 | 152 | 0.27 |

Total: €4.88

### Capacitors

| TME symbol | MPN | Description | Refs | Needed | Order | Stock | € |
|---|---|---|---|---|---|---|---|
| `CL31B106KAHNNNE` | CL31B106KAHNNNE | 10 µF 25 V X7R, 1206 | C2, C27 | 2 | 3 | 71115 | 0.86 |
| `CL21B105KAFNNNE` | CL21B105KAFNNNE | 1 µF 25 V X7R | C3, C4, C6, C15 | 4 | 5 | 551942 | 0.55 |
| `CL21B104KBCNNNC` | CL21B104KBCNNNC | 100 nF 50 V X7R | C7, C8, C11, C14, C16, C19, C22, C23, C24 | 9 | 10 | 844741 | 0.65 |
| `C0805C150J5GAC` | C0805C150J5GACTU | 15 pF 50 V **C0G** | C9 | 1 | 2 | 98077 | 0.07 |
| `CL21C470JBANNNC` | CL21C470JBANNNC | 47 pF 50 V **C0G** | C10 | 1 | 2 | 25572 | 0.14 |
| `CL21B225KAFNNNE` | CL21B225KAFNNNE | 2.2 µF 25 V X7R | C12 | 1 | 2 | 93406 | 0.41 |
| `C0805C102J5GAC` | C0805C102J5GACTU | 1 nF 50 V **C0G** | C17, C18, C20 | 3 | 4 | 10336 | 0.18 |
| `CL21C221JBANNNC` | CL21C221JBANNNC | 220 pF 50 V **C0G** | C25 | 1 | 2 | 6354 | 0.21 |
| `CL21A106KAYNNNE` | CL21A106KAYNNNE | 10 µF 25 V X5R, 0805 | C26 | 1 | 2 | 4871 | 0.43 |
| `UPW1E471MPD` | UPW1E471MPD (Nichicon) | 470 µF 25 V, Ø10×16, pitch 5 | C1 | 1 | 1 | 877 | 0.48 |
| `EEUFR1C221` | EEU-FR1C221 (Panasonic) | 220 µF 16 V, Ø6.3×11.2, pitch 2.5 | C13 | 1 | 1 | 3096 | 0.25 |
| `NXA25VB100M2.5TP` | NXA25VB100M2.5TP6.3X11 (Samyoung) | 100 µF 25 V, Ø6.3×11, pitch 2.5 | C21 | 1 | 1 | 2910 | 0.08 |

Total: €4.30

### Connectors on the board

| TME symbol | MPN | Description | Refs | Needed | Order | Stock | € |
|---|---|---|---|---|---|---|---|
| `254-846` | 254-846 (WAGO) | 254 terminal block, module | J1 | 2 | 2 | 5238 | 1.05 |
| `254-400` | 254-400 (WAGO) | 254 end plate | J1 | 1 | 10 | **0** | 0.90 |
| `B2B-XH-A` | B2B-XH-A (LF)(SN) | JST XH 2-pin, vertical | J4, J5, J6, J8 | 4 | 4 | 59507 | 0.27 |
| `B4B-XH-A` | B4B-XH-A (LF)(SN) | JST XH 4-pin, vertical | J10 | 1 | 1 | 42358 | 0.11 |
| `BM04B-SRSS-TB` | BM04B-SRSS-TB (LF)(SN) | JST SH 4-pin (Qwiic) | J7, J9 | 2 | 2 | 2704 | 0.78 |
| `ZL262-10SG` | DS1023-1*10S21 (Connfly) | female header 1×10, cut down to 1×9 | U10 (ESP32) | 2 | 10 | 51910 | 1.08 |

Total: €4.19

### Cables

| TME symbol | MPN | Description | Refs | Needed | Order | Stock | € |
|---|---|---|---|---|---|---|---|
| `LCM-100-SYNC` | LCM-100-SYNC (Mechatronix) | 1 m cable, XHP-2 on both ends | J4, J5, J6, J8 | 2 | 2 | **50** | 4.14 |
| `XHP-4` | XHP-4 | XH 4-pin housing (Nextion cable) – optional | J10 | 2 | 2 | 30061 | 0.10 |
| `SXH-001T-P0.6` | SXH-001T-P0.6 | XH contact, AWG 28–22 – optional | J10 | 8 | 8 | 280146 | 0.26 |

Total: €4.14

### Off-board

| TME symbol | MPN | Description | Refs | Needed | Order | Stock | € |
|---|---|---|---|---|---|---|---|
| `NTCLE100E3103JB0` | NTCLE100E3103JB0 | NTC 10k, B 3977 | on J4 | 1 | 1 | 33167 | 0.34 |
| `TSAL6100` | TSAL6100 | IR LED 940 nm, ±10° | on J5 | 2 | 2 | 4240 | 0.69 |
| `PB2H-5MVE-HWFCR9A` | PB2H-5MVE-HWFCR9A (ProLight) | white LED 2660–3120 K, CRI ≥ 90, 3535 | on J6 | 2 | 2 | 2177 | 1.45 |

Total: €2.48

