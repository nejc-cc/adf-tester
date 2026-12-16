**English** | [Slovensko](komponente.sl.md)

# Nextion – components, images and fonts

Values for the attributes in the Nextion Editor. They come from the design
[ADF tester Nextion UI](https://claude.ai/artifact/3xEUoqQZKfhaFKCnuXnmA1).
Coordinates are in pixels, colours in RGB565 decimal (the palette is at the bottom).

`render_png.py` makes the images in `img/` from `design/*.dc.html` (copies from the canvas).
To run it you need Edge or Chrome and internet access for the Inter font:

```
"C:\Program Files\KiCad\10.0\bin\python.exe" firmware\nextion\render_png.py
```

The script checks that the images `_0` and `_1` differ only inside the buttons, that the text fields are a single colour
and that the graph area is black. If you change the design on the canvas, first overwrite the files in `design/`.

**HMI without clicking:** `spec.json` describes the whole project (images, fonts, `Program.s`, all pages and components from
the tables below). The generator `B:\Claude\Nextion HMI generator` builds `adf_tester_gen.HMI` from it; as the base
(display model, orientation) it takes `adf_tester.HMI`, which it does not change:

```
cd "B:\Claude\Nextion HMI generator"
python -X utf8 -m nextion_hmi build B:\Claude\ADF_tester\firmware\nextion\spec.json
```

Then open the project in the Nextion Editor, *Compile* and *File → TFT file output*. You load the `.tft` through the web page
(Settings → Updates) or with `python upload_tft.py <file.tft or URL> --host adf-tester.local`.

## Pages and images

The pages must be in this order, because the ESP32 uses their numbers.

| Page | Name | Background (`pic`) | Pressed | What |
|---|---|---|---|---|
| 0 | `main` | 0 `img/main_0.png` | 1 `img/main_1.png` | results and graph |
| 1 | `settings` | 2 `img/settings_0.png` | 3 `img/settings_1.png` | measurement parameters (ETS on in `_1`) |
| 2 | `numpad` | 4 `img/numpad_0.png` | 5 `img/numpad_1.png` | numeric keyboard, works without the ESP32 |
| 3 | `wifi` | 6 `img/wifi_0.png` | 7 `img/wifi_1.png` | WiFi status and QR codes (access point on in `_1`) |
| 4 | `history` | 8 `img/history_0.png` | 9 `img/history_1.png` | last 5 measurements |
| 5 | `mask` | 17 `img/mask_0.png` | 18 `img/mask_1.png` | helmet profile, known light state, shade set |
| 6 | `profiles` | 19 `img/profiles_0.png` | 20 `img/profiles_1.png` | list of helmet profiles or a wizard step, 6 per screen |
| 7 | `kbd` | 21 `img/keyboard_0.png` | 22 `img/keyboard_1.png` | wizard keyboard (letters, digits, `- / * .`) |

Small images (Picture components on the `main` page; the ESP32 changes their `pic`):

| ID | File | Meaning |
|---|---|---|
| 10 | `img/ic_wifi.png` | connected to the home network |
| 11 | `img/ic_ap.png` | access point on |
| 12 | `img/ic_wifioff.png` | no network |
| 13 | `img/ic_pico.png` | Pico responds |
| 14 | `img/ic_picooff.png` | Pico does not respond |
| 15 | `img/ic_ok.png` | t_s meets the limit |
| 16 | `img/ic_fail.png` | t_s does not meet the limit |

Import the images in the order of ID 0–22 (the backgrounds of the pages `mask`, `profiles` and `kbd` come after the icons,
so that the IDs of the others do not shift).
Every page has `sta = image` and `pic` from the table.
Buttons have `sta = crop image`, `picc` = page background, `picc2` = pressed, `txt` empty (except the rows
`r0`–`r5` on the `profiles` page, where the ESP32 writes the profile name).
Toggles (dual-state) have `picc0` = background, `picc1` = pressed.

### Display language

The table above lists the Slovenian pictures (the labels as written in `design/*.dc.html`). The English ones,
`img/<name>_en.png`, follow them as IDs 23–38 in the same order: `main_0_en` 23, `main_1_en` 24, `settings` 25/26,
`numpad` 27/28, `wifi` 29/30, `history` 31/32, `mask` 33/34, `profiles` 35/36, `keyboard` 37/38. `render_png.py` draws
both sets; the English labels are its `EN` dictionary.

The language is the global variable `main.vLang` (1 = English, the default; 0 = Slovenian). The preinit event of every
page sets the English page picture and the `picc`/`picc2` of its buttons when `vLang` is 1 (text fields keep the
Slovenian crop, their background is the same). The numpad title and hint set by the `settings` page and the text
`tJoinOff` on the `wifi` page also follow `vLang`. The ESP32 sends `main.vLang.val=…` after the display starts and
when the language is changed on the web page (Settings → Display), and then opens the current page again.

## Fonts

Create them in *Tools → Font Generator*. The font must be installed in Windows.
The Font Generator can do heights from 16 px up, so font 2 is as tall as font 1, only thinner.

| ID | Height | Font | Encoding | Use |
|---|---|---|---|---|
| 0 | 24 px | Inter Medium | utf-8 | main result, numbers in the settings |
| 1 | 16 px | Inter Medium | utf-8 | texts, graph labels (the ESP32 uses font 1 with `xstr`) |
| 2 | 16 px | Inter Regular | utf-8 | temperature, hints |
| 3 | 40 px | Inter Medium | ascii | number on the keyboard (digits only) |

Set the project encoding to **utf-8** (*Device*, tab *Display*, *Character Encoding*; the default is iso-8859-1).

Fonts 0–2 need all ASCII characters 32–126 plus `° ± µ · × č š ž Č Š Ž Δ – → ≤`.
The list is collected from all texts in `esp32/src/ui.cpp`, the Pico's messages (`pico/src`) and the scripts on the display.
With utf-8 you choose character subsets in the Font Generator (the link with languages at the bottom of the window); choose
ones that cover Latin with extensions, Greek (Δ), punctuation (–), arrows (→) and mathematical symbols (≤).
If a character is missing from the font, the display draws nothing in its place.
The font height in the Nextion is the cell height. The letters are therefore somewhat smaller than in the preview,
where Inter is in CSS px.

## How to read the component tables

- The columns are in the same order as the attributes in the Nextion Editor (`bco` comes before `pco`). Add the components
  from top to bottom, because they get their ID in the order they are added.
- `objname` must be exactly as in the table, because the ESP32 writes to the components by name.
- Only components that another page writes to have `vscope = global` (`settings` ↔ `numpad`). The ESP32 fills the pages
  `main`, `wifi` and `history` every time it opens them, so they are local.
- `picc`: for buttons `picc` / `picc2`, for toggles (Dual-state button) `picc0` / `picc1`, for an image (Picture) `pic`.
- `txt_maxl`: the default 10 is too little. The values have a margin, because the letters č, š, ž, `µ`, `°`, `±`, `·`, `→`
  and `–` take several bytes each.
- *Send ID*: in the *Touch Release Event* tab, turn on *Send Component ID*.
- `–` means that the component does not have this attribute or that it stays at the default.
- Attributes that are not in the table stay at their defaults: `style = flat`, `key = None`, `pw = Character`,
  `spax = spay = 0`, `txt` empty (except `tJoinOff`), for numbers `format = decimal`, `lenth = 0`, `val = 0`.

## Page 0 `main`

Touching the graph (`hGraph`) switches the view: transition / full capture.
*Preinitialize Event* of the page: `vis pVerdict,0`.

| Type | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Text | 1 | `tStat` | local | solid color | 1 | – | 4259 | 18014 | Left | Center | 80 | False | 8 | 86 | 292 | 17 | – |
| Text | 2 | `tTs` | local | solid color | 0 | – | 4259 | 63423 | Left | Center | 32 | False | 8 | 22 | 262 | 28 | – |
| Text | 3 | `t3x` | local | solid color | 1 | – | 4259 | 63423 | Left | Center | 50 | False | 8 | 50 | 292 | 18 | – |
| Text | 4 | `tDin` | local | solid color | 1 | – | 4259 | 63423 | Left | Center | 40 | False | 8 | 68 | 292 | 18 | – |
| Text | 5 | `tTemp` | local | solid color | 2 | – | 4259 | 42326 | Left | Center | 50 | False | 8 | 103 | 292 | 16 | – |
| Button | 6 | `bMeasure` | local | crop image | – | 0 / 1 | – | – | – | – | – | – | 312 | 6 | 104 | 56 | ✓ |
| Button | 7 | `bMode` | local | crop image | – | 0 / 1 | – | – | – | – | – | – | 312 | 68 | 48 | 46 | ✓ |
| Button | 8 | `bSet` | local | crop image | – | 0 / 1 | – | – | – | – | – | – | 424 | 68 | 48 | 46 | ✓ |
| Text | 9 | `tMode` | local | solid color | 1 | – | 4259 | 64832 | Left | Center | 24 | False | 8 | 4 | 240 | 18 | – |
| Button | 10 | `bHist` | local | crop image | – | 0 / 1 | – | – | – | – | – | – | 368 | 68 | 48 | 46 | ✓ |
| Picture | 11 | `pWifi` | local | – | – | pic 12 | – | – | – | – | – | – | 256 | 3 | 20 | 20 | – |
| Picture | 12 | `pPico` | local | – | – | pic 14 | – | – | – | – | – | – | 280 | 3 | 20 | 20 | – |
| Picture | 13 | `pVerdict` | local | – | – | pic 15 | – | – | – | – | – | – | 274 | 23 | 26 | 26 | – |
| Hotspot | 14 | `hGraph` | local | – | – | – | – | – | – | – | – | – | 0 | 120 | 480 | 200 | ✓ |
| Button | 15 | `bWiz` | local | crop image | – | 0 / 1 | – | – | – | – | – | – | 424 | 6 | 48 | 56 | ✓ |

`bWiz` ("New" (»Nova«)) starts the wizard (see pages 6 and 7).

The ESP32 draws the graph in the area x 0–479, y 120–319 (it is black in the images).

## Page 1 `settings`

The keyboard is a page of its own. On return the `settings` page loads again, so the numbers, `cEts` and `tWifi`
are global, otherwise they would lose their values. Touching the `tWifi` line opens the `wifi` page.
The numbers have `key` empty (we do not use the built-in keyboard) and the script below.

| Type | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Number | 1 | `nIr` | global | solid color | 0 | – | 8518 | 63423 | Right | Center | – | False | 148 | 68 | 76 | 32 | – |
| Number | 2 | `nHz` | global | solid color | 0 | – | 8518 | 63423 | Right | Center | – | False | 384 | 68 | 76 | 32 | – |
| Number | 3 | `nDuty` | global | solid color | 0 | – | 8518 | 63423 | Right | Center | – | False | 148 | 126 | 76 | 32 | – |
| Number | 4 | `nReps` | global | solid color | 0 | – | 8518 | 63423 | Right | Center | – | False | 384 | 126 | 76 | 32 | – |
| Dual-state button | 5 | `cEts` | global | crop image | – | 2 / 3 | – | – | – | – | – | – | 148 | 176 | 84 | 44 | ✓ |
| Button | 6 | `bSave` | local | crop image | – | 2 / 3 | – | – | – | – | – | – | 244 | 270 | 228 | 44 | ✓ |
| Button | 7 | `bCal` | local | crop image | – | 2 / 3 | – | – | – | – | – | – | 8 | 270 | 228 | 44 | ✓ |
| Text | 8 | `tWifi` | global | solid color | 1 | – | 6405 | 63423 | Left | Center | 80 | True | 42 | 229 | 400 | 34 | ✓ |
| Button | 9 | `bBack` | local | crop image | – | 2 / 3 | – | – | – | – | – | – | 8 | 4 | 56 | 44 | ✓ |
| Number | 10 | `nLim` | global | solid color | 0 | – | 8518 | 63423 | Right | Center | – | False | 384 | 182 | 76 | 32 | – |
| Button | 11 | `bMask` | local | crop image | – | 2 / 3 | – | – | – | – | – | – | 344 | 4 | 128 | 44 | ✓ |

`tWifi` has `isbr = True` so that long network names wrap to a second line. `bMask` opens the `mask` page.
`nLim` is the t_s limit for the "pass / fail" verdict, in µs; 0 turns the verdict off. The ESP32 stores it.

*Touch Release* of the number `nIr` (the others the same, with their own values from the table below the code):

```
numpad.kSrc.val=1
numpad.kMin.val=0
numpad.kMax.val=300
numpad.kTitle.txt="Tok IR"
numpad.kHint.txt="mA, 0–300"
numpad.kShow.val=nIr.val
numpad.kNew.val=1
page numpad
```

| Number | `kSrc` | `kMin` | `kMax` | `kTitle` | `kHint` |
|---|---|---|---|---|---|
| `nIr` | 1 | 0 | 300 | IR current (`Tok IR`) | `mA, 0–300` |
| `nHz` | 2 | 0 | 20000 | Modulation (`Utripanje`) | Hz, 0 = steady, up to 20000 (`Hz, 0 = trajno, do 20000`) |
| `nDuty` | 3 | 5 | 95 | On time (`Vklop`) | % of the time, 5–95 (`% časa, 5–95`) |
| `nReps` | 4 | 1 | 16 | Repetitions (`Ponovitve`) | `1–16` |
| `nLim` | 5 | 0 | 99999 | t_s limit (`Meja t_s`) | µs, 0 = no verdict (`µs, 0 = brez ocene`) |

## Page 2 `numpad`

Input happens only on the display; the value goes to the ESP32 only on *Save* (*Shrani*) on the `settings` page.
The `settings` page sets the global components before switching. No component on this page sends its ID.

| Type | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Text | 1 | `kTitle` | global | solid color | 1 | – | 4259 | 63423 | Left | Center | 20 | False | 8 | 8 | 216 | 20 | – |
| Text | 2 | `kHint` | global | solid color | 2 | – | 4259 | 42326 | Left | Center | 32 | False | 8 | 30 | 216 | 16 | – |
| Number | 3 | `kShow` | global | solid color | 3 | – | 8518 | 63423 | Right | Center | – | False | 16 | 56 | 200 | 96 | – |
| Variable | 4 | `kSrc` | global | Number | – | – | – | – | – | – | – | – | – | – | – | – | – |
| Variable | 5 | `kMin` | global | Number | – | – | – | – | – | – | – | – | – | – | – | – | – |
| Variable | 6 | `kMax` | global | Number | – | – | – | – | – | – | – | – | – | – | – | – | – |
| Variable | 7 | `kNew` | global | Number | – | – | – | – | – | – | – | – | – | – | – | – | – |
| Variable | 8 | `kDig` | local | Number | – | – | – | – | – | – | – | – | – | – | – | – | – |
| Hotspot | 9 | `hAdd` | local | – | – | – | – | – | – | – | – | – | 479 | 319 | 1 | 1 | – |
| Button | 10 | `b1` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 240 | 8 | 72 | 70 | – |
| Button | 11 | `b2` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 320 | 8 | 72 | 70 | – |
| Button | 12 | `b3` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 400 | 8 | 72 | 70 | – |
| Button | 13 | `b4` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 240 | 86 | 72 | 70 | – |
| Button | 14 | `b5` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 320 | 86 | 72 | 70 | – |
| Button | 15 | `b6` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 400 | 86 | 72 | 70 | – |
| Button | 16 | `b7` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 240 | 164 | 72 | 70 | – |
| Button | 17 | `b8` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 320 | 164 | 72 | 70 | – |
| Button | 18 | `b9` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 400 | 164 | 72 | 70 | – |
| Button | 19 | `bClr` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 240 | 242 | 72 | 70 | – |
| Button | 20 | `b0` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 320 | 242 | 72 | 70 | – |
| Button | 21 | `bBks` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 400 | 242 | 72 | 70 | – |
| Button | 22 | `bOk` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 8 | 164 | 216 | 70 | – |
| Button | 23 | `bCancel` | local | crop image | – | 4 / 5 | – | – | – | – | – | – | 8 | 242 | 216 | 70 | – |

*Touch Release* of the key `b1` (the other digits the same, each with its own digit):

```
kDig.val=1
click hAdd,1
```

*Touch Press* of the hotspot `hAdd` (the first press replaces the old value, at most five digits):

```
if(kNew.val==1)
{
  kShow.val=0
  kNew.val=0
}
if(kShow.val<10000)
{
  kShow.val=kShow.val*10+kDig.val
}
```

`bClr`:

```
kShow.val=0
kNew.val=0
```

`bBks`:

```
kShow.val=kShow.val/10
kNew.val=0
```

`bOk` (clamps to the allowed range and writes the value back):

```
if(kShow.val<kMin.val)
{
  kShow.val=kMin.val
}
if(kShow.val>kMax.val)
{
  kShow.val=kMax.val
}
if(kSrc.val==1)
{
  settings.nIr.val=kShow.val
}
if(kSrc.val==2)
{
  settings.nHz.val=kShow.val
}
if(kSrc.val==3)
{
  settings.nDuty.val=kShow.val
}
if(kSrc.val==4)
{
  settings.nReps.val=kShow.val
}
if(kSrc.val==5)
{
  settings.nLim.val=kShow.val
}
page settings
```

`bCancel`:

```
page settings
```

## Page 3 `wifi`

The ESP32 fills the content (by component name) while the page is open, and refreshes it on every change of state.
The ESP32 recognises `bBack` and `cAp` by their IDs 1 and 2. The QR codes have `txt_maxl` 64 (the K series can do up to
192 characters).

| Type | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Button | 1 | `bBack` | local | crop image | – | 6 / 7 | – | – | – | – | – | – | 8 | 4 | 56 | 44 | ✓ |
| Dual-state button | 2 | `cAp` | local | crop image | – | 6 / 7 | – | – | – | – | – | – | 384 | 270 | 84 | 44 | ✓ |
| Text | 3 | `wSsid` | local | solid color | 1 | – | 6405 | 63423 | Left | Center | 40 | False | 16 | 82 | 200 | 18 | – |
| Text | 4 | `wMode` | local | solid color | 1 | – | 6405 | 63423 | Left | Center | 20 | False | 16 | 132 | 200 | 18 | – |
| Text | 5 | `wIp` | local | solid color | 1 | – | 6405 | 63423 | Left | Center | 20 | False | 16 | 182 | 200 | 18 | – |
| Text | 6 | `wHost` | local | solid color | 1 | – | 6405 | 63423 | Left | Center | 20 | False | 16 | 232 | 200 | 18 | – |
| Text | 7 | `wHint` | local | solid color | 2 | – | 4259 | 42326 | Left | Up | 100 | True | 232 | 216 | 240 | 50 | – |
| QRcode | 8 | `qJoin` | local | – | – | – | 63423 | 4259 | – | – | 64 | – | 238 | 64 | 104 | 104 | – |
| QRcode | 9 | `qWeb` | local | – | – | – | 63423 | 4259 | – | – | 64 | – | 362 | 64 | 104 | 104 | – |
| Text | 10 | `tJoinOff` | local | solid color | 2 | – | 63423 | 4259 | Center | Center | 40 | True | 238 | 64 | 104 | 104 | – |

`tJoinOff.txt` = "The access point is off" (`Dostopna točka je izklopljena`); the ESP32 shows it instead of `qJoin` when the
access point is off.
`qJoin` contains `WIFI:T:WPA;S:ADF-Tester;P:adf-tester;;` (only the device's access point, never the home password),
and `qWeb` contains `http://<IP>/`.

## Page 4 `history`

The last 5 measurements, the newest at the top. The ESP32 fills the content from the stored measurements.
Touching a row opens the measurement on the main screen (result and graph); `bBack` returns without a selection.

| Type | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Button | 1 | `bBack` | local | crop image | – | 8 / 9 | – | – | – | – | – | – | 8 | 4 | 56 | 44 | ✓ |
| Text | 2 | `hA0` | local | solid color | 2 | – | 6405 | 42326 | Left | Center | 40 | False | 16 | 64 | 420 | 16 | ✓ |
| Text | 3 | `hB0` | local | solid color | 1 | – | 6405 | 63423 | Left | Center | 48 | False | 16 | 80 | 420 | 20 | ✓ |
| Text | 4 | `hA1` | local | solid color | 2 | – | 6405 | 42326 | Left | Center | 40 | False | 16 | 116 | 420 | 16 | ✓ |
| Text | 5 | `hB1` | local | solid color | 1 | – | 6405 | 63423 | Left | Center | 48 | False | 16 | 132 | 420 | 20 | ✓ |
| Text | 6 | `hA2` | local | solid color | 2 | – | 6405 | 42326 | Left | Center | 40 | False | 16 | 168 | 420 | 16 | ✓ |
| Text | 7 | `hB2` | local | solid color | 1 | – | 6405 | 63423 | Left | Center | 48 | False | 16 | 184 | 420 | 20 | ✓ |
| Text | 8 | `hA3` | local | solid color | 2 | – | 6405 | 42326 | Left | Center | 40 | False | 16 | 220 | 420 | 16 | ✓ |
| Text | 9 | `hB3` | local | solid color | 1 | – | 6405 | 63423 | Left | Center | 48 | False | 16 | 236 | 420 | 20 | ✓ |
| Text | 10 | `hA4` | local | solid color | 2 | – | 6405 | 42326 | Left | Center | 40 | False | 16 | 272 | 420 | 16 | ✓ |
| Text | 11 | `hB4` | local | solid color | 1 | – | 6405 | 63423 | Left | Center | 48 | False | 16 | 288 | 420 | 20 | ✓ |

## Page 5 `mask`

`bMask` on the `settings` page opens it. The ESP32 writes all values (the same data as the Helmet box in the web interface);
changes apply immediately to the next measurements.

| Type | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Button | 1 | `bBack` | local | crop image | – | 17 / 18 | – | – | – | – | – | – | 8 | 4 | 56 | 44 | ✓ |
| Button | 2 | `bPrev` | local | crop image | – | 17 / 18 | – | – | – | – | – | – | 8 | 60 | 56 | 72 | ✓ |
| Button | 3 | `bNext` | local | crop image | – | 17 / 18 | – | – | – | – | – | – | 416 | 60 | 56 | 72 | ✓ |
| Text | 4 | `tProf` | local | solid color | 1 | – | 6405 | 63423 | Left | Center | 48 | False | 80 | 78 | 296 | 20 | – |
| Text | 5 | `tInfo` | local | solid color | 2 | – | 6405 | 42326 | Left | Up | 80 | True | 80 | 100 | 296 | 28 | – |
| Button | 6 | `bLightDn` | local | crop image | – | 17 / 18 | – | – | – | – | – | – | 296 | 146 | 48 | 44 | ✓ |
| Text | 7 | `tLight` | local | solid color | 0 | – | 8518 | 63423 | Center | Center | 8 | False | 354 | 152 | 60 | 32 | – |
| Button | 8 | `bLightUp` | local | crop image | – | 17 / 18 | – | – | – | – | – | – | 420 | 146 | 48 | 44 | ✓ |
| Button | 9 | `bShadeDn` | local | crop image | – | 17 / 18 | – | – | – | – | – | – | 296 | 204 | 48 | 44 | ✓ |
| Text | 10 | `tShade` | local | solid color | 0 | – | 8518 | 63423 | Center | Center | 8 | False | 354 | 210 | 60 | 32 | – |
| Button | 11 | `bShadeUp` | local | crop image | – | 17 / 18 | – | – | – | – | – | – | 420 | 204 | 48 | 44 | ✓ |
| Button | 12 | `bClear` | local | crop image | – | 17 / 18 | – | – | – | – | – | – | 8 | 270 | 228 | 44 | ✓ |
| Hotspot | 13 | `hList` | local | – | – | – | – | – | – | – | – | – | 72 | 58 | 336 | 76 | ✓ |

- `hList` (the whole box with the profile, list icon on the right) opens the `profiles` page. It is the last component, so
  that it lies above `tProf` and `tInfo`.
- `bPrev` / `bNext` cycle through the stored profiles and "no profile" (»brez profila«); a profile overwrites the
  manufacturer, model, article, light state and t_s limit; the serial number and the note stay.
- Light state: –, 1.5, 1.7, 2.0, 2.5 … 5.0 (– = from the calibration). Shade set: –, 3 … 14 in steps of 0.5.
- `bClear` clears all helmet data.

## Page 6 `profiles`

`hList` on the `mask` page opens it. The first entry is "no profile", then the stored profiles in the order from
`/cfg/profiles.json`; the display opens on the page with the current helmet, and the ESP32 colours its row with the accent.

| Type | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Button | 1 | `bBack` | local | crop image | – | 19 / 20 | – | – | – | – | – | – | 8 | 4 | 56 | 44 | ✓ |
| Button | 2 | `bUp` | local | crop image | – | 19 / 20 | – | – | – | – | – | – | 352 | 4 | 56 | 44 | ✓ |
| Button | 3 | `bDn` | local | crop image | – | 19 / 20 | – | – | – | – | – | – | 416 | 4 | 56 | 44 | ✓ |
| Text | 4 | `tPage` | local | solid color | 2 | – | 4259 | 42326 | Right | Center | 12 | False | 240 | 16 | 104 | 20 | – |
| Button | 5–10 | `r0`–`r5` | local | crop image | 1 | 19 / 20 | – | 63423 | Left | Center | 60 | False | 8 | 57 + 43·i | 464 | 40 | ✓ |
| Text | 11 | `tTitle` | local | solid color | 1 | – | 4259 | 63423 | Left | Center | 40 | False | 72 | 4 | 164 | 44 | – |

- A row selects the profile (like `bPrev`/`bNext`) and returns to the `mask` page; `bBack` returns without a change.
- A button has no text indent, so the ESP32 adds three spaces before the name. Empty rows on the last screen do nothing.
- The ESP32 writes `tTitle`: "Helmet profile" (»Profil maske«) or the wizard step ("1/7 Manufacturer" (»1/7 Proizvajalec«) …
  "7/7 Result" (»7/7 Rezultat«)). In the wizard the rows are manufacturers, models, shades, preparation and the result; the
  highlighted ones (64832) are the selected value and the actions, the result is green (20047) or red (62090).

## Page 7 `kbd`

The wizard keyboard (serial number, customer, manufacturer and a model that is not among the profiles). The keys
write to `kIn` by themselves, without the ESP32 (*Touch Release* `kIn.txt+="Q"`, space `kIn.txt+=" "`, `kBks` `kIn.txt-=1`,
`kClr` `kIn.txt=""`). On `bOk` the ESP32 reads `get kIn.txt` (reply `0x70`); `bCancel` goes one step back.
The ESP32 writes `kTitle` and the initial value of `kIn`.

| Type | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Button | 1 | `bCancel` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 8 | 4 | 56 | 44 | ✓ |
| Button | 2 | `bOk` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 408 | 4 | 64 | 44 | ✓ |
| Text | 3 | `kTitle` | local | solid color | 1 | – | 4259 | 63423 | Left | Center | 40 | False | 72 | 4 | 328 | 44 | – |
| Text | 4 | `kIn` | local | solid color | 0 | – | 8518 | 63423 | Left | Center | 48 | False | 16 | 58 | 448 | 34 | – |
| Button | 5–44 | `d1`…`d0`, `kQ`…`kP`, `kA`…`kL`, `kMinus`, `kZ`…`kM`, `kSlash`, `kStar`, `kDot` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 6 + 47·i | 102 + 44·row | 44 | 40 | – |
| Button | 45 | `kSpace` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 6 | 278 | 279 | 40 | – |
| Button | 46 | `kBks` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 288 | 278 | 91 | 40 | – |
| Button | 47 | `kClr` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 382 | 278 | 91 | 40 | – |

## Palette

| Name | Hex | RGB565 |
|---|---|---|
| Background | `#101418` | 4259 |
| Card | `#182028` | 6405 |
| Input field | `#202830` | 8518 |
| Button | `#283038` | 10631 |
| Button pressed | `#404C58` | 17003 |
| Line, frame | `#384450` | 14890 |
| Text | `#F0F4F8` | 63423 |
| Text 2 | `#A0A8B0` | 42326 |
| Accent (Start (Meri), Save, mode) | `#F8A800` | 64832 |
| Accent pressed | `#C08000` | 50176 |
| Status, toggle on | `#40C8F0` | 18014 |
| Pass | `#48C878` | 20047 |
| Fail, error | `#F05050` | 62090 |
| Graph: background | `#000000` | 0 |
| Graph: grid | `#212021` | 8452 |
| Graph: axis labels | `#848684` | 33840 |
| Graph: curve | `#FFFF00` | 65504 |
| Graph: time markers | `#00FFFF` | 2047 |

The interface colours have R and B divisible by 8 and G divisible by 4. The conversion to RGB565 is therefore exact and the
`bco` colour matches the pixels of the image.

The icons are from Material Design Icons (Pictogrammers, Apache 2.0): play, swap-horizontal, cog, arrow-left, flash, sine-wave,
percent, repeat, timer-outline, wifi, crosshairs-gps, content-save, chevron-right, check, close, backspace-outline,
history, access-point, wifi-off, chip, check-bold, close-thick, flag-checkered, clipboard-check-outline.
