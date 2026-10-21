# Nextion – komponente, slike in pisave

Vrednosti za atribute v Nextion Editorju. Izhajajo iz designa
[ADF tester Nextion UI](https://claude.ai/artifact/3xEUoqQZKfhaFKCnuXnmA1).
Koordinate so v pikslih, barve v RGB565 decimalno (paleta je na dnu).

Slike v `img/` naredi `render_png.py` iz `design/Main.dc.html` in `design/Settings.dc.html` (kopiji s platna).
Za zagon potrebuješ Edge ali Chrome in internet za pisavo Inter:

```
"C:\Program Files\KiCad\10.0\bin\python.exe" firmware\nextion\render_png.py
```

Skripta preveri, da se sliki `_0` in `_1` razlikujeta samo znotraj gumbov, da so polja za besedilo enobarvna
in da je območje grafa črno. Če design na platnu spremeniš, najprej prepiši datoteki v `design/`.

## Slike

| ID | Datoteka | Vsebina |
|---|---|---|
| 0 | `img/main_0.png` | glavni zaslon, normalno |
| 1 | `img/main_1.png` | glavni zaslon, gumbi pritisnjeni |
| 2 | `img/settings_0.png` | nastavitve, normalno, ETS izklopljen |
| 3 | `img/settings_1.png` | nastavitve, gumbi pritisnjeni, ETS vklopljen |

Stran ima `sta = image` in `pic` = 0 (`main`) oziroma 2 (`settings`).

## Pisave

Ustvari jih v *Tools → Font Generator*: pisava **Inter Medium**, kodiranje **utf-8**, z znaki `čšžČŠŽ µ ° ± × → Δ –`.

| ID | Višina | Uporaba |
|---|---|---|
| 0 | 24 px | glavni rezultat, številke v nastavitvah |
| 1 | 16 px | besedila, oznake grafa (ESP32 z `xstr` uporablja pisavo 1) |
| 2 | 12 px | temperatura |

Višina pisave v Nextionu je višina celice. Črke so zato nekoliko manjše kot v predogledu, kjer je Inter v CSS px.

## Stran 0 `main`

Besedila: `sta = solid color`, `bco` = barva ploskve, brez dotika.
Gumbi: `sta = crop image`, `picc = 0`, `picc2 = 1`, `txt` prazen, *Send Component ID* ob *Touch Release*.

| ID | Ime | Tip | x | y | w | h | Pisava | pco | bco | xcen | ycen |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `tStat` | Text | 8 | 86 | 320 | 18 | 1 | 18014 | 4259 | 0 | 1 |
| 2 | `tTs` | Text | 8 | 22 | 320 | 28 | 0 | 63423 | 4259 | 0 | 1 |
| 3 | `t3x` | Text | 8 | 50 | 320 | 18 | 1 | 63423 | 4259 | 0 | 1 |
| 4 | `tDin` | Text | 8 | 68 | 320 | 18 | 1 | 63423 | 4259 | 0 | 1 |
| 5 | `tTemp` | Text | 8 | 104 | 320 | 14 | 2 | 42326 | 4259 | 0 | 1 |
| 6 | `bMeasure` | Button | 340 | 6 | 132 | 56 | – | – | – | – | – |
| 7 | `bMode` | Button | 340 | 68 | 68 | 46 | – | – | – | – | – |
| 8 | `bSet` | Button | 416 | 68 | 56 | 46 | – | – | – | – | – |
| 9 | `tMode` | Text | 8 | 4 | 320 | 18 | 1 | 64832 | 4259 | 0 | 1 |

Graf riše ESP32 na območju x 0–479, y 120–319 (v slikah je črno).

## Stran 1 `settings`

Številke: `sta = solid color`, `key` = vgrajena numerična tipkovnica.
Gumbi: `sta = crop image`, `picc = 2`, `picc2 = 3`, `txt` prazen. Preklopnik `cEts`: `sta = crop image`, `picc0 = 2`, `picc1 = 3`.
Pri gumbih in preklopniku vklopi *Send Component ID* ob *Touch Release*.

| ID | Ime | Tip | x | y | w | h | Pisava | pco | bco | xcen | ycen |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `nIr` | Number | 148 | 68 | 76 | 32 | 0 | 63423 | 8518 | 2 | 1 |
| 2 | `nHz` | Number | 384 | 68 | 76 | 32 | 0 | 63423 | 8518 | 2 | 1 |
| 3 | `nDuty` | Number | 148 | 126 | 76 | 32 | 0 | 63423 | 8518 | 2 | 1 |
| 4 | `nReps` | Number | 384 | 126 | 76 | 32 | 0 | 63423 | 8518 | 2 | 1 |
| 5 | `cEts` | Dual-state button | 384 | 176 | 84 | 44 | – | – | – | – | – |
| 6 | `bSave` | Button | 244 | 270 | 228 | 44 | – | – | – | – | – |
| 7 | `bCal` | Button | 8 | 270 | 228 | 44 | – | – | – | – | – |
| 8 | `tWifi` | Text | 44 | 228 | 428 | 36 | 1 | 42326 | 4259 | 0 | 0 |
| 9 | `bBack` | Button | 8 | 4 | 56 | 44 | – | – | – | – | – |

`tWifi` ima `isbr = 1` (prelom v dve vrstici).

## Paleta

| Ime | Hex | RGB565 |
|---|---|---|
| Ozadje | `#101418` | 4259 |
| Kartica | `#182028` | 6405 |
| Polje za vnos | `#202830` | 8518 |
| Gumb | `#283038` | 10631 |
| Gumb pritisnjen | `#404C58` | 17003 |
| Črta, okvir | `#384450` | 14890 |
| Besedilo | `#F0F4F8` | 63423 |
| Besedilo 2 | `#A0A8B0` | 42326 |
| Poudarek (Meri, Shrani, način) | `#F8A800` | 64832 |
| Poudarek pritisnjen | `#C08000` | 50176 |
| Stanje, ETS vklop | `#40C8F0` | 18014 |
| Graf: ozadje | `#000000` | 0 |
| Graf: mreža | `#212021` | 8452 |
| Graf: oznake osi | `#848684` | 33840 |
| Graf: krivulja | `#FFFF00` | 65504 |
| Graf: oznake časov | `#00FFFF` | 2047 |

Barve vmesnika imajo R in B deljiva z 8 ter G deljiv s 4. Pretvorba v RGB565 je zato točna in se barva `bco` ujema s piksli slike.

Ikone so iz Material Design Icons (Pictogrammers, Apache 2.0): play, swap-horizontal, cog, arrow-left, flash, sine-wave,
percent, repeat, timer-outline, wifi, crosshairs-gps, content-save.
