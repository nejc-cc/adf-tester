**English** | [Slovensko](NAROCILO_JLCPCB.sl.md)

# JLCPCB order – bare board + stencil, you assemble it yourself

Everything in this folder is made by `make_fab.py` (**KiCad must be closed**). Run it with KiCad's Python:

```
"C:\Program Files\KiCad\10.0\bin\python.exe" fab\make_fab.py
```

The script first runs DRC with the schematic parity check and stops if it finds an error or a warning.
Run it again after every change to the board, so the gerbers do not fall behind the board.

State at export (21 October 2026, rev v1.0 with the text "ADF tester" on the board): DRC 0 errors, 0 warnings, 0 unconnected, schematic matches.

| File | Contents |
|---|---|
| `ADF_tester_gerber.zip` | gerbers (4 copper layers, mask, silkscreen, paste, outline) and drill files; the same zip is uploaded for the board and the stencil |
| `ADF_tester_sestava_zgoraj.pdf`, `..._spodaj.pdf` | drawing for hand assembly (zgoraj = top, spodaj = bottom): silkscreen and pads, scale 1.6 : 1 on A4 (bottom side mirrored) |
| `ADF_tester_BOM.csv` | parts list, grouped by value and footprint |
| `ADF_tester_drc.rpt` | DRC report at export |
| `gerber/` | unzipped gerbers for review (not in git) |

---

## 1. Board

**Upload:** `ADF_tester_gerber.zip`

| Field at JLC | Choose | Why |
|---|---|---|
| Layers | **4** | |
| Dimensions | 170 × 50 mm | JLC reads it from the outline by itself |
| PCB Qty | 5 (minimum) | |
| PCB Thickness | 1.6 mm | |
| PCB Color / Silkscreen | any / white | green is the cheapest and fastest |
| Surface Finish | **ENIG** (recommended) or LeadFree HASL | flat pads: the stencil puts paste on the SH 1.0 mm and SOT-23-5 more cleanly; HASL is cheaper and also works |
| Outer / Inner Copper Weight | 1 oz / 0.5 oz (default) | |
| Layer stackup | JLC default 4-layer (JLC04161H-7628) | impedance does not matter |
| Impedance Control | no | |
| Via Covering | **Tented** (default) | the vias are covered with mask in the design |
| Min via hole size / diameter | 0.3 mm / 0.6 mm | smallest via on the board; no extra charge |
| Board Outline Tolerance | ±0.2 mm (default) | |
| Mark on PCB | default | JLC prints its number in a place of its own choosing; the board has no `JLCJLCJLCJLC` marker for a set location |
| Gold fingers, castellated holes, edge plating | no | |

**In the JLC gerber preview, check the layer order:**
1. Top = `F_Cu.gtl`
2. Inner 1 = `In1_Cu.g1` – solid ground (GND)
3. Inner 2 = `In2_Cu.g2` – +5V and +3.3VA planes
4. Bottom = `B_Cu.gbl`

The **12 × 4.5 mm cut-out** on the top edge (under the ESP32 antenna) is part of the outline, and JLC mills it out.
The two inner corners will be rounded (Ø ~1 mm router bit); that is not a problem. No note in the order is needed.

Checked at export: the board is 170.0 × 50.0 mm with R2 rounded corners. The narrowest track is 0.25 mm, the smallest clearance 0.15 mm.
The smallest via is 0.6/0.3 mm, the smallest component hole 0.8 mm (annular ring ≥ 0.30 mm). There are no oval holes;
the 5 NPTH holes are Ø3.2 mm (M3, no copper). All drill holes are inside the outline, all PTH holes have a copper ring. No copper extends past the edge.

## 2. Stencil

Add it to the same order (SMT-Stencil); the same zip is uploaded.

