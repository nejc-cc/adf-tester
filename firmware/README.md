# Firmware ADF testerja

Dva projekta za PlatformIO (VS Code):

| Mapa | Čip | Vloga |
|---|---|---|
| `pico/` | RP2040 (Raspberry Pi Pico) | zajem signala (ADC + DMA), krmiljenje IR in bele LED, ojačanje TIA, NTC, obdelava meritve |
| `esp32/` | ESP32-S3-Zero | WiFi (domače omrežje, rezervna dostopna točka), spletni vmesnik z grafom in izvozom, zaslon Nextion, senzor okolice, shranjevanje meritev |

Pico dela vse, kar je časovno kritično, in pošlje ESP32 izračunane rezultate in skrčeno krivuljo.
ESP32 nikoli ne čaka na posamezne vzorce.

## Prevajanje in nalaganje

- **Pico**: `pio run -d firmware/pico`, nalaganje prek USB (BOOTSEL ali ukaz `{"cmd":"bootsel"}`): `pio run -d firmware/pico -t upload`.
- **ESP32**: `pio run -d firmware/esp32`, nalaganje prek USB-C modula. Spletne datoteke: `pio run -d firmware/esp32 -t uploadfs`.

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
| `threshold` | – | iskanje praga občutljivosti |
| `abort` | – | prekine meritev |
| `bootsel` | – | Pico se ponovno zažene v USB nalagalnik |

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
| `btn` | `"darken"` | kaj sproži tipka START |

### Dogodki (Pico → ESP32)

- `{"ev":"busy","what":"darken"}`, `{"ev":"progress","run":2,"of":8}`, `{"ev":"done"}`
- `{"ev":"curve","run":0,"seq":0,"last":false,"t":[...],"r":[...],"c":"LLHH..."}`: točke krivulje,
  `t` v desetinkah µs od proženja, `r` relativni fototok (svetlo stanje = 1), `c` kanal (L = SIG_LO, H = SIG_HI).
- `{"ev":"result","type":"darken","runs":[{...}],"stats":{...}}`: meritve, glej spodaj.
- `{"ev":"error","code":"...","msg":"..."}`: sporočilo je v slovenščini in gre lahko neposredno na zaslon.
- `{"ev":"button"}`: pritisnjena tipka START (Pico sam začne meritev `btn`).

## Definicije meritev

Vsi časi so od trenutka vklopa IR (t = 0). `r(t)` = fototok / fototok svetlega stanja.

| Polje | Pomen |
|---|---|
| `t_start` | začetek zatemnitve: r pade pod 0,9 |
| `t10` | r pade pod 0,1 |
| `t3x` | r pade na 3 × temno stanje (konec preklopa po EN 379) |
| `ts` | preklopni čas po EN 379: ∫ r(t) dt od 0 do `t3x` |
| `r_dark` | temno stanje (povprečje zadnje četrtine zajema) |
| `d_od` | sprememba optične gostote = log10(1 / r_dark); ΔDIN = 7/3 × `d_od` |
| `din_l`, `din_d` | absolutna stopnja svetlega in temnega stanja (le po kalibraciji brez maske) |
| `t_open_start`, `t_open50`, `t_open90` | meritev odpiranja: r preseže 3 × temno, 0,5 in 0,9 (od izklopa IR) |
| `thr_ma` | najmanjši tok IR, pri katerem maska še zatemni |

Pico pred vsako meritvijo izmeri ničlo (bela LED ugasnjena), nato svetlo stanje in izbere obseg TIA.
Razmerje SIG_HI/SIG_LO (nominalno 101) in razmerje obsegov (nominalno 10) izmeri sproti iz podatkov,
zato toleranca uporov ne vpliva na rezultat.

## Nextion (NX4832K035, 480 × 320)

