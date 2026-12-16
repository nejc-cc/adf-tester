[English](komponente.md) | **Slovensko**

# Nextion – komponente, slike in pisave

Vrednosti za atribute v Nextion Editorju. Izhajajo iz designa
[ADF tester Nextion UI](https://claude.ai/artifact/3xEUoqQZKfhaFKCnuXnmA1).
Koordinate so v pikslih, barve v RGB565 decimalno (paleta je na dnu).

Slike v `img/` naredi `render_png.py` iz `design/*.dc.html` (kopije s platna).
Za zagon potrebuješ Edge ali Chrome in internet za pisavo Inter:

```
"C:\Program Files\KiCad\10.0\bin\python.exe" firmware\nextion\render_png.py
```

Skripta preveri, da se sliki `_0` in `_1` razlikujeta samo znotraj gumbov, da so polja za besedilo enobarvna
in da je območje grafa črno. Če design na platnu spremeniš, najprej prepiši datoteke v `design/`.

**HMI brez klikanja:** `spec.json` opisuje cel projekt (slike, pisave, `Program.s`, vse strani in komponente iz
spodnjih tabel). Generator `B:\Claude\Nextion HMI generator` iz njega zgradi `adf_tester_gen.HMI`; za osnovo
(model zaslona, orientacijo) vzame `adf_tester.HMI`, ki ga ne spremeni:

```
cd "B:\Claude\Nextion HMI generator"
python -X utf8 -m nextion_hmi build B:\Claude\ADF_tester\firmware\nextion\spec.json
```

Nato projekt odpri v Nextion Editorju, *Compile* in *File → TFT file output*. `.tft` naložiš s spletno stranjo
(Nastavitve → Posodobitve) ali z `python upload_tft.py <datoteka.tft ali URL> --host adf-tester.local`.

## Strani in slike

Strani morajo biti v tem vrstnem redu, ker ESP32 uporablja njihove številke.

| Stran | Ime | Ozadje (`pic`) | Pritisnjeno | Kaj |
|---|---|---|---|---|
| 0 | `main` | 0 `img/main_0.png` | 1 `img/main_1.png` | rezultati in graf |
| 1 | `settings` | 2 `img/settings_0.png` | 3 `img/settings_1.png` | parametri meritve (ETS v `_1` vklopljen) |
| 2 | `numpad` | 4 `img/numpad_0.png` | 5 `img/numpad_1.png` | numerična tipkovnica, deluje brez ESP32 |
| 3 | `wifi` | 6 `img/wifi_0.png` | 7 `img/wifi_1.png` | stanje WiFi in QR kodi (dostopna točka v `_1` vklopljena) |
| 4 | `history` | 8 `img/history_0.png` | 9 `img/history_1.png` | zadnjih 5 meritev |
| 5 | `mask` | 17 `img/mask_0.png` | 18 `img/mask_1.png` | profil maske, znano svetlo stanje, nastavljena stopnja |
| 6 | `profiles` | 19 `img/profiles_0.png` | 20 `img/profiles_1.png` | seznam profilov mask ali korak čarovnika, 6 na zaslon |
| 7 | `kbd` | 21 `img/keyboard_0.png` | 22 `img/keyboard_1.png` | tipkovnica čarovnika (črke, števke, `- / * .`) |

Male slike (komponente Picture na strani `main`; ESP32 jim menja `pic`):

| ID | Datoteka | Pomen |
|---|---|---|
| 10 | `img/ic_wifi.png` | povezan v domače omrežje |
| 11 | `img/ic_ap.png` | dostopna točka vklopljena |
| 12 | `img/ic_wifioff.png` | brez omrežja |
| 13 | `img/ic_pico.png` | Pico se odziva |
| 14 | `img/ic_picooff.png` | Pico se ne odziva |
| 15 | `img/ic_ok.png` | t_s ustreza meji |
| 16 | `img/ic_fail.png` | t_s ne ustreza meji |

Slike uvozi v vrstnem redu ID 0–22 (ozadja strani `mask`, `profiles` in `kbd` so za ikonami, da se ID-ji ostalih ne
premaknejo).
Vsaka stran ima `sta = image` in `pic` iz tabele.
Gumbi imajo `sta = crop image`, `picc` = ozadje strani, `picc2` = pritisnjeno, `txt` prazen (razen vrstic
`r0`–`r5` na strani `profiles`, kjer ESP32 piše ime profila).
Preklopniki (dual-state) imajo `picc0` = ozadje, `picc1` = pritisnjeno.

### Jezik zaslona

Zgornja tabela našteje slovenske slike (napisi, kot so v `design/*.dc.html`). Angleške, `img/<ime>_en.png`, so za njimi
kot ID 23–38 v istem vrstnem redu: `main_0_en` 23, `main_1_en` 24, `settings` 25/26, `numpad` 27/28, `wifi` 29/30,
`history` 31/32, `mask` 33/34, `profiles` 35/36, `keyboard` 37/38. `render_png.py` nariše oba kompleta; angleški napisi
so v njegovem slovarju `EN`.

Jezik je globalna spremenljivka `main.vLang` (1 = angleško, privzeto; 0 = slovensko). Dogodek preinit vsake strani ob
`vLang` = 1 nastavi angleško sliko strani ter `picc`/`picc2` njenih gumbov (besedilna polja ostanejo na slovenskem
izrezu, ozadje je enako). Naslov in namig številčnice, ki ju nastavi stran `settings`, ter besedilo `tJoinOff` na strani
`wifi` prav tako sledijo `vLang`. ESP32 pošlje `main.vLang.val=…` po zagonu zaslona in ob spremembi jezika na spletni
strani (Nastavitve → Zaslon) ter nato znova odpre trenutno stran.

## Pisave

Ustvari jih v *Tools → Font Generator*. Pisava mora biti nameščena v Windows.
Font Generator zna višine od 16 px naprej, zato je pisava 2 enako visoka kot pisava 1, le tanjša.

| ID | Višina | Pisava | Kodiranje | Uporaba |
|---|---|---|---|---|
| 0 | 24 px | Inter Medium | utf-8 | glavni rezultat, številke v nastavitvah |
| 1 | 16 px | Inter Medium | utf-8 | besedila, oznake grafa (ESP32 z `xstr` uporablja pisavo 1) |
| 2 | 16 px | Inter Regular | utf-8 | temperatura, namigi |
| 3 | 40 px | Inter Medium | ascii | številka na tipkovnici (samo števke) |

Kodiranje projekta nastavi na **utf-8** (*Device*, zavihek *Display*, *Character Encoding*; privzeto je iso-8859-1).

Pisave 0–2 potrebujejo vse znake ASCII 32–126 in še `° ± µ · × č š ž Č Š Ž Δ – → ≤`.
Seznam je zbran iz vseh besedil v `esp32/src/ui.cpp`, sporočil Pica (`pico/src`) in skript na zaslonu.
Pri utf-8 v Font Generatorju izbereš podmnožice znakov (povezava z jeziki na dnu okna); izberi take,
ki pokrijejo latinico z dodatki, grščino (Δ), ločila (–), puščice (→) in matematične znake (≤).
Brez znaka v pisavi zaslon na njegovem mestu ne izriše ničesar.
Višina pisave v Nextionu je višina celice. Črke so zato nekoliko manjše kot v predogledu, kjer je Inter v CSS px.

## Kako brati tabele komponent

- Stolpci so v istem vrstnem redu kot atributi v Nextion Editorju (`bco` je pred `pco`). Komponente dodajaj
  od zgoraj navzdol, ker dobijo ID po vrstnem redu dodajanja.
- `objname` mora biti točno tak kot v tabeli, ker ESP32 piše v komponente po imenu.
- `vscope = global` imajo samo komponente, v katere piše druga stran (`settings` ↔ `numpad`). Strani `main`,
  `wifi` in `history` ESP32 napolni vsakič, ko jih odpre, zato so lokalne.
- `picc`: pri gumbih `picc` / `picc2`, pri preklopnikih (Dual-state button) `picc0` / `picc1`, pri sliki (Picture) `pic`.
- `txt_maxl`: privzetih 10 je premalo. Vrednosti imajo rezervo, ker šumniki, `µ`, `°`, `±`, `·`, `→` in `–`
  zasedejo po več bajtov.
- *Send ID*: v zavihku *Touch Release Event* vklopi *Send Component ID*.
- `–` pomeni, da komponenta tega atributa nima ali da ostane privzet.
- Atributi, ki jih ni v tabeli, ostanejo privzeti: `style = flat`, `key = None`, `pw = Character`, `spax = spay = 0`,
  `txt` prazen (razen `tJoinOff`), pri številkah `format = decimal`, `lenth = 0`, `val = 0`.

## Stran 0 `main`

Dotik grafa (`hGraph`) zamenja pogled: prehod / cel zajem.
*Preinitialize Event* strani: `vis pVerdict,0`.

| Tip | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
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

`bWiz` (»Nova«) začne čarovnika (glej stran 6 in 7).

Graf riše ESP32 na območju x 0–479, y 120–319 (v slikah je črno).

## Stran 1 `settings`

Tipkovnica je svoja stran. Ob vrnitvi se stran `settings` naloži znova, zato so številke, `cEts` in `tWifi`
globalne, sicer bi izgubile vrednosti. Dotik vrstice `tWifi` odpre stran `wifi`.
Številke imajo `key` prazen (vgrajene tipkovnice ne uporabljamo) in skripto spodaj.

| Tip | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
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

`tWifi` ima `isbr = True`, da gredo dolga imena omrežij v drugo vrstico. `bMask` odpre stran `mask`.
`nLim` je meja t_s za oceno „ustreza / ne ustreza“ v µs; 0 oceno izklopi. Hrani jo ESP32.

*Touch Release* številke `nIr` (druge enako, s svojimi vrednostmi iz tabele pod kodo):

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

| Številka | `kSrc` | `kMin` | `kMax` | `kTitle` | `kHint` |
|---|---|---|---|---|---|
| `nIr` | 1 | 0 | 300 | `Tok IR` | `mA, 0–300` |
| `nHz` | 2 | 0 | 20000 | `Utripanje` | `Hz, 0 = trajno, do 20000` |
| `nDuty` | 3 | 5 | 95 | `Vklop` | `% časa, 5–95` |
| `nReps` | 4 | 1 | 16 | `Ponovitve` | `1–16` |
| `nLim` | 5 | 0 | 99999 | `Meja t_s` | `µs, 0 = brez ocene` |

## Stran 2 `numpad`

Vnos poteka samo na zaslonu; vrednost gre v ESP32 šele ob *Shrani* na strani `settings`.
Globalne komponente nastavi stran `settings` pred preklopom. Nobena komponenta na tej strani ne pošilja ID-ja.

| Tip | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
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

*Touch Release* tipke `b1` (druge števke enako, s svojo števko):

```
kDig.val=1
click hAdd,1
```

*Touch Press* vroče točke `hAdd` (prvi pritisk zamenja staro vrednost, največ pet števk):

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

`bOk` (omeji na dovoljeno območje in vpiše nazaj):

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

## Stran 3 `wifi`

Vsebino polni ESP32 (po imenih komponent), ko je stran odprta, in jo osveži ob vsaki spremembi stanja.
ESP32 prepozna `bBack` in `cAp` po ID-ju 1 in 2. QR kodi imata `txt_maxl` 64 (serija K zmore do 192 znakov).

| Tip | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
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

`tJoinOff.txt` = `Dostopna točka je izklopljena`; ESP32 ga pokaže namesto `qJoin`, ko je dostopna točka izklopljena.
`qJoin` vsebuje `WIFI:T:WPA;S:ADF-Tester;P:adf-tester;;` (samo dostopna točka naprave, nikoli domače geslo),
`qWeb` pa `http://<IP>/`.

## Stran 4 `history`

Zadnjih 5 meritev, najnovejša zgoraj. Vsebino polni ESP32 iz shranjenih meritev.
Dotik vrstice odpre meritev na glavnem zaslonu (rezultat in graf), `bBack` se vrne brez izbire.

| Tip | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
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

## Stran 5 `mask`

Odpre jo `bMask` na strani `settings`. Vse vrednosti piše ESP32 (enaki podatki kot okvir Maska v spletnem vmesniku);
spremembe veljajo takoj za naslednje meritve.

| Tip | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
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

- `hList` (cel okvir s profilom, ikona seznama desno) odpre stran `profiles`. Je zadnja komponenta, da leži nad
  `tProf` in `tInfo`.
- `bPrev` / `bNext` krožita po shranjenih profilih in »brez profila«; profil prepiše proizvajalca, model, artikel,
  svetlo stanje in mejo t_s, serijska številka in opomba ostaneta.
- Svetlo stanje: –, 1,5, 1,7, 2,0, 2,5 … 5,0 (– = iz kalibracije). Nastavljena stopnja: –, 3 … 14 po 0,5.
- `bClear` pobriše vse podatke o maski.

## Stran 6 `profiles`

Odpre jo `hList` na strani `mask`. Prvi vnos je »brez profila«, nato shranjeni profili v vrstnem redu iz
`/cfg/profiles.json`; zaslon se odpre na strani, kjer je trenutna maska, njeno vrstico ESP32 obarva s poudarkom.

| Tip | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Button | 1 | `bBack` | local | crop image | – | 19 / 20 | – | – | – | – | – | – | 8 | 4 | 56 | 44 | ✓ |
| Button | 2 | `bUp` | local | crop image | – | 19 / 20 | – | – | – | – | – | – | 352 | 4 | 56 | 44 | ✓ |
| Button | 3 | `bDn` | local | crop image | – | 19 / 20 | – | – | – | – | – | – | 416 | 4 | 56 | 44 | ✓ |
| Text | 4 | `tPage` | local | solid color | 2 | – | 4259 | 42326 | Right | Center | 12 | False | 240 | 16 | 104 | 20 | – |
| Button | 5–10 | `r0`–`r5` | local | crop image | 1 | 19 / 20 | – | 63423 | Left | Center | 60 | False | 8 | 57 + 43·i | 464 | 40 | ✓ |
| Text | 11 | `tTitle` | local | solid color | 1 | – | 4259 | 63423 | Left | Center | 40 | False | 72 | 4 | 164 | 44 | – |

- Vrstica izbere profil (kot `bPrev`/`bNext`) in se vrne na stran `mask`; `bBack` se vrne brez spremembe.
- Gumb nima odmika besedila, zato ESP32 pred ime doda tri presledke. Prazne vrstice na zadnjem zaslonu ne naredijo nič.
- `tTitle` piše ESP32: »Profil maske« ali korak čarovnika (»1/7 Proizvajalec« … »7/7 Rezultat«). V čarovniku so
  vrstice proizvajalci, modeli, stopnje, priprava in rezultat; poudarjene (64832) so izbrana vrednost in dejanja,
  rezultat je zelen (20047) ali rdeč (62090).

## Stran 7 `kbd`

Tipkovnica čarovnika (serijska številka, stranka, proizvajalec in model, ki ga ni med profili). Tipke pišejo v `kIn`
same, brez ESP32 (*Touch Release* `kIn.txt+="Q"`, presledek `kIn.txt+=" "`, `kBks` `kIn.txt-=1`, `kClr`
`kIn.txt=""`). Ob `bOk` ESP32 prebere `get kIn.txt` (odgovor `0x70`); `bCancel` gre korak nazaj.
`kTitle` in začetno vrednost `kIn` piše ESP32.

| Tip | ID | objname | vscope | sta | font | picc | bco | pco | xcen | ycen | txt_maxl | isbr | x | y | w | h | Send ID |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Button | 1 | `bCancel` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 8 | 4 | 56 | 44 | ✓ |
| Button | 2 | `bOk` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 408 | 4 | 64 | 44 | ✓ |
| Text | 3 | `kTitle` | local | solid color | 1 | – | 4259 | 63423 | Left | Center | 40 | False | 72 | 4 | 328 | 44 | – |
| Text | 4 | `kIn` | local | solid color | 0 | – | 8518 | 63423 | Left | Center | 48 | False | 16 | 58 | 448 | 34 | – |
| Button | 5–44 | `d1`…`d0`, `kQ`…`kP`, `kA`…`kL`, `kMinus`, `kZ`…`kM`, `kSlash`, `kStar`, `kDot` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 6 + 47·i | 102 + 44·vrsta | 44 | 40 | – |
| Button | 45 | `kSpace` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 6 | 278 | 279 | 40 | – |
| Button | 46 | `kBks` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 288 | 278 | 91 | 40 | – |
| Button | 47 | `kClr` | local | crop image | – | 21 / 22 | – | – | – | – | – | – | 382 | 278 | 91 | 40 | – |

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
| Stanje, vklopljen preklopnik | `#40C8F0` | 18014 |
| Ustreza | `#48C878` | 20047 |
| Ne ustreza, napaka | `#F05050` | 62090 |
| Graf: ozadje | `#000000` | 0 |
| Graf: mreža | `#212021` | 8452 |
| Graf: oznake osi | `#848684` | 33840 |
| Graf: krivulja | `#FFFF00` | 65504 |
| Graf: oznake časov | `#00FFFF` | 2047 |

Barve vmesnika imajo R in B deljiva z 8 ter G deljiv s 4. Pretvorba v RGB565 je zato točna in se barva `bco` ujema s piksli slike.

Ikone so iz Material Design Icons (Pictogrammers, Apache 2.0): play, swap-horizontal, cog, arrow-left, flash, sine-wave,
percent, repeat, timer-outline, wifi, crosshairs-gps, content-save, chevron-right, check, close, backspace-outline,
history, access-point, wifi-off, chip, check-bold, close-thick, flag-checkered, clipboard-check-outline.
