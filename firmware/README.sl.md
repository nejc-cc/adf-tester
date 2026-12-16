[English](README.md) | **Slovensko**

# Firmware ADF testerja

Dva projekta za PlatformIO (VS Code):

| Mapa | Čip | Vloga |
|---|---|---|
| `pico/` | RP2040 (Raspberry Pi Pico) | zajem signala (ADC + DMA), krmiljenje IR in bele LED, ojačanje TIA, NTC, obdelava meritve |
| `esp32/` | ESP32-S3-Zero | WiFi (domače omrežje, rezervna dostopna točka), spletni vmesnik z grafom in izvozom, zaslon Nextion, senzor okolice, shranjevanje meritev |

Pico dela vse, kar je časovno kritično, in pošlje ESP32 izračunane rezultate in skrčeno krivuljo.
ESP32 nikoli ne čaka na posamezne vzorce.

## Prevajanje in nalaganje

- **Pico**: `pio run -d firmware/pico`. Prvič prek USB (BOOTSEL ali ukaz `{"cmd":"bootsel"}`): `pio run -d firmware/pico -t upload`.
- **ESP32**: `pio run -d firmware/esp32`. Prvič prek USB-C modula: `pio run -d firmware/esp32 -t upload`.
  Spletni vmesnik (`esp32/data/www`) se ob prevajanju vgradi v firmware (`embed_www.py`), zato `uploadfs` ni več potreben.