Hibrid: strani in gumbe narišeš v Nextion Editorju po tem opisu, graf riše ESP32 z ukazi `fill`, `line` in `xstr`.
Grafika (ozadja, tabela komponent, paleta), brief za Claude Design in postopek v Editorju: [`nextion/CLAUDE_DESIGN.md`](nextion/CLAUDE_DESIGN.md).
Pri vseh gumbih vklopi **Send Component ID** ob dogodku *Touch Release*. ESP32 komponente prepozna po
številki strani in ID-ju, zato naj bodo ID-ji točno takšni.

### Stran 0 `main`

| Komponenta | Tip | ID | Pomen |
|---|---|---|---|
| `tStat` | Text | 1 | stanje (npr. „Pripravljen“, „Merim 3/8“, napaka) |
| `tTs` | Text | 2 | t_s (EN 379) |
| `t3x` | Text | 3 | čas do 3 × temno |
| `tDin` | Text | 4 | DIN svetlo → temno |
| `tTemp` | Text | 5 | temperatura kasete / okolice |
| `bMeasure` | Button | 6 | začni meritev (izbrani način) |
| `bMode` | Button | 7 | preklopi način: Zatemnitev / Odpiranje / Prag |
| `bSet` | Button | 8 | na stran `settings` |
| `tMode` | Text | 9 | ime izbranega načina |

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

### Pisave in komunikacija

- **Pisava 0**: 24 px, za rezultat in številke. **Pisava 1**: 16 px, za besedila in oznake grafa. **Pisava 2**: 12 px, za temperaturo in namige.
  **Pisava 3**: 40 px, samo števke na tipkovnici.
  Vse iz pisave Inter Medium (SIL OFL 1.1; sistemske pisave so lastniške). Koordinate in barve: [`nextion/komponente.md`](nextion/komponente.md).
- Pisave 0–2 ustvari v Font Generatorju s kodiranjem **utf-8** (ESP32 pošilja besedila v UTF-8), pisavo 3 z ascii.
- Pisave utf-8 morajo vsebovati še znake `čšžČŠŽ µ ° ± × → Δ – ·`.
- Komunikacija: 115200 baud (`bauds=115200` v Program.s).
- `Send Component ID` vklopi samo za *Touch Release*; ESP32 upošteva le spust.

### Uporaba

- **`bMode`** zamenja način in ga nastavi tudi tipki START: tipka na ohišju sproži isti način kot gumb na zaslonu.
- **`bSet`** odpre nastavitve. ESP32 izpolni številke iz trenutne konfiguracije Pica.
- **`bSave`** prebere številke (`get nIr.val` …) in jih pošlje Picu.
- **`tWifi`** pokaže omrežje in naslov; dotik odpre stran `wifi`.
- Stran **`wifi`** pokaže domače omrežje, stanje, naslov in QR za spletni vmesnik. S stikalom `cAp` vklopiš dostopno točko
  `ADF-Tester` (geslo `adf-tester`) poleg domačega omrežja; takrat je prikazan še QR za priklop telefona.
  Brez domačega omrežja ostane dostopna točka vedno vklopljena; izklop med rezervnim načinom ponovno poskusi domače omrežje.
  Novo domače omrežje nastaviš v spletnem vmesniku.

## Spletni vmesnik

Naslov je `http://adf-tester.local` ali IP naslov s strani `settings`; v načinu dostopne točke je to `http://192.168.4.1`.

- **Meritev**: zagon meritev, sprotni graf (DIN ali optična gostota, prehod ali cel zajem) in povzetek.
- **Izvoz**: CSV (podpičje, decimalna vejica), XLSX (povzetek in krivulja) in PDF (A4 z grafom).
  Vse nastane v brskalniku, zato internet ni potreben.
- **Zgodovina**: shranjene meritve (LittleFS, najstarejše se brišejo, ko zmanjka prostora).
- **Nastavitve**: parametri Pica, meritev svetlobe, kalibracija brez maske, WiFi in ponovni zagon Pica.
