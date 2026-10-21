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

## Strani in slike

Strani morajo biti v tem vrstnem redu, ker ESP32 uporablja njihove številke.

| Stran | Ime | Ozadje (`pic`) | Pritisnjeno | Kaj |
|---|---|---|---|---|
| 0 | `main` | 0 `img/main_0.png` | 1 `img/main_1.png` | rezultati in graf |
| 1 | `settings` | 2 `img/settings_0.png` | 3 `img/settings_1.png` | parametri meritve (ETS v `_1` vklopljen) |
| 2 | `numpad` | 4 `img/numpad_0.png` | 5 `img/numpad_1.png` | numerična tipkovnica, deluje brez ESP32 |
| 3 | `wifi` | 6 `img/wifi_0.png` | 7 `img/wifi_1.png` | stanje WiFi in QR kodi (dostopna točka v `_1` vklopljena) |
| 4 | `history` | 8 `img/history_0.png` | 9 `img/history_1.png` | zadnjih 5 meritev |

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

Slike uvozi v vrstnem redu ID 0–16. Vsaka stran ima `sta = image` in `pic` iz tabele.
Gumbi imajo `sta = crop image`, `picc` = ozadje strani, `picc2` = pritisnjeno, `txt` prazen.
Preklopniki (dual-state) imajo `picc0` = ozadje, `picc1` = pritisnjeno.

## Pisave

Ustvari jih v *Tools → Font Generator* iz pisave **Inter Medium**. Pisava mora biti nameščena v Windows.

| ID | Višina | Kodiranje | Uporaba |
|---|---|---|---|
| 0 | 24 px | utf-8 | glavni rezultat, številke v nastavitvah |
| 1 | 16 px | utf-8 | besedila, oznake grafa (ESP32 z `xstr` uporablja pisavo 1) |
| 2 | 12 px | utf-8 | temperatura, namigi |
| 3 | 40 px | ascii | številka na tipkovnici (samo števke) |

Pisave utf-8 morajo vsebovati znake `čšžČŠŽ µ ° ± × → Δ – ·`.
Višina pisave v Nextionu je višina celice. Črke so zato nekoliko manjše kot v predogledu, kjer je Inter v CSS px.

## Stran 0 `main`

Besedila: `sta = solid color`, `bco` = barva ploskve, brez dotika.
*Send Component ID* ob *Touch Release* vklopi pri gumbih in vroči točki `hGraph` (dotik grafa zamenja pogled: prehod / cel zajem).
*Preinitialize Event* strani: `vis pVerdict,0`.

| ID | Ime | Tip | x | y | w | h | Pisava | pco | bco | xcen | ycen |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `tStat` | Text | 8 | 86 | 292 | 18 | 1 | 18014 | 4259 | 0 | 1 |
| 2 | `tTs` | Text | 8 | 22 | 262 | 28 | 0 | 63423 | 4259 | 0 | 1 |
| 3 | `t3x` | Text | 8 | 50 | 292 | 18 | 1 | 63423 | 4259 | 0 | 1 |
| 4 | `tDin` | Text | 8 | 68 | 292 | 18 | 1 | 63423 | 4259 | 0 | 1 |
| 5 | `tTemp` | Text | 8 | 104 | 292 | 14 | 2 | 42326 | 4259 | 0 | 1 |
| 6 | `bMeasure` | Button | 312 | 6 | 160 | 56 | – | – | – | – | – |
| 7 | `bMode` | Button | 312 | 68 | 48 | 46 | – | – | – | – | – |
| 8 | `bSet` | Button | 424 | 68 | 48 | 46 | – | – | – | – | – |
| 9 | `tMode` | Text | 8 | 4 | 240 | 18 | 1 | 64832 | 4259 | 0 | 1 |
| 10 | `bHist` | Button | 368 | 68 | 48 | 46 | – | – | – | – | – |
| 11 | `pWifi` | Picture (`pic` 12) | 256 | 3 | 20 | 20 | – | – | – | – | – |
| 12 | `pPico` | Picture (`pic` 14) | 280 | 3 | 20 | 20 | – | – | – | – | – |
| 13 | `pVerdict` | Picture (`pic` 15) | 274 | 23 | 26 | 26 | – | – | – | – | – |
| 14 | `hGraph` | Hotspot | 0 | 120 | 480 | 200 | – | – | – | – | – |