| Field | Choose | Why |
|---|---|---|
| Stencil Type | **Non-framework** (no frame) | for applying paste by hand; cheaper and easier to ship |
| Size | smallest offered | the board is only 170 × 50 mm |
| Stencil Side | **Top** | the bottom has only R30 and R31 (0805), which you solder by hand |
| Thickness | 0.12 mm (default) | suitable for 0805, SOT-23-5, JST SH 1.0 mm and D-PAK |
| Electropolishing | not necessary | |
| Fiducials | none | the board has none; align the stencil by eye |

The paste layer has 188 apertures. The Q3 tab (D-PAK) has four separate apertures (standard KiCad footprint), so the paste does not float away.
THT parts get no paste: Pico, ESP32 headers, WAGO, XH connectors, BPW21, electrolytics, test points and RV1.

## 3. Assembly

The bag-by-bag order for hand soldering (without the stencil) is in [`SESTAVA.md`](SESTAVA.md). The interactive map
[`SESTAVA_karta.html`](SESTAVA_karta.html) shows where the parts go on the board. The summary below applies to assembly with the stencil and reflow.

- Fix the board to the table between two or three spare PCBs of the same thickness. Align the stencil and tape it down on one side as a hinge.
- Apply the paste, place the SMD parts according to `ADF_tester_sestava_zgoraj.pdf` and reflow (hot air or hot plate).
  The values are in `ADF_tester_BOM.csv`. **R19 is 4.7k** (not 100k as in the first version), so that the white LED does not light up at power-up.
- Inspect for bridges on J7 and J9 (JST SH 1.0 mm) and on the SOT-23-5 parts (U1–U5, U8, U9).
- Check the polarity of:
  - D1, D2, D4, D5: the cathode is marked on the silkscreen;
  - C1, C13, C21: electrolytics, `+` on the silkscreen;
  - D3 (BPW21): the tab on the case is the **anode**; the cathode goes into the pad marked `K`, so the tab is opposite the mark
    (the silkscreen shows it on the wrong side, see README);
  - ICs: a dot marks pin 1.
- On the bottom, solder R30 and R31 by hand.
- Solder the THT parts from low to tall:
  1. test points and RV1;
  2. XH connectors J4, J5, J6, J8 and J10;
  3. electrolytics;
  4. J1 (WAGO 254-846 ×2); the 254-400 end plate on the pin 1 side is optional (currently out of stock), you can add it later;
  5. headers for the ESP32: ZL262-10SG, cut to 1×9, **cut end towards the USB-C end of the module** (pin 1), because the other end has
     the board edge and the antenna cut-out;
  6. Pico: needs male headers 2× 1×20 (except the Pico H). The ESP32-S3-Zero also needs male headers 1×9, except the -M version.
- D3 (BPW21): bend the leads by 90° **4.7–5.1 mm from the flange**, so that the axis is 5.5 mm above the board and the window face 1.5 mm past the left edge.
  Before soldering, check the position with the front shell of the enclosure.
- After soldering, clean the flux around the TIA (U2, R3/C9, R4/C10, U9, D3) with IPA, because residue leaks at nA currents.

## 4. First power-up

- Before connecting power, check the polarity at J1. The reverse-polarity protection (D1 + F1) is weak:
  with a 2–3 A supply the PTC does not trip, and D1 overheats.
- Do the first power-up with a 5 V bench supply limited to ~0.5 A, without the Nextion and without the LEDs.
- Check with a multimeter: +5V, +3.3VA, the Pico's 3V3, ADC_VREF ~3.0 V and the connection of the Pico's AGND pin (33) to GND.
- Before connecting the Nextion, measure +5V and GND on J10.
- While working on the Pico over USB, keep the board powered from J1 or the ESP32 removed; otherwise the Pico powers it through GP0/GP2.
- White LED: at WLED_OFF = 1 it must be dark. Without the 100 Ω in parallel with the LED (see README) it may glow faintly, because the current sink lets through up to ~13 mA.
- IR: at the 300 mA setting, measure TP4 (1 V/A) with the real LEDs. If it does not reach ~0.3 V, the sink does not have enough voltage
  (R11 3R3 + 2× TSAL6100); in that case limit the current in the FW to ~250 mA or replace R11 with 2R2 (same 2512 footprint).
