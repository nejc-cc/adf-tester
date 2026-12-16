**English** | [Slovensko](CLAUDE_DESIGN.sl.md)

# Graphics for the Nextion – instructions for Claude Design

Display: **Nextion NX4832K035_011** (Enhanced, 3.5", 480 × 320, landscape, 32 MB flash). The pages and component
IDs are defined in `firmware/README.md` (section *Nextion*); this document describes how to make the graphics
for them.

**The design is done:** [ADF tester Nextion UI](https://claude.ai/artifact/3xEUoqQZKfhaFKCnuXnmA1)
(Claude Design, private). Coordinates, fonts and the palette are in [`komponente.md`](komponente.md).
The brief below remains for a new design or larger changes.

## What you need

| What | Who makes it | Note |
|---|---|---|
| 10 background images (480 × 320) and 7 icons, PNG without transparency | Claude Design → `render_png.py` | `main`, `settings`, `numpad`, `wifi`, `history`, each `_0` and `_1`, plus the status icons (image IDs 0–16) |
| Component table (x, y, w, h, font, colours) | Claude Design | you enter the attributes in the Nextion Editor from it |
| Palette (hex + RGB565 decimal) | Claude Design | in the Nextion you enter colours as an RGB565 number |
| Fonts `.zi` (0 = 24 px, 1 = 16 px, 2 = 16 px Regular, 3 = 40 px) | you, in the Nextion Editor (*Tools → Font Generator*, at least 16 px) | from the **Inter Medium** font, encoding **utf-8**, characters in [`komponente.md`](komponente.md) |
| Nextion Editor (Windows, free) | – | new project for NX4832K035_011 (R or C depending on your model), *Horizontal* |
| Transferring the `.tft` | – | microSD card (easiest) or USB-TTL 5 V |

**Why this way:** the Enhanced series (K) **has no transparency**. Icons, labels and button frames are therefore
drawn into the full-screen background. Buttons use *crop image*: in the normal state they show a crop from
`_0`, and when pressed a crop of the same rectangle from `_1`. The Nextion draws dynamic texts with its own
font on a solid-colour area (`sta = solid color`, `bco` = colour of the area), so no images need to be cut for them.

**Icons:** Material Design Icons (Pictogrammers) or Google Material Symbols. Both are under Apache 2.0,
so both are also suitable for publishing on GitHub (include the licence and the attribution in the repository). Because
the icons are drawn into the background, you do not need an icon font on the display.

**Font:** for publishing as open source, do not use system fonts (Arial, Segoe UI), because they are proprietary.
Inter is under SIL OFL 1.1; include `OFL.txt` in the repository.

## Procedure

1. On claude.ai, open Claude Design and paste the **brief** below (everything between the two lines).
2. When you like the design: *Export → Handoff to Claude Code* into this project (or *Standalone HTML* /
   `.zip` into `firmware/nextion/design/`). Claude Design has no PNG export.
3. `render_png.py` makes the PNGs of exactly 480 × 320 without an alpha channel (see [`komponente.md`](komponente.md)) and
   saves them in `firmware/nextion/img/`. Also check that `_0` and `_1` are identical everywhere outside the buttons.
4. In the Nextion Editor:
   1. Import the images in the order of ID 0–16 (table in [`komponente.md`](komponente.md)).
   2. Create the fonts and the pages `main` (0), `settings` (1), `numpad` (2), `wifi` (3) and `history` (4). The page background is `sta = image`, `pic` per the table.
   3. Add the components **in the order of their IDs** (they get their ID in the order they are added). Coordinates and colours are in [`komponente.md`](komponente.md).
   4. Buttons: `sta = crop image`, `picc` = page background, `picc2` = pressed, text empty. Toggles: `picc0` / `picc1`.
   5. Paste the keyboard script into the numbers (`nIr` …) and set `vscope = global` on them (all in `komponente.md`).
   6. Turn on *Send Component ID* on *Touch Release* where the table says so (column *Send ID*). `Program.s` has `bauds=115200`.
   7. *Compile* and load the `.tft`.
5. Save the `.HMI`, the images and the fonts in `firmware/nextion/`.

---

## Brief for Claude Design

```text
Design the user interface for a Nextion NX4832K035 touch display (3.5", 480 × 320 px, landscape)
for a meter of the darkening time of automatic welding helmets (ADF tester per EN 379). The tool is for a workshop,
the interface language is Slovenian. Look: dark theme, clear, large buttons, workshop-technical, no decoration.

TECHNICAL CONSTRAINTS (mandatory)
1. Each screen is an artboard of exactly 480 × 320 CSS px, no scaling, all coordinates integer.
   Each artboard should be its own element <section class="screen" id="NAME" style="width:480px;height:320px">.
2. The display is 16-bit (RGB565): flat colours only. No gradients, shadows, blur, transparency or
   semi-transparent overlays. Thin lines should be aligned to pixels.
3. The display has no transparency. Draw everything static (icons, labels, units, frames, buttons with labels)
   into the background.
4. For each page make TWO full-screen artboards:
   - NAME_0: everything in the normal state (toggle off),
   - NAME_1: all buttons drawn pressed (toggle on).
   NAME_0 and NAME_1 must be identical pixel for pixel everywhere except inside the button rectangles.
   On a press, the display crops the button rectangle from NAME_1.
5. Fields for dynamic text and numbers are an empty solid-colour area in both artboards (no text).
   The display draws the text itself. Show example texts only in an additional artboard NAME_preview.
6. Font: Inter Medium. Dynamic texts will be in Inter 24 px (font 0), 16 px (font 1)
   or 12 px (font 2, less important data). Draw static labels with Inter.
7. Icons: Material Design Icons (Pictogrammers, Apache 2.0) as inline SVG, 24 or 32 px.
   Suggestions: play (measure), swap-horizontal (mode), cog (settings), content-save (save),
   arrow-left (back), crosshairs-gps (calibration), wifi, thermometer, timer-outline (t_s),
   brightness-6 (DIN), led-on (IR current), sine-wave (modulation), percent, repeat, clock-fast (ETS).
8. Buttons at least 56 × 44 px (touch, also with gloves). Spacing between buttons at least 8 px.
9. The display stands next to a dark measuring box: dark background, light areas only where necessary.

FIXED GRAPH COLOURS (set in the firmware, do not change; the rest of the palette should match them)
graph background #000000, grid #212021, axis labels #848684, curve #FFFF00 (yellow),
vertical time markers #00FFFF (cyan).
For each palette colour give hex and RGB565 decimal: (R>>3)<<11 | (G>>2)<<5 | (B>>3).

PAGE 0 "main" (artboards main_0, main_1, main_preview)
- The graph area x 0–479, y 120–319 must be completely black (#000000) and empty in main_0 and main_1.
  The microcontroller draws the graph with axes and labels.
- All components are in the band y 0–119:
  | name     | type   | ID | content / longest example |
  | tStat    | text   | 1 | status: "Ready" ("Pripravljen"), "Measuring 3/8" ("Merim 3/8"), "Calibrated: no helmet 123.4 µA" ("Kalibrirano: brez maske 123,4 µA") |
  | tTs      | text   | 2 | "t_s 2.3 ± 0.1 µs" (main result) |
  | t3x      | text   | 3 | "3× dark 45.6 ± 1.2 µs" ("3× temno 45,6 ± 1,2 µs") |
  | tDin     | text   | 4 | "DIN 3.0 → 11.2" or "ΔDIN 8.2 (not calibrated)" ("ΔDIN 8,2 (brez kalibracije)") |
  | tTemp    | text   | 5 | "Cassette 23.4 °C  ambient 22.1 °C 45 %" ("Kaseta 23,4 °C  okolica 22,1 °C 45 %") (less important, may be 16 px) |
  | bMeasure | button | 6 | start a measurement – the most prominent button |
  | bMode    | button | 7 | change the mode |
  | bSet     | button | 8 | settings (may be just an icon) |
  | tMode    | text   | 9 | mode name: "Darkening" ("Zatemnitev"), "Opening" ("Odpiranje"), "Sensitivity threshold" ("Prag občutljivosti") |
  In the "Opening" and "Threshold" ("Prag") modes, the fields tTs/t3x/tDin show e.g. "50 % after 12.3 ms" ("50 % po 12,3 ms"),
  "Threshold 85.0 mA" ("Prag 85,0 mA").

PAGE 1 "settings" (artboards settings_0, settings_1, settings_preview)
  | name   | type      | ID | content |
  | nIr    | number    | 1 | IR LED current, 0–300, unit mA |
  | nHz    | number    | 2 | IR modulation frequency, 0–20000 Hz (0 = steady) |
  | nDuty  | number    | 3 | duty cycle, 5–95 % |
  | nReps  | number    | 4 | number of repetitions, 1–16 |
  | cEts   | toggle    | 5 | "Trigger shift (ETS)" ("Zamik prožilca (ETS)"), off/on |
  | bSave  | button    | 6 | "Save" ("Shrani") (save and back) |
  | bCal   | button    | 7 | "Calibration" ("Kalibracija") (measurement without a helmet) |
  | tWifi  | text      | 8 | up to 60 characters: "WiFi HomeNetwork, 192.168.1.57 (adf-tester.local)" or
  |        |           |   | "WiFi ADF-Tester (password adf-tester), 192.168.4.1" ("WiFi ADF-Tester (geslo adf-tester), 192.168.4.1") – 16 px, in two lines if needed |
  | bBack  | button    | 9 | "Back" ("Nazaj") (without saving) |
  Draw the labels and units next to the numbers into the background. The number fields should look tappable:
  a touch opens the display's numeric keyboard.

HANDOFF
1. Artboards main_0, main_1, main_preview, settings_0, settings_1, settings_preview.
2. Component table (markdown and JSON) for both pages:
   page, name, type, id, x, y, w, h, font (0/1/2), pco (text colour, RGB565 dec),
   bco (area colour, RGB565 dec), xcen (0 left / 1 centre / 2 right), ycen,
   for buttons picc / picc2, for the toggle picc0 / picc1.
   Image IDs: main_0 = 0, main_1 = 1, settings_0 = 2, settings_1 = 3.
3. Palette (name, hex, RGB565 dec) and a list of the icons used (MDI name).
```