Graf riše ESP32 na območju x 0–479, y 120–319 (v slikah je črno).

## Stran 1 `settings`

**`nIr`, `nHz`, `nDuty`, `nReps`, `nLim`, `cEts` in `tWifi` imajo `vscope = global`.** Tipkovnica je svoja stran;
ob vrnitvi se stran `settings` naloži znova in lokalne komponente bi izgubile vrednosti.
*Send Component ID* ob *Touch Release* vklopi pri gumbih, `cEts` in `tWifi` (dotik vrstice odpre stran `wifi`).
Številke imajo `key` prazen (vgrajene tipkovnice ne uporabljamo) in skripto spodaj.

| ID | Ime | Tip | x | y | w | h | Pisava | pco | bco | xcen | ycen |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `nIr` | Number | 148 | 68 | 76 | 32 | 0 | 63423 | 8518 | 2 | 1 |
| 2 | `nHz` | Number | 384 | 68 | 76 | 32 | 0 | 63423 | 8518 | 2 | 1 |
| 3 | `nDuty` | Number | 148 | 126 | 76 | 32 | 0 | 63423 | 8518 | 2 | 1 |
| 4 | `nReps` | Number | 384 | 126 | 76 | 32 | 0 | 63423 | 8518 | 2 | 1 |
| 5 | `cEts` | Dual-state button | 148 | 176 | 84 | 44 | – | – | – | – | – |
| 6 | `bSave` | Button | 244 | 270 | 228 | 44 | – | – | – | – | – |
| 7 | `bCal` | Button | 8 | 270 | 228 | 44 | – | – | – | – | – |
| 8 | `tWifi` | Text | 42 | 229 | 400 | 34 | 1 | 63423 | 6405 | 0 | 1 |
| 9 | `bBack` | Button | 8 | 4 | 56 | 44 | – | – | – | – | – |
| 10 | `nLim` | Number | 384 | 182 | 76 | 32 | 0 | 63423 | 8518 | 2 | 1 |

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
`kTitle`, `kHint`, `kShow`, `kSrc`, `kMin`, `kMax` in `kNew` imajo `vscope = global` (stran `settings` jih nastavi pred preklopom).
Nobena komponenta na tej strani ne pošilja ID-ja.

| ID | Ime | Tip | x | y | w | h | Pisava | pco | bco | xcen | ycen |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `kTitle` | Text | 8 | 8 | 216 | 20 | 1 | 63423 | 4259 | 0 | 1 |
| 2 | `kHint` | Text | 8 | 30 | 216 | 14 | 2 | 42326 | 4259 | 0 | 1 |
| 3 | `kShow` | Number | 16 | 56 | 200 | 96 | 3 | 63423 | 8518 | 2 | 1 |
| 4 | `kSrc` | Variable | – | – | – | – | – | – | – | – | – |
| 5 | `kMin` | Variable | – | – | – | – | – | – | – | – | – |
| 6 | `kMax` | Variable | – | – | – | – | – | – | – | – | – |
| 7 | `kNew` | Variable | – | – | – | – | – | – | – | – | – |
| 8 | `kDig` | Variable | – | – | – | – | – | – | – | – | – |
| 9 | `hAdd` | Hotspot | 479 | 319 | 1 | 1 | – | – | – | – | – |
| 10–18 | `b1` … `b9` | Button | 240 / 320 / 400 | 8 / 86 / 164 | 72 | 70 | – | – | – | – | – |
| 19 | `bClr` | Button | 240 | 242 | 72 | 70 | – | – | – | – | – |
| 20 | `b0` | Button | 320 | 242 | 72 | 70 | – | – | – | – | – |
| 21 | `bBks` | Button | 400 | 242 | 72 | 70 | – | – | – | – | – |
| 22 | `bOk` | Button | 8 | 164 | 216 | 70 | – | – | – | – | – |
| 23 | `bCancel` | Button | 8 | 242 | 216 | 70 | – | – | – | – | – |