- Pozneje vse trojno (ESP32, Pico, zaslon) posodobiš prek WiFi: razdelek [Posodobitve prek WiFi](#posodobitve-prek-wifi).

## Povezave (iz sheme)

| Pico | Smer | Pomen |
|---|---|---|
| GP0 / GP1 | UART0 ↔ ESP32 GP13/GP12 | protokol (921600 baud, JSON vrstice) |
| GP2 | → ESP32 GP11 | READY: 1 = Pico miruje in sprejema ukaze |
| GP3 | ← SW1, J8, ESP32 GP10 (R20) | START, aktivno 0, notranji pull-up |
| GP4 | → Q5 | IR_TRIG: 1 = IR vklopljen (PWM za utripanje); strojna omejitev ~20 ms pri trajno 1 |
| GP5 | → Q4 | WLED_OFF: 1 = bela LED ugasnjena |
| GP12 | → U9 | GAIN_LO: 1 = Rf 2,7 kΩ, 0 = Rf 27 kΩ |
| GP13 | → RC | IR_LEVEL: PWM 100 kHz, tok IR = 300 mA × razmerje |
| GP23 | → SMPS | 1 = PWM način regulatorja (manj šuma) |
| GP26 / ADC0 | ← | NTC kasete (R13 10k na ADC_VREF) |
| GP27 / ADC1 | ← | SIG_LO (×1) |
| GP28 / ADC2 | ← | SIG_HI (×101) |

| ESP32 | Smer | Pomen |
|---|---|---|
| GP12 / GP13 | UART1 TX/RX ↔ Pico | protokol |
| GP11 | ← Pico GP2 | READY |
| GP10 | → START (prek R20) | samo vleče na 0 (open-drain) |
| GP6 | → Q1 | ESP_RUN: 1 = reset Pica |
| GP4 / GP5 | I2C | J9 Qwiic: SHT45 (0x44) ali TMP117 (0x48) |
| GP7 / GP8 | UART2 RX/TX | J10 Nextion |
| GP14 / GP15 / GP16 / GP17 | SPI SCK / MOSI / MISO / CS | čitalnik microSD (žice na dodatne ploščice modula) |

### Kartica microSD
Čitalnik ni na plošči: žice gredo na dodatne ploščice modula ESP32-S3-Zero (GP14–GP16 zgoraj, GP17 spodaj), napajanje
na pina 5V in GND modula (5V je za diodo D5, ~4,6 V). Čitalnik z regulatorjem 3,3 V (npr. AMS1117 in 74LVC125) gre na
5V, čitalnik brez regulatorja na 3V3. GP45 ni primeren (ob zagonu izbira napetost flasha).
- Kartica (FAT32) se poišče ob zagonu (SPI 10 MHz, sicer 4 MHz). Če je ni, gredo meritve v LittleFS kot prej.
- Meritve, narejene brez kartice, se ob naslednjem zagonu s kartico preselijo nanjo.
- Seznam zgodovine (`/m/index.json`) ima na kartici zadnjih 1000 meritev; datoteke starejših ostanejo na kartici
  (`m/<id>.jsonl`, berljive na PC-ju). Ko na kartici ostane manj kot 4 MB, se brišejo najstarejše s seznama.
- Če meritve ni mogoče zapisati (npr. kartica je izvlečena), spletni vmesnik in zaslon javita napako `save`.
- Ali je kartica najdena in koliko prostora je zasedenega, pokaže Nastavitve → Naprava.
- Nastavitve iz `/cfg` (trenutna maska, profili) se ob vsakem shranjevanju kopirajo tudi na kartico (`cfg/`). Če jih v
  LittleFS ni (nova postavitev flasha), jih ESP32 ob zagonu vzame s kartice.

### E-pošta
Gumb **Po e-pošti** pri meritvi: brskalnik naredi izbrane priloge (PDF in CSV meritve, zapisnik maske) in jih z zadevo,
povzetkom in opombo pošlje na `POST /api/mail` (multipart: `to` = indeksi prejemnikov, `subject`, `text`, datoteke; skupaj
največ 1,5 MB, v PSRAM). ESP32 jih v ozadju pošlje po SMTP; rezultat pride kot `{"ev":"mail","ok","msg"}`. Pošiljatelj je
`from` iz nastavitev (npr. `ADF tester <tester@domena>`), besedilo se konča s »Sporočilo je samodejno poslal ADF tester«.

Nastavitve prebere ob zagonu s kartice SD (korenska mapa), shrani v NVS (imenski prostor `mail`), datoteko prepiše z
ničlami in izbriše:

    smtp.txt                                   prejemniki.txt
    host=smtp.eu.mailgun.org                   ime@podjetje.si
    port=465                                   Ime Priimek <drugi@podjetje.si>
    user=<SMTP uporabnik>
    pass=<SMTP geslo>
    from=ADF tester <tester@domena>

- V `smtp.txt` velja vsaka vrstica posebej (manjkajoče ostanejo); prazna vrednost (`pass=`) jo pobriše. `prejemniki.txt`
  zamenja ves seznam (največ 10). Vrstice z `#` so komentar. Ime je lahko tudi daljše (`smtp*.txt`, `prejemniki*.txt`,
  npr. `smtp.txt.txt` iz Windows s skritimi končnicami); kodiranje UTF-8 ali UTF-16. Nastavitve → E-pošta pokaže
  datoteke .txt, ki so po zagonu ostale na kartici.
- Vrata 465: TLS od začetka; druga vrata (587, 2525): STARTTLS, brez TLS se tester ne prijavi. Strežnik preveri s
  korenskimi certifikati v `esp32/src/mail_ca.h` (DigiCert Global Root G2 za Mailgun, DigiCert Global Root CA, ISRG Root X1).
- `GET /api/mail` vrne strežnik, uporabnika, pošiljatelja, seznam prejemnikov in ali je geslo nastavljeno (gesla ne).
  Pošiljati se da samo na naslove s seznama. Spletni vmesnik nima prijave in NVS ni šifriran: uporabi ločenega
  SMTP uporabnika samo za tester, da ga lahko prekličeš.
- **Nastavitve → E-pošta** pokaže nastavitve in pošlje preizkusno sporočilo izbranemu prejemniku.

### Luč v prostoru
Tester lahko pred meritvijo prek Home Assistanta ugasne luč v prostoru (`esp32/src/roomlight.cpp`). Velja za vse ukaze,
ki uporabljajo senzor (`darken`, `open`, `cycle`, `threshold`, `light`, `calibrate`), s spleta, z zaslona, iz
čarovnika in s tipko START:

1. ESP32 prebere stanje (`GET /api/states/<entity>`). Če je `on`, pokliče `<domena>/turn_off`, čaka, da Home Assistant
   javi `off` (največ 4 s), in nato še `wait_ms` (privzeto 1000 ms, luč lahko pojema). Če je že `off`, meri takoj.
2. Pošlje meritev Picu. V vrstici `meta` meritve je `room_light`: `off` (ugasnil jo je tester), `was_off` (je že bila
   ugasnjena) ali `error` (Home Assistant ni odgovoril ali luči ni ugasnil; meritev vseeno poteče, zaslon in spletna
   stran to javita).
3. Ko je senzor prost (`busy` in READY) in `back_s` sekund (privzeto 5) ni nove meritve, pokliče `<domena>/turn_on`,
   a samo, če je luč ugasnil sam. Neuspeh ponovi vsakih 10 s, največ 6-krat. Če se ESP32 vmes ponovno zažene (OTA,
   napaka), to ve iz RTC pomnilnika in luč prižge 15 s po zagonu; po izpadu napajanja ne.

Domena je del imena entitete pred piko (`light`, `switch`, ...). Naslov in žeton (Home Assistant: Profil → Varnost →
Dolgotrajni žetoni za dostop) vpišeš na spletu v **Nastavitve → Luč v prostoru**. ESP32 ju shrani v NVS (imenski prostor
`ha`), žetona pa spletni strani nikoli ne vrne; prazno polje za žeton pusti shranjenega. Stran gre prek HTTP, zato žeton
vpisuj samo v domačem omrežju. Namesto tega ju lahko zapišeš na kartico SD; ESP32 datoteko ob zagonu prebere, prepiše z
ničlami in izbriše, kot pri e-pošti:

    ha.txt
    url=http://192.168.3.10:8123
    token=<dolgotrajni žeton>
    entity=light.luc_delavnica

`url` brez `http://` dobi `http://`; `https://` preveri s korenskimi certifikati iz `mail_ca.h` (Let's Encrypt, DigiCert)
in s certifikatom CA, ki ga naložiš na spletu (**Certifikat CA**: datoteka PEM ali DER, samo certifikat; NVS ključ `ca`).
To potrebuješ, če ima Home Assistant certifikat lastnega CA; naslov se mora ujemati s certifikatom (ime ali IP v SAN). Na spletu so še vklop, entiteta, `wait_ms`, `back_s` in **Preveri
povezavo** (samo prebere stanje luči). `GET /api/roomlight` vrne nastavitve, ali je žeton nastavljen (žetona ne), `off`
(luč je ugasnil tester), `waiting`, zadnjo napako in rezultat preverjanja; `POST /api/roomlight`
`{"en","url","token","entity","wait_ms","back_s"}` shrani (brez `token` ali s praznim ostane shranjeni; napačen naslov
ali žeton vrne 400 `{"error":"url"}` / `{"error":"token"}`), `{"ca":"<PEM>"}` nastavi certifikat CA (`""` ga odstrani;
zasebni ključ vrne 400 `{"error":"key"}`, neveljaven certifikat `{"error":"ca"}`), `{"check":true}` preveri.

**Tipka START**: ko je funkcija vklopljena, ESP32 Picu pošlje `{"cmd":"btn_ext","on":true}` (ob vsakem zagonu Pica in
spremembi nastavitve, nikoli med meritvijo). Pico ob tipki potem ne meri sam, ampak javi
`{"ev":"button","act":"darken","ext":true}`; ESP32 odgovori `{"cmd":"button_ack"}` in meritev zažene, ko je temno. Če
potrdila ni v 1 s po sprostitvi tipke (star ali zataknjen ESP32), Pico izmeri sam kot prej.

## Protokol Pico ↔ ESP32

UART 921600 baud, 8N1. Vsako sporočilo je ena vrstica JSON, zaključena z `\n`.
Isti ukazi delujejo tudi na USB serijskem portu Pica (115200), kar olajša preizkušanje s terminalom.

### Ukazi (ESP32 → Pico)

| Ukaz | Polja | Odgovor |
|---|---|---|
| `ping` | – | `{"ev":"pong","fw":"..."}` |
| `status` | – | `{"ev":"status",...}` stanje, NTC, kalibracija, nastavitve |
| `config` | glej nastavitve spodaj, poljubna podmnožica | `{"ev":"config","cfg":{...}}`, shrani v flash |
| `light` | – | `{"ev":"light","i_na":...,"gain":"hi"/"lo","code":...}` hitra meritev svetlobe |
| `calibrate` | – | referenca brez maske: `{"ev":"calibrated","iopen_na":...}` |
| `darken` | – | meritev zatemnitve (tudi tipka START) |
| `open` | – | meritev odpiranja |
| `cycle` | – | zatemnitev in odpiranje v vsaki ponovitvi (glej spodaj) |
| `threshold` | – | iskanje praga občutljivosti |
| `abort` | – | prekine meritev |
| `live` | `wled` (bool), `gain` (`"auto"`/`"hi"`/`"lo"`), `flash` (true = en IR blisk), `stop` (true) | živi pogled senzorja: `{"ev":"live",...}` vsakih 50 ms, glej spodaj |
| `bootsel` | – | Pico se ponovno zažene v USB nalagalnik |
| `btn_ext` | `on` (bool) | tipko START prevzame ESP32 (luč v prostoru), ne shrani se; brez odgovora |
| `button_ack` | – | ESP32 bo meritev s tipke zagnal sam; brez odgovora |

### Nastavitve (`config`)

| Polje | Privzeto | Pomen |
|---|---|---|
| `ir_ma` | 150 | tok IR LED med bliskom (0–300 mA) |
| `mod_hz` | 1000 | frekvenca utripanja IR (0 = trajno; trajno je strojno omejeno na ~15 ms) |
| `mod_duty` | 50 | razmerje vklopa pri utripanju v % |
| `reps` | 1 | število ponovitev meritve zatemnitve (1–16) |
| `ets` | true | ponovitve z zamikom prožilca (0,5 µs ločljivost pri 8 ponovitvah) |
| `cap_ms` | 120 | dolžina zajema zatemnitve (do 120 ms) |
| `rf_sw_ms` | 20 | preklop na Rf 27 kΩ po tem času (le, če se začne na 2,7 kΩ; 0 = brez preklopa) |
| `gain` | `"auto"` | `"auto"`, `"hi"` (27 kΩ), `"lo"` (2,7 kΩ) |
| `hold_ms` | 300 | čas zatemnitve pred izklopom IR pri meritvi odpiranja |
| `open_ms` | 1200 | dolžina zajema odpiranja |
| `settle_ms` | 1500 | čakanje po vklopu bele LED pred meritvijo svetlega stanja (0–5000 ms, vse meritve). Hipni vklop LED lahko sproži masko; ker LED sveti enakomerno, se maska odpre po svoji zakasnitvi (0,1–1 s). |
| `btn` | `"darken"` | kaj sproži tipka START |

### Dogodki (Pico → ESP32)

- `{"ev":"busy","what":"darken"}`, `{"ev":"progress","run":2,"of":8}`, `{"ev":"done"}`
- `{"ev":"curve","run":0,"seq":0,"last":false,"t":[...],"r":[...],"c":"LLHH..."}`: točke krivulje,
  `t` v desetinkah µs od proženja, `r` relativni fototok (svetlo stanje = 1), `c` kanal (L = SIG_LO, H = SIG_HI).
- `{"ev":"result","type":"darken","runs":[{...}],"stats":{...}}`: meritve, glej spodaj.
- Skupna meritev (`cycle`) pošlje za vsako ponovitev krivuljo zatemnitve (kot `darken`) in krivuljo odpiranja z
  `"part":"open"` (`t` od izklopa IR, 300 točk). V rezultatu (`"type":"cycle"`) ima vsaka ponovitev polja zatemnitve,
  `t_open_start`, `t_open50`, `t_open90`, `hold_ms` (dejanski čas od vklopa do izklopa IR) in `r_hold_max` (največji r,
  povprečen čez 1 ms, ko IR drži masko temno). `stats` ima še `t_open*`, `hold_ms` in `n_opened`. Napaki `hold_open`
  (r_hold_max > 0,3: maska se je med držanjem odprla) in `no_open_some` (ni dosegla 90 % v `open_ms`).
- `{"ev":"error","code":"...","msg":"..."}`: sporočilo je v slovenščini in gre lahko neposredno na zaslon.
- `{"ev":"button","act":"darken"}`: pritisnjena tipka START (Pico sam začne meritev `btn`; z `btn_ext` doda
  `"ext":true` in počaka na ESP32, glej Luč v prostoru). Tipka velja šele, ko je bil START po zagonu
  Pica vsaj 0,5 s sproščen. Pri počasnem vklopu napajanja Pico namreč teče prej, kot ima ESP32 svojih 3,3 V, in zaščitna
  dioda nenapajanega GP10 prek R20 vleče START na 0. Prej je to ob vsakem vklopu sprožilo meritev.
- `{"ev":"live","ms":...,"lo":...,"hi":...,"vb":...,"range":"27k","i_na":...,"sat":false,"wled":true,"flash":true}`:
  živi pogled. `lo`/`hi` sta kodi ADC (povprečje čez 10 ms, ena perioda utripanja luči), `vb` je VBIAS v kodah,
  ocenjen iz obeh kanalov (SIG_HI = VB + 101 × (SIG_LO − VB)). `i_na` je fototok brez ničle, zato vsebuje svetlobo okolice.
  `flash` je v prvem poročilu po IR blisku.
- `{"ev":"live_end","why":"stop"}`: živi pogled se je končal. `why` je `stop`, `timeout` (60 s brez ukaza `live`),
  `measure` ali ime ukaza, ki ga je prekinil. Ob koncu sta bela LED in IR ugasnjena.

Živi pogled ni meritev: ESP32 ga ne shranjuje, ukazi `status`, `ping` in `config` med njim delujejo naprej,
vsak drug ukaz ali tipka START pa ga najprej ustavi. Spletna stran ukaz `live` ponovi vsakih 20 s; IR blisk traja
20 ms s tokom in utripanjem iz nastavitev, kar je manj kot ena meritev.

## Definicije meritev

Vsi časi so od trenutka vklopa IR (t = 0). `r(t)` = fototok / fototok svetlega stanja.

| Polje | Pomen |
|---|---|
| `t_start` | začetek zatemnitve: r pade pod 0,9 |
| `t10` | r pade pod 0,1 |
| `t3x` | r pade na 3 × temno stanje (konec preklopa po EN 379) |
| `ts` | preklopni čas po EN 379: ∫ r(t) dt od 0 do `t3x` |
| `r_dark` | temno stanje (povprečje zadnje četrtine zajema; pri utripajočem IR samo faze brez IR, 30 µs po vsakem robu izpuščenih) |
| `ir_add` | IR svetloba, ki mimo maske pride do senzorja, relativno na svetlo stanje: v zadnji četrtini razlika med fazama z IR in brez (pri trajnem IR: temno stanje od 2 ms do strojnega izklopa minus rep). Analiza in krivulja jo odštejeta povsod, kjer IR sveti. |
| `d_od` | sprememba optične gostote = log10(1 / r_dark); ΔDIN = 7/3 × `d_od` |
| `din_l`, `din_d` | absolutna stopnja svetlega in temnega stanja (Pico le po kalibraciji brez maske; ESP32 ju pri vpisanem svetlem stanju zamenja, glej Maska in profili) |
| `t_open_start`, `t_open50`, `t_open90` | meritev odpiranja: r preseže 3 × temno, 0,5 in 0,9 (od izklopa IR) |
| `thr_ma` | najmanjši tok IR, pri katerem maska še zatemni |

Prehodi se iščejo šele po vklopu IR. Če temno stanje ni pod 0,3 (maska ni zatemnila), ponovitev nima časov (`null`) in
ne šteje v `d_od`. `n_dark` v rezultatu pove, v koliko ponovitvah je maska zatemnila. Če ni nobene, pride napaka `no_dark`,
če ne v vseh, `no_dark_some`.

Pico pred vsako meritvijo izmeri ničlo (bela LED ugasnjena), nato svetlo stanje in izbere obseg TIA.
Razmerje SIG_HI/SIG_LO (nominalno 101) in razmerje obsegov (nominalno 10) izmeri sproti iz podatkov,
zato toleranca uporov ne vpliva na rezultat.

## Nextion (NX4832K035, 480 × 320)

Hibrid: strani in gumbe narišeš v Nextion Editorju po tem opisu, graf riše ESP32 z ukazi `fill`, `line` in `xstr`.
Grafika (ozadja, tabela komponent, paleta), brief za Claude Design in postopek v Editorju: [`nextion/CLAUDE_DESIGN.md`](nextion/CLAUDE_DESIGN.sl.md).
Pri vseh gumbih vklopi **Send Component ID** ob dogodku *Touch Release*. ESP32 komponente prepozna po
številki strani in ID-ju, zato naj bodo ID-ji točno takšni.

**Osvetlitev in spanje** (spletni vmesnik, Nastavitve → Zaslon): ESP32 ju hrani v NVS (`ui`: `dim`, `sleep`) in zaslonu
pošlje `dim=…`, `thsp=…` (sekunde brez dotika, 0 = nikoli) in `thup=1` ob zagonu, po nalaganju .tft in ko se zaslon sam
ponovno zažene (sporočilo 0x88). Zaslon zaspi sam in javi 0x86; ob dotiku se zbudi in naj bi javil 0x87, a ta na
NX4832K035 ne pride zanesljivo, zato ESP32 med spanjem vsako sekundo vpraša `get sleep` (serijski promet zaslona ne
zbudi, `usup` ostane 0) in za zbujanje šteje šele spremembo (1 ali brez odgovora, nato 0) ali katerikoli dotik. GET
`/api/display` vrne v `rx` zadnjih 24 tovrstnih sporočil zaslona (86, 87, 88, 68 = dotik med spanjem, p1/p0/p- odgovori na `get sleep`,
t<stran>.<id>.<dogodek>, ?<hex> neznano), ponovitve s števcem `x<n>`. Dotika, ki zbudi zaslon, zaslon sam ne pošlje kot pritisk (za vsak primer ga ESP32 po 0x87
800 ms prezre); glavno stran nato nariše znova. Tipka START na testerju zaslon zbudi z `sleep=0`, meritev, začeta s
spleta, pa ne.

**Jezik zaslona** (spletni vmesnik, Nastavitve → Zaslon → Jezik zaslona): angleško (privzeto) ali slovensko, shranjeno v
NVS (`ui`: `lang`, 1 = angleško). ESP32 pošlje `main.vLang.val=1|0` skupaj z ostalimi nastavitvami zaslona in ob
spremembi, nato znova odpre trenutno stran: slike strani preklopi HMI (`nextion/komponente.sl.md`, »Jezik zaslona«),
besedila, ki jih piše ESP32, sledijo isti nastavitvi. Spletni vmesnik in dokumenti (PDF, CSV) so angleški, razen če v
brskalniku izbereš slovenščino.

### Stran 0 `main`

| Komponenta | Tip | ID | Pomen |
|---|---|---|---|
| `tStat` | Text | 1 | stanje (npr. „Pripravljen“, „Merim 3/8“, napaka) |
| `tTs` | Text | 2 | t_s (EN 379) |
| `t3x` | Text | 3 | čas do 3 × temno |
| `tDin` | Text | 4 | DIN svetlo → temno |
| `tTemp` | Text | 5 | temperatura kasete / okolice |
| `bMeasure` | Button | 6 | začni meritev (izbrani način) |
| `bMode` | Button | 7 | preklopi način: Zatemnitev / Odpiranje / Prag / Senzor v živo |
| `bSet` | Button | 8 | na stran `settings` |
| `tMode` | Text | 9 | ime izbranega načina |
| `bHist` | Button | 10 | na stran `history` |
| `pWifi`, `pPico` | Picture | 11, 12 | stanje WiFi in Pica (ESP32 menja sliko) |
| `pVerdict` | Picture | 13 | ocena t_s glede na mejo (skrita, ko ocene ni) |
| `hGraph` | Hotspot | 14 | dotik grafa: prehod / cel zajem |
| `bWiz` | Button | 15 | »Nova«: čarovnik za novo masko (glej Čarovnik) |

Območje grafa: x 0–479, y 120–319 (pusti prazno, ozadje črno).

### Stran 1 `settings`

| Komponenta | Tip | ID | Pomen |
|---|---|---|---|
| `nIr` | Number | 1 | tok IR v mA |
| `nHz` | Number | 2 | frekvenca utripanja v Hz (0 = trajno) |
| `nDuty` | Number | 3 | razmerje vklopa v % |
| `nReps` | Number | 4 | število ponovitev |
| `cEts` | Dual-state button | 5 | zamik prožilca |
| `bSave` | Button | 6 | shrani in nazaj |
| `bCal` | Button | 7 | kalibracija brez maske |
| `tWifi` | Text | 8 | vrstica WiFi (omrežje in IP); dotik odpre stran `wifi` |
| `bBack` | Button | 9 | nazaj brez shranjevanja |
| `nLim` | Number | 10 | meja t_s v µs za oceno, 0 = brez ocene |

Številke in `cEts`, `tWifi` imajo `vscope = global`, ker se stran ob vrnitvi s tipkovnice naloži znova.

### Stran 2 `numpad`

Numerična tipkovnica s skripto v Nextionu (`komponente.md`): dotik številke na `settings` jo odpre z imenom,
območjem in trenutno vrednostjo, *Potrdi* omeji vrednost na območje in jo vpiše nazaj. ESP32 pri tem ne sodeluje.

### Stran 3 `wifi`

| Komponenta | Tip | ID | Pomen |
|---|---|---|---|
| `bBack` | Button | 1 | nazaj na `settings` (vrednosti ostanejo) |
| `cAp` | Dual-state button | 2 | dostopna točka ADF-Tester poleg domačega omrežja |
| `wSsid`, `wMode`, `wIp`, `wHost` | Text | 3–6 | domače omrežje, stanje, naslov, ime naprave |
| `wHint` | Text | 7 | navodilo |
| `qJoin` | QRcode | 8 | priklop telefona na dostopno točko |
| `qWeb` | QRcode | 9 | naslov spletnega vmesnika |
| `tJoinOff` | Text | 10 | namesto `qJoin`, ko je dostopna točka izklopljena |

### Stran 4 `history`

| Komponenta | Tip | ID | Pomen |
|---|---|---|---|
| `bBack` | Button | 1 | nazaj na `main` |
| `hA0` … `hA4` | Text | 2, 4, 6, 8, 10 | čas in način meritve |
| `hB0` … `hB4` | Text | 3, 5, 7, 9, 11 | glavni rezultat; dotik vrstice jo pokaže na `main` |

### Pisave in komunikacija

- **Pisava 0**: 24 px, za rezultat in številke. **Pisava 1**: 16 px, za besedila in oznake grafa.
  **Pisava 2**: 16 px Inter Regular, za temperaturo in namige (Font Generator ne zna manj kot 16 px). **Pisava 3**: 40 px, samo števke na tipkovnici.
  Vse iz pisave Inter Medium, razen pisave 2 (SIL OFL 1.1; sistemske pisave so lastniške). Koordinate in barve: [`nextion/komponente.md`](nextion/komponente.sl.md).
- Pisave 0–2 ustvari v Font Generatorju s kodiranjem **utf-8** (ESP32 pošilja besedila v UTF-8), pisavo 3 z ascii.
  Tudi kodiranje projekta (*Device → Display → Character Encoding*) mora biti utf-8.
- Pisave utf-8 morajo vsebovati vse znake ASCII 32–126 in še `° ± µ · × č š ž Č Š Ž Δ – → ≤`.
- Komunikacija: 115200 baud (`bauds=115200` v Program.s).
- `Send Component ID` vklopi samo za *Touch Release*; ESP32 upošteva le spust.

### Uporaba

- **`bMode`** zamenja način in ga nastavi tudi tipki START: tipka na ohišju sproži isti način kot gumb na zaslonu.
  Četrti način je **Senzor v živo** (ni meritev, tipka START ostane na zadnjem merilnem načinu): `bMeasure` ga zažene
  z belo LED, vsak nadaljnji pritisk sproži IR blisk; dotik grafa prižge / ugasne belo LED; menjava načina ali strani ga ustavi.
  `tTs` kaže fototok, `t3x` kodi ADC in obseg, `tDin` prepustnost in DIN glede na kalibracijo (ali stanje bele LED).
  Graf ima stalno log. skalo 1 nA–1 mA in teče kot osciloskop (1 piksel na poročilo, ~21 s na zaslon).
- **`bSet`** odpre nastavitve. ESP32 izpolni številke iz trenutne konfiguracije Pica.
- **`bSave`** prebere številke (`get nIr.val` …) in jih pošlje Picu; mejo t_s (`nLim`) shrani ESP32.
- **`bMask`** (nastavitve) odpre stran **`mask`**: profil maske (puščici), znano svetlo stanje in stopnjo, nastavljeno
  na maski med preizkusom (gumba − / +), »Brez maske«. Isti podatki kot v spletnem vmesniku, ki se ob spremembi osveži.
- **Ocena**: pri zatemnitvi z mejo t_s (iz profila maske ali `nLim`) ali z nastavljeno stopnjo maske se ob t_s pokaže
  zelena ali rdeča oznaka, v `tStat` pa razlog („Ustreza: t_s ≤ … µs“, „Ne ustreza: DIN 8,3 ni 9 ± 0,5“ …).
  `tDin` kaže `DIN 2,0* → 8,9 (nast. 9)`; zvezdica pomeni vpisano svetlo stanje (profil maske), ne kalibracije.
- **Dotik grafa** zamenja pogled med prehodom in celim zajemom (oznaka zgoraj desno v grafu).
- **`bHist`** pokaže zadnjih 5 meritev; dotik vrstice jo naloži z diska in pokaže z grafom.
  ESP32 hrani meritve na kartici microSD ali, brez nje, v notranjem LittleFS (~1 MB: okoli 11 zatemnitev s 16
  ponovitvami po ~80 KB, skupna meritev ~180 KB); najstarejše se brišejo same. Celotna zgodovina je v spletnem vmesniku.
- **Ikoni stanja**: WiFi (povezan / dostopna točka / brez) in Pico (odziva se / ne odziva se).
- **`tWifi`** pokaže omrežje in naslov; dotik odpre stran `wifi`.
- Stran **`wifi`** pokaže domače omrežje, stanje, naslov in QR za spletni vmesnik. S stikalom `cAp` vklopiš dostopno točko
  `ADF-Tester` (geslo `adf-tester`) poleg domačega omrežja; takrat je prikazan še QR za priklop telefona.
  Brez domačega omrežja ostane dostopna točka vedno vklopljena; izklop med rezervnim načinom ponovno poskusi domače omrežje.
  Novo domače omrežje nastaviš v spletnem vmesniku.

## Posodobitve prek WiFi

Zavihek **Nastavitve → Posodobitve** v spletnem vmesniku:

- **ESP32**: `firmware/esp32/.pio/build/esp32s3zero/firmware.bin` gre neposredno v neaktivno particijo (dve po 1,69 MB,
  `esp32/partitions.csv`), nato se ESP32 ponovno zažene. Spletni vmesnik je del tega firmwara.
- **Pico**: `firmware/pico/.pio/build/pico/firmware.bin` (ali stisnjen z `gzip -9`) se shrani v PSRAM ESP32 (datotečni sistem je
  zaradi meritev skoraj poln, zato tja ne gre) in prek UART
  v blokih po 256 B (base64) prenese na Pico. Pico ga zapiše na svoj LittleFS (512 KB), preveri MD5 in se ponovno zažene;
  zagonski nalagalnik jedra arduino-pico ga namesti. ESP32 Pico pred prenosom resetira.
- **Zaslon**: `.tft` iz Nextion Editorja. Brskalnik ga pošilja v blokih po 4096 B, ESP32 jih posreduje zaslonu
  (protokol v1.2, `whmi-wris`). Zaslon lahko odgovori z `0x08` in odmikom; takrat preskoči dele, ki jih že ima
  (npr. nespremenjene slike in pisave), zato je posodobitev samo besedil hitra. Hitrost 921600 ali 115200 baud.
  Med prenosom ESP32 zaslonu ne pošilja ničesar; po koncu se zaslon ponovno zažene in ESP32 odpre stran `main`.

Dokler se nalaga zaslon ali Pico, ESP32 novega firmwara ne sprejme (odgovor 409 `busy`): ponovni zagon bi prekinil prenos.
Prekinjen prenos na zaslon pusti zaslon brez delujočega programa. Najprej poskusi nalaganje prek spleta še enkrat;
če zaslon nalaganja ne sprejme, kopiraj samo datoteko `.tft` v koren kartice microSD (FAT32, največ 32 GB), jo vstavi
v zaslon in ga vklopi. Ko javi konec nalaganja, ga izklopi, odstrani kartico in vklopi znova.

Prvo nalaganje po spremembi particij (`partitions.csv`) mora biti prek USB, ker se postavitev flasha prek WiFi ne da spremeniti.
Nova postavitev izbriše LittleFS; nastavitve iz `/cfg` (maska, profili) firmware ob zagonu vzame s kartice SD, kamor jih
sproti kopira (glej Kartica microSD). Pred takim nalaganjem mora zato vsaj enkrat teči firmware s to kopijo in kartico.

## Spletni vmesnik

Naslov je `http://adf-tester.local` ali IP naslov s strani `settings`; v načinu dostopne točke je to `http://192.168.4.1`.

- **Nova maska**: čarovnik (glej Čarovnik).
- **Meritev**: podatki o maski, zagon meritev, sprotni graf (DIN ali optična gostota, prehod ali cel zajem) in povzetek.
  **Zatemnitev + odpiranje** v vsaki ponovitvi izmeri oboje (IR vklop, držanje, IR izklop). Graf ima še pogled
  »Odpiranje«, tabela **Ponovitve** (tudi pri zatemnitvi) pokaže vsako ponovitev, vrstica »Odstopanja« pa našteje
  ponovitve, ki se ločijo od ostalih (več kot 4 robustne standardne odklone od mediane in vsaj 10 %, temno stanje
  0,15 OD), ki niso zatemnile, so se med držanjem odprle ali se niso odprle. Držanje traja najmanj okoli 1 s, ker Pico
  vmes obdela zajem zatemnitve. Na Nextionu je to četrti način (gumb Način).
- **Jezik**: SL / EN desno zgoraj (zapomni si ga brskalnik). Velja tudi za izvoze; v angleščini je CSV z vejico in
  decimalno piko.
- **Primerjava z zahtevami** pod povzetkom: za vsako merilo izmerjena vrednost, zahteva, njen vir in ocena. t_s proti
  meji (profil maske pri 23 °C, sicer meja z zaslona; brez meje ni ocenjen), temno stanje proti nastavljeni stopnji
  ± 0,5 (z izhodiščem: vpisano svetlo stanje ali kalibracija). Informativno: svetlo stanje iz kalibracije proti profilu
  in zakasnitev odpiranja proti območju v profilu. Skupna ocena šteje samo t_s in temno stanje. Ista tabela je v
  CSV/XLSX, PDF in zapisniku.
- **Izvoz**: CSV (podpičje, decimalna vejica), XLSX (povzetek s tabelo ponovitev, krivulja, pri skupni meritvi še
  odpiranje) in PDF (A4 z grafom; pri skupni meritvi z grafoma zatemnitve in odpiranja).
  **Zapisnik maske (PDF)** združi zadnjo zatemnitev, odpiranje in prag iste maske (ista serijska številka, brez nje isti
  model) z oceno. Obseg TIA je samo v CSV/XLSX (surovi podatki), v PDF in zapisniku ga ni. Vse nastane v brskalniku,
  zato internet ni potreben. **Jezik** (slovensko, angleško ali oba) velja za dokumente, ne glede na jezik vmesnika;
  angleške datoteke imajo pripono ` (EN)` (CSV angleško: vejica in decimalna pika). Ista izbira je pri izvozu iz zgodovine.
  Ime datoteke je `stranka, model, serijska številka` iz podatkov maske (model brez proizvajalca in številke artikla,
  prazni deli izpadejo); zapisnik maske ima samo to, ena meritev doda še vrsto in številko (`…, zatemnitev 199.pdf`),
  brez podatkov maske `ADF zatemnitev 199.pdf`. Priloge e-pošte obdržijo šumnike (RFC 2231 `filename*`, RFC 2047 v
  `name`, za stare programe še `filename` brez šumnikov).
  PDF uporablja Helvetico z WinAnsi in tabelo širin; č, ć, đ, Δ in ≤ so osnovna črka z narisano strešico oz. črto, zato
  niso odvisni od nadomestne pisave v bralniku.
- **Zgodovina**: shranjene meritve z masko in oceno, iskanje po maski, serijski številki, stranki ali vrsti
  (kartica microSD ali LittleFS, glej Kartica microSD). S kljukicami (Shift + klik izbere razpon, kljukica v glavi vse
  prikazane) **Izvozi izbrane (ZIP)**: `povzetek.csv` z vrstico za vsako meritev ter po izbiri CSV in/ali PDF vsake
  meritve (graf v PDF je vedno prehod v DIN, kot v zapisniku); pri jeziku »oba« nastaneta dva ZIP-a.
  **Združi v eno masko** (vsaj dve izbrani): meritve iste maske brez serijske številke dobijo skupno oznako v polju
  Serijska številka (predlog ADF-<številka prve meritve> ali serijska številka, ki jo ena od njih že ima; različnih ne
  združi). Prazna polja maske, ki veljajo za celo masko (proizvajalec, model, številka artikla, lastnik, svetlo stanje,
  meja t_s), dopolni iz drugih izbranih meritev (najprej tistih s serijsko številko, nato najnovejših); obstoječih
  vrednosti ne spreminja. Zapisnik maske in iskanje jih nato vzameta skupaj; vsaka popravljena meritev se ob tem
  ponovno oceni (`/api/editmask`). Če so vse že pod isto številko in popolne, nič ne spremeni in to tudi napiše.
  **Izbriši izbrane** po potrditvi. Med meritvijo brisanje ni mogoče (pisanje v flash bi ustavilo povezavo s Picom).
- **Po e-pošti**: PDF in CSV meritve ter zapisnik maske pošlje tester prejemnikom s seznama (glej E-pošta). Jezik prilog
  in besedila: slovensko, angleško ali oboje (priloge v obeh jezikih, besedilo najprej slovensko, nato angleško).
- **Nastavitve**: parametri Pica, meritev svetlobe, kalibracija brez maske, živi pogled senzorja, WiFi, ponovni zagon Pica,
  e-pošta in posodobitve.
- **Navodila**: postavitev maske s skico (pogled od zgoraj), nastavitve na maski, podatki o maski, izbira meritve,
  rezultati, kalibracija na isti razdalji (štetje obratov vretena) in težave s sporočili napak. Pod **Naprava** je dnevnik zadnjih 8 zagonov ESP32 (glej spodaj).

### Čarovnik

Vodi skozi test ene maske; v spletnem vmesniku (zavihek **Nova maska**) in na zaslonu (gumb **Nova** na strani `main`).

1. **Proizvajalec** in 2. **Model** iz profilov ali vpisana (brez profila: svetlo stanje in meja t_s po želji).
3. **Serijska številka** in **stranka (lastnik)**; pri znani serijski številki se stranka vzame iz zadnjega testa.
   V spletnem vmesniku še opomba (npr. občutljivost, zakasnitev) in koliko testov ta maska že ima.
4. **Stopnja**, nastavljena na maski: ročno območje profila (sicer 5–14) ali brez stopnje.
5. **Priprava**: sobna temperatura, stopnja in ročni način, način varjenja, maska na glavi, cevka na leči
   (v spletnem vmesniku kljukice, test se začne, ko so vse).
6. **Test**: podatki postanejo trenutna maska (`/api/mask`), nato **Zatemnitev + odpiranje** (v spletnem vmesniku
   po izbiri samo zatemnitev in še prag občutljivosti).
7. **Rezultat**: skupna ocena, t_s in temno stanje; nato zapisnik (PDF) ali e-pošta (splet), graf, naslednja maska
   istega modela (ostanejo model, stranka in stopnja) ali nova maska.

Na zaslonu so seznami na strani `profiles` (naslov `tTitle`, vrstice `r0`–`r5`), besedilo se vpisuje na strani
`kbd` (velike črke, števke, `- / * .`, presledek). Ob napaki testa rezultat ponudi ponovitev ali vrnitev na pripravo.

### Dnevnik zagona

ESP32 v NVS (imenski prostor `boot`) za zadnjih 8 zagonov hrani vzrok (`power` = vklop ali tipka RST, `brownout`, `panic`,
watchdog …) in korak, do katerega je prišel `setup()` (`fs`, `store`, `mask`, `net`, `ambient`, `ui`, `web`, `pico`);
po 10 s delovanja zapiše `running`. Zagon, ki se je obesil ali sesul, se po naslednjem resetu pokaže z zadnjim korakom.
Zagon, pri katerem čip kode sploh ne zažene (RGB LED na modulu ostane temna), ne pusti zapisa – takrat pomaga le dnevnik
ROM na UART0 (pin TX/GP43, 115200 baud). Prek USB-C modula ga ne gledaj, ker USB modul napaja in spremeni vklop.
`/api/status` vrne `reset` (vzrok tega zagona) in `boots` (`[{"n","reason","stage"}]`, najnovejši prvi).

### Maska in profili

Okvir **Maska** na zavihku Meritev: profil, proizvajalec, model, številka artikla, serijska številka, stranka (lastnik,
`owner`), znano svetlo stanje
(DIN), stopnja, nastavljena na maski med preizkusom, meja t_s in opomba. ESP32 jih shrani (`/cfg/mask.json`) in priloži
vsaki novi meritvi (vrstica `meta`, polje `mask`). Profili (`/cfg/profiles.json`) hranijo podatke o modelu; ob prvem zagonu
se naložijo privzeti profili optrel (`esp32/src/mask_profiles.h`: svetlo stanje, ročno / samodejno območje, t_s pri 23 in
55 °C, zakasnitev odpiranja, razred EN 379 / ISO 16321). Profil izbereš, popraviš in shraniš s **Shrani kot profil**.

ESP32 rezultatu zatemnitve doda oceno (ponovno, ko podatke o maski kasneje popraviš z **Popravi podatke o maski**):

- **Znano svetlo stanje** (`din_light`): `din_l` = vpisana vrednost, `din_d` = `din_l` + izmerjeni ΔDIN, `din_src` = `"known"`.
  Vsaka meritev se tako umeri sama, razdalja med LED in senzorjem ni pomembna. Vrednosti iz kalibracije Pica ostanejo
  v `din_l_cal` / `din_d_cal`. Brez vpisanega svetlega stanja velja kalibracija (`din_src` = `"cal"`).
- **Merilno območje temnega stanja**: temno stanje se bere na SIG_HI (×101). Ko bi bilo manj kot 10 enot ADC nad ničlo
  (svetlo stanje iz `i_l_na`, območje 27 kΩ ali po preklopu nanj), dobi rezultat `dark_over` = true, `d_od_max`
  (ΔOD, ki bi še dal 10 enot) in `din_d_min` = `din_l` + 7/3 · `d_od_max`. Vmesnik pokaže »> `din_d_min`«, `shade_ok` pa ni
  nastavljen. Pri ~30 µA fototoka v svetlem stanju je meja ~DIN 11,5 za masko s svetlim stanjem 2.
- **`eval`**: `shade_set` in `shade_ok` (|`din_d` − nastavljena| ≤ 0,5 DIN, pas prepustnosti po EN 169 / EN 379),
  `ts_max` in `ts_ok` (t_s ≤ meja; meja iz maske, sicer `nLim` z Nextiona). Za oceno stopnje mora biti ShadeTronic izklopljen.

| API | Metoda | Pomen |
|---|---|---|
| `/api/mask` | GET | `{"cur":{...},"profiles":[...]}` |
| `/api/mask` | POST (JSON) | nova trenutna maska |
| `/api/profiles` | POST `{"op":"save","profile":{...}}` / `{"op":"delete","maker","model"}` | profili |
| `/api/editmask?id=N` | POST (JSON) | popravek maske shranjene meritve (prepiše `meta`, `result` in vnos v zgodovini) |
| `/api/display` | GET / POST `{"dim":10–100,"sleep_s":0 ali 3–65535,"lang":"en"\|"sl"}` (katerikoli) | osvetlitev, spanje in jezik zaslona (GET doda `asleep` in dnevnik `rx`) |
| `/api/roomlight` | GET / POST `{"en","url","token","entity","wait_ms","back_s"}` ali `{"check":true}` | luč v prostoru prek Home Assistanta (glej zgoraj) |
| `/api/m?id=N` ali `?ids=N,M,…` | DELETE | brisanje ene ali več meritev (ena prepis kazala); 409 med meritvijo; ko konča, dogodek `{"ev":"deleted","n":…}` |