Tipke 1–9 so v vrsticah po tri: `b1 b2 b3` na y 8, `b4 b5 b6` na y 86, `b7 b8 b9` na y 164 (x 240, 320, 400).
Vse tipke imajo `picc = 4`, `picc2 = 5`.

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
*Send Component ID* ob *Touch Release* vklopi pri `bBack` in `cAp`; ESP32 ju prepozna po ID-ju 1 in 2.
QR kodi imata `txt_maxl` vsaj 64 (serija K zmore do 192 znakov).

| ID | Ime | Tip | x | y | w | h | Pisava | pco | bco | xcen | ycen |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `bBack` | Button | 8 | 4 | 56 | 44 | – | – | – | – | – |
| 2 | `cAp` | Dual-state button | 384 | 270 | 84 | 44 | – | – | – | – | – |
| 3 | `wSsid` | Text | 16 | 82 | 200 | 18 | 1 | 63423 | 6405 | 0 | 1 |
| 4 | `wMode` | Text | 16 | 132 | 200 | 18 | 1 | 63423 | 6405 | 0 | 1 |
| 5 | `wIp` | Text | 16 | 182 | 200 | 18 | 1 | 63423 | 6405 | 0 | 1 |
| 6 | `wHost` | Text | 16 | 232 | 200 | 18 | 1 | 63423 | 6405 | 0 | 1 |
| 7 | `wHint` | Text | 232 | 216 | 240 | 46 | 2 | 42326 | 4259 | 0 | 0 |
| 8 | `qJoin` | QRcode | 238 | 64 | 104 | 104 | – | 4259 | 63423 | – | – |
| 9 | `qWeb` | QRcode | 362 | 64 | 104 | 104 | – | 4259 | 63423 | – | – |
| 10 | `tJoinOff` | Text | 238 | 64 | 104 | 104 | 2 | 4259 | 63423 | 1 | 1 |

`wHint` in `tJoinOff` imata `isbr = 1`. `tJoinOff.txt` = `Dostopna točka je izklopljena`; ESP32 ga pokaže namesto `qJoin`, ko je dostopna točka izklopljena.
`qJoin` vsebuje `WIFI:T:WPA;S:ADF-Tester;P:adf-tester;;` (samo dostopna točka naprave, nikoli domače geslo),
`qWeb` pa `http://<IP>/`.

## Stran 4 `history`

Zadnjih 5 meritev, najnovejša zgoraj. Vsebino polni ESP32 iz shranjenih meritev.
*Send Component ID* ob *Touch Release* vklopi pri vseh komponentah; dotik vrstice odpre meritev na glavnem zaslonu
(rezultat in graf), `bBack` se vrne brez izbire.

| ID | Ime | Tip | x | y | w | h | Pisava | pco | bco | xcen | ycen |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `bBack` | Button | 8 | 4 | 56 | 44 | – | – | – | – | – |
| 2, 4, 6, 8, 10 | `hA0` … `hA4` | Text | 16 | 64 + 52·i | 420 | 14 | 2 | 42326 | 6405 | 0 | 1 |
| 3, 5, 7, 9, 11 | `hB0` … `hB4` | Text | 16 | 80 + 52·i | 420 | 20 | 1 | 63423 | 6405 | 0 | 1 |

Komponente dodajaj v vrstnem redu `bBack, hA0, hB0, hA1, hB1, …`, da dobijo ID-je iz tabele (i = 0 … 4).
`bBack` ima `picc = 8`, `picc2 = 9`.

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
history, access-point, wifi-off, chip, check-bold, close-thick, flag-checkered.
