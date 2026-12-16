[English](README.md) | **Slovensko**

# ADF tester – merilnik časa zatemnitve varilnega filtra

Meri, kako hitro avtomatski varilni filter (ADF) preklopi iz svetlega v temno stanje
(cilj: ločljivost ~µs pri preklopu reda 70 µs, razpon do DIN 2 → DIN 12 ≈ 19 000×).

## Arhitektura

```
IR LED ──► senzorji ADF            bela LED ──► [ ADF ] ──► BPW21 ─► TIA (x1) ─► SIG_LO ─┐
  ▲                                                                    └► x101 ─► SIG_HI ─┤
  │ IR_TRIG                                                                               ▼
Raspberry Pi Pico (RP2040): ADC + DMA 2 kanala (~250 kS/s/kanal), povprečenje N meritev
  │ UART
ESP32: spletni vmesnik (graf, zgodovina na microSD, izvoz CSV / XLSX / PDF v brskalniku), zaslon Nextion, e-pošta
```

## Strojna oprema – `hardware/`

| Datoteka | Opis |
|---|---|
| `ADF_tester.kicad_pro`, `ADF_tester.kicad_sch` | KiCad 10 projekt, ena stran A3 |
| `ADF_tester.pdf` | izvoz sheme |
| `fp-lib-table` | projektna knjižnica `project_parts` → `../libraries/footprints/project_parts.pretty` |

ERC: **0 napak, 0 opozoril.** Odtisi so iz standardne knjižnice KiCad, razen WAGO 254
(`libraries/`, prevzeto iz projekta ESP32 CAN, kjer je preverjen na izdelani plošči;
3D modela WAGO 254-846 (CC BY-ND 4.0) zaradi licence ni v repozitoriju, glej PCB – stanje).

### Bloki na shemi
- **Napajanje 5 V** – J1 = 2× WAGO 254-846 (pin 1 +5V, pin 2 GND; končna ploščica 254-400 po želji), PTC varovalka 2 A, TVS SMAJ5.0A, 470 µF 25 V.
  TVS in PTC ščitita pred obrnjeno polariteto le kratko oz. pri napajalniku, ki da > 4 A: napajalnik s 2–3 A PTC ne sproži,
  TVS pa pri tem trajno prevaja (~3 W) in se pregreje. Polariteto preveri pred priklopom, prvi vklop naredi z laboratorijskim napajalnikom (~0,5 A).
  Ločen nizkošumni LDO **LP5907-3.3** (+3.3VA) za analogni del.
- **Fotodioda + TIA** – BPW21 → OPA365 (TIA, Rf 27k ‖ 15p; z U9 še 3k ‖ 47p) → SIG_LO.
  Drugi OPA365 ×101 → SIG_HI. Tretji OPA365 kot pufer VBIAS ≈ 97 mV (izhod nikoli ne sede na 0 V).
  Testne točke TP1–TP5 za osciloskop.
- **Raspberry Pi Pico** – napajanje VSYS prek Schottky diode (USB in 5 V lahko hkrati),
  ADC_VREF = 3,0 V (LM4040), ADC filtri 1k/1n, NTC (J4) za temperaturo **kasete ADF**
  (hitrost tekočega kristala je močno odvisna od temperature; EN 379 meri pri −5, 23 in 55 °C).
- **Zaslon Nextion** – NX4832K035 (3,5", 480×320, dotik) na **J10** (JST XH 4-pin, v vrstnem redu konektorja na Nextionu):
  1 = +5V, 2 = TX Nextiona → ESP32 GP7 (RX2), 3 = RX Nextiona ← ESP32 GP8 (TX2), 4 = GND.
  Level shifter ni potreben: TX Nextiona je 3,3 V, RX je 5 V toleranten. Pred prvim priklopom izmeri TX v mirovanju (~3,3 V).
  Napaja se s +5V plošče (do nekaj sto mA), ne prek modula ESP32. Napajalnik naj ima ≥ 2,5 A, če gre bela LED na maksimum.
- **Temperatura okolice** – Qwiic/STEMMA QT konektor **J9 na ESP32** (GP4 = SDA, GP5 = SCL, pull-up R30/R31 4,7k)
  za SHT45 (temperatura + vlaga) ali TMP117. Napaja ga 3,3 V iz LDO na modulu ESP32, ne Picov 3V3, da ne moti ADC_VREF.
  Senzor naj bo na kablu, stran od Q3 in R16, ki se grejeta. J7 (Pico I2C0, GP8/GP9) ostane kot rezerva.
  **GNDA** (analogna masa ADC) je povezana z GND samo prek Picovega pina AGND.
- **ESP32-S3-Zero (U10) na plošči** – Waveshare, na ženskih letvicah 2× 1×9 (snemljiv, USB-C za programiranje).
  Napaja se s +5 V prek Schottky diode **D5 (1N5819HW, SOD-123)**, ker ima modul USB VBUS zvezan neposredno na pin 5V
  (brez diode) – brez D5 bi USB-C med programiranjem napajal celo ploščo oz. bi se napajalnik in USB „tepla“.
  Na pinu 5V je zato ~4,45–4,7 V; 3,3 V naredi LDO na modulu (ME6217C33, 800 mA, padec ≤ ~0,3 V pri 250 mA), kar je dovolj.
  Dodatni regulator (LD29150) ni potreben.
  **Predelava modula:** na CHIP_PU (EN) ima modul le R2 10 kΩ na 3V3 in tipko RST, kondenzatorja ni. Pri počasnem
  dvigu napajanja (npr. vklop laboratorijskega napajalnika) se ESP32 zato obesi (RGB LED ostane temna), pri hitrem se
  zažene (preverjeno 19. 11. 2026). Popravek: 10 µF (rezervni CL21A106 0805) med RESET in GND; τ = 10 kΩ · 10 µF
  ≈ 100 ms pokrije dvig do nekaj 100 ms. EN je dostopen le na tipki **RESET** (ob USB-C, na strani pinov TX/RX/13/12)
  in R2; spodnji pini modula so GPIO (GP45 je zagonski pin, nanj nič). Kondenzator: en konec na ohišje USB-C (po shemi
  modula GND – prej preveri 0 Ω do pina GND), drugi s kratko izolirano žico na priključek tipke RESET na strani EN
  (brez napajanja ~10 kΩ do pina 3V3, ne 0 Ω do GND). Tako ostane modul snemljiv. Druga možnost je GND konec **C27** na
  plošči (ob pinih 5V/GND, konec proti GND pinu modula; drugi konec C27 je 5 V), z ~2 cm žico čez modul. Ne na tipko
  BOOT – ta bi ob vklopu držala IO0 nizko. Dodano in preverjeno 19. 11. 2026: tudi pri počasnem vklopu
  laboratorijskega napajalnika se ESP32 vsakič zažene.
  Povezave: GP13 = RX1 ← Pico TX, GP12 = TX1 → Pico RX, GP11 = READY (vhod), GP10 = START (prek R20),
  GP6 = ESP_RUN (reset Pica prek Q1), GP4/GP5 = SDA/SCL (Qwiic J9), 3V3 modula → J9, GP7/GP8 = RX2/TX2 (Nextion J10).
  UART0 (GP43/44) je namenoma prost, ker ROM ob zagonu tja izpiše sporočila.
- **Začetek meritve** – SMD tipka SW1, tipka na ohišju (J8, JST XH) **ali** ESP32 (GP10 prek R20 1k); vse vzporedno na GP3, aktivno nizko.
  ESP32 lahko meritev sproži tudi z ukazom po UART (gumbi za meritev na spletni strani in zaslonu), brez te linije.
- **Samodejni preklop ojačanja (U9, TMUX1101)** – GAIN_LO (GP12) vklopi vejo 3k ‖ 47p vzporedno z 27k ‖ 15p:
  GAIN_LO = 0 → Rf 27k (šibka svetloba, do ~100 µA, ~300–390 kHz), GAIN_LO = 1 → Rf ≈ 2,7k (močna svetloba, ~1 mA, ~950 kHz).
  FW izmeri svetlo stanje in izbere območje (cilj: TP1 ~2–2,8 V). Privzeto (R29 pull-down) je visoko ojačanje.
  TMUX1101 ima 3 pA uhajanja, zato ne pokvari meritve pri nA. Prej je bil tu ročni mostiček JP1.
- **IR LED – nastavljiv tokovni ponor** – OPA365 (U8) + SI2300DS (Q2) + 1 Ω (R23): tok = V(IR_LEVEL)/1 Ω = 0–300 mA.
  IR_LEVEL je PWM (~100 kHz, GP13) skozi RC (R24/R26/C26, 0–0,3 V). IR_TRIG sklene Q5 (zaporedno stikalo na nastavitvi);
  C12/R10 strojno omejita impulz na ~20 ms. TP4 = tok IR (1 V/A), prikladno za osciloskop in za točen t0.
  Uporaba: prag občutljivosti ADF in odvisnost časa preklopa od jakosti bliska. 2 LED zaporedno; pri >200 mA le kratki impulzi.
- **Bela LED** – linearni tokovni ponor (MCP6001 + IRLR024N + 0,47 Ω), brez PWM, nastavljivo 175–940 mA z RV1,
  privzeto ugasnjena (WLED_OFF, pull-up R19 4,7k).
  WLED_OFF = 1 nastavitev le potegne na ~0 V, zato ostane tok do ~13 mA (offset MCP6001 ±4,5 mV + Rds Q4 × 85 µA, deljeno z 0,47 Ω).
  To bi pokvarilo ničlo „LED ugasnjena“, ki jo FW odšteje pri temnem stanju. Zato je **100 Ω vzporedno z belo LED**
  (na LED ploščici, do takrat spajkan čez J6): pri ostanku toka je na njem ≤ 1,3 V in LED ostane temna;
  pri prižgani LED vzame ~30 mA in ~0,1 W (0805 zadošča).

### Pico GPIO
| GPIO | Funkcija | GPIO | Funkcija |
|---|---|---|---|
| GP0 | UART TX → ESP32 | GP8 / GP9 | I2C0 SDA / SCL (Qwiic J7, rezerva) |
| GP1 | UART RX ← ESP32 | GP26 / ADC0 | NTC (kaseta ADF) |
| GP2 | READY → ESP32 | GP27 / ADC1 | SIG_LO (×1) |
| GP3 | START (SW1 ali ESP32, aktivno 0, notranji pull-up) | GP28 / ADC2 | SIG_HI (×101) |
| GP4 | IR_TRIG (1 = IR vklopljen) | GP12 | GAIN_LO (1 = nizko ojačanje) |
| GP5 | WLED_OFF (1 = ugasnjena) | GP13 | IR_LEVEL (PWM ~100 kHz) |
| GP23 (interno) | = 1 → PWM način regulatorja (manj šuma) | | |

## Kaj še potrebuješ (poleg Pica, ESP32 in BPW21)

Celoten seznam za TME s simboli, zalogo in cenami (29. 10. 2026) ter seznam za košarico: [`fab/NAROCILO_TME.sl.md`](fab/NAROCILO_TME.sl.md).

### Na plošči (ključni deli, zaloga TME 19. 10. 2026)
| Del | Kos | TME | Opomba |
|---|---|---|---|
| OPA365AIDBVR | 4 | 2638 kos, 1,84 € | TIA, ×101, VBIAS, IR ponor |
| TMUX1101DBVR | 1 | 162 kos, 1,64 € | preklop ojačanja TIA |
| LP5907MFX-3.3/NOPB | 1 | 1554 kos, 0,54 € | analogni 3,3 V |
| LM4040D30IDBZR | 1 | **samo 20 kos**, 0,99 € | ADC referenca |
| MCP6001T-I/OT | 1 | 944 kos, 0,25 € | tokovni ponor LED |
| IRLR024NTRPBF | 1 | 10225 kos, 0,62 € | D-PAK, ~1,2 W |
| SI2300DS-T1-GE3 | 1 | 3604 kos | IR tokovni ponor (AO3400A ni naročljiv) |
| 2N7002 (npr. 2N7002-DIO) | 3 | na zalogi | Q1, Q4, Q5 |
| SS14 (npr. SS14-TSC) | 2 | 213 kos | |
| 1N5819HW-7-F | 1 | 21749 kos, 0,33 € | D5, napajanje ESP32 (SOD-123) |
| SMAJ5.0A (npr. SMAJ5.0A-BOU) | 1 | 116 kos | |
| MF-MSMF200-2 | 1 | **samo 9 kos** | PTC 1812, 2 A |
| BLM21PG221SN1D | 1 | na zalogi | feritna perla |
| Bourns 3296W-1-502LF | 1 | 2728 kos, 1,68 € | večobratni trimer 5k |
| WAGO 254-846 (+ 254-400) | 2 (+ 1) | 5428 kos, 0,53 € (min. 2) / 254-400 trenutno ni na zalogi | J1: +5V in GND; končna ploščica po želji, na strani pina 1 |
| JST XH 2-pin (B2B-XH-A) | 4 | 71343 kos, 0,07 € | J4 NTC, J5 IR LED, J6 bela LED, J8 tipka na ohišju |
| JST XH 4-pin (B4B-XH-A) | 1 | 48491 kos, 0,11 € | J10 Nextion, pini v vrstnem redu Nextiona (kabel 1:1) |
| C&K PTS645 SMD 6×6 | 1 | – | SW1 (odtis SW_SPST_PTS645Sx43SMTR92) |
| Ženska letvica 1×10, 2,54 mm (ZL262-10SG), prerezana na 1×9 | 2 | 1×9 (ZL262-9SG) ni na zalogi | podnožje za ESP32-S3-Zero; odrezani konec proti USB-C (pin 1) |
| Moška letvica 2,54 mm | 2× 1×20 + 2× 1×9 | – | samo če Pico ni Pico H oz. ESP32-S3-Zero ni različica -M (z letvicami) |
| JST SH 4-pin pokončni (BM04B-SRSS-TB) | 2 | 3274 kos, 0,39 € | Qwiic I2C: J7 (Pico) in J9 (ESP32), SMD, kabel od zgoraj |
| Pasivni deli 0805, 2× 2512, elektroliti | – | – | glej BOM v KiCad |

C9, C10, C17, C18, C25 morajo biti **C0G/NP0**. 2512: R11 (3R3), R16 (0R47), R23 (1R).

### Konektorji in kabli (zaloga TME 21. 10. 2026, cene brez DDV)
| Konektor | Na kablu | Kos | TME | Opomba |
|---|---|---|---|---|
| J1 +5V / GND (WAGO 254) | gola žica 0,5–2,5 mm² (AWG 20–12) | 2 žili | – | npr. 0,75 mm² iz napajalnika, brez tulca |
| J4, J5, J6, J8 (XH 2-pin) | **LCM-100-SYNC** (Mechatronix): 1 m, XHP-2 na obeh koncih, AWG 22 | 2 | 54 kos, 2,07 € | vsak kabel prereži na pol → 4 repki po 50 cm, brez krimpanja; AWG 22 je dovolj tudi za belo LED |
| ↳ ali krimpaš sam | XHP-2 + SXH-001T-P0.6 (AWG 28–22) | 4 + 8 | 71104 kos, 0,06 € / 338626 kos, 0,03 € | |
| J10 Nextion (XH 4-pin) | 2× XHP-4 + 8× SXH-001T-P0.6, 4 žile AWG 26–22, ožičeno **1:1** | 2 + 8 | 41822 kos, 0,05 € | ali originalni kabel Nextiona: konec za zaslon obdrži, drugega po potrebi zamenjaj z XHP-4; pred prvim vklopom preveri +5V/GND z multimetrom |
| J9 (in rezervni J7) Qwiic (SH 4-pin) | gotov Qwiic / STEMMA QT kabel **≥ 200 mm** | 1 (+1) | **TME jih nima** | naroči skupaj s senzorjem (Adafruit, SparkFun, Pimoroni …); do rež v podnožju je ~165 mm, zato 50–150 mm ne zadošča |
| ↳ ali krimpaš sam | SHR-04V-S-B + SSH-003T-P0.2H (AWG 32–28) | 1 + 4 | 18907 kos, 0,08 € / 117769 kos, 0,15 € (0,04 € od 10) | kontakti so drobni, krimpanje je zoprno |
| Klešče (če krimpaš) | Engineer PA-09 (FUT.PA-09): AWG 32–20, pokrije XH in SH | 1 | 352 kos, 48,37 € | originalne JST klešče (WC-110 za XH) stanejo ~490 € |

Brez krimpanja (2× LCM-100-SYNC + originalni kabel Nextiona + gotov Qwiic kabel) stane kabelski del pri TME ~4 €.

### Izven plošče
- **Bela LED** 1–3 W na alu zvezdi + hladilnik (+ po želji leča za zbiranje svetlobe na BPW21).
  Vzporedno z LED **upor 100 Ω 0805** (rezervni RC0805FR-07100R), da je LED pri WLED_OFF = 1 res temna (glej Bloki na shemi).
- **IR LED** 2× TSAL6100 (940 nm, ±10°) ali SFH 4550 (860 nm, zelo ozek snop ±3°).
- **NTC 10k** (npr. NTCLE100E3103JB0) – pritrjen ob kaseto ADF.
- **Senzor okolice**: Qwiic/STEMMA QT modul SHT45 ali TMP117 na J9 (ESP32) + Qwiic kabel (glej zgoraj).
- **Zaslon**: Nextion NX4832K035 na J10 (kabel glej zgoraj).
- **Napajalnik 5 V / ≥ 2 A** z golima žicama v WAGO J1.
- **Ohišje** ([`ohisje/README.sl.md`](ohisje/README.sl.md)): natisnjena glava, na katero natakneš masko.
  - Tiskanina je v glavi na saneh, BPW21 v zatesnjenem nosu ob notranji leči.
  - Bela LED v cevki (ne sveti na senzorje ADF) in IR LED sta na stojalu pred masko.
  - Nextion je v svojem ohišju.
- Priporočeno: osciloskop za prvi zagon (TP1, TP2, TP4, TP5 = GND).

## Preverjeno po izkušnjah iz projekta ESP32 CAN
- **Polarnost** (iz netliste, ne iz simbola): D1 K→+5V, D2 A→+5V / K→VSYS, D4 K→gate / A→GND,
  D3 (BPW21) A→GND / K→TIA, elektroliti + na +5V, SOT-23 FET 1=G 2=S 3=D, D-PAK 1=G 2=D 3=S. ✔
  **BPW21-O: jeziček na ohišju = anoda.** Preverjeno 18. 11. 2026 na sestavljeni plošči: z jezičkom ob `K` je svetloba
  bele LED potisnila izhod TIA na 0 V (fototok v napačno smer), multimeter pa prevaja, ko je + na nožici ob jezičku.
  Prej smo iz ams-OSRAM „Package marking: Cathode“ sklepali obratno; KiCadov originalni odtis (jeziček pri pinu 1 = anodi) je bil pravilen.
  V `TO-5-2_Window_LargePads` sta jeziček (sitotisk, Fab, courtyard, 3D) in oznaka `K` pri padu 2 (K → TIA), zato je
  **jeziček na sitotisku na napačni strani** – v odtisu ga je treba premakniti k padu 1. Do takrat: katodo vstavi v pad `K`,
  jeziček je nasproti oznake. Pred spajkanjem preveri z multimetrom (dioda test, okence pokrito): ~0,5 V, ko je rdeča sonda na anodi.
- **Senzor BPW21 (ams-OSRAM, TME: BPW21-O)** – V(λ) filter je pravi za EN 379, ki DIN definira s svetlobno prepustnostjo.
  Hitrost 1,5 µs je dovolj, ker je ADC (2–4 µs) počasnejši in maske preklapljajo v 30–100 µs.
  Pri 850–1000 nm ima še ~10–14 % občutljivosti, vendar je nosilec zasnovan tako, da IR ne pride ne skozi kaseto ne okoli nje.
  FW vseeno lahko posname kontrolni posnetek samo z IR (bela LED ugasnjena) in opozori, če je IR presluh nad šumom.

  Alternativa v istem ohišju je Vishay BPW21R (420–675 nm), vendar pred zamenjavo preveri njeno kapacitivnost in hitrost.
  V svetlem stanju ciljaj na 0,3–1 mA fotokoka; občutljivost med kosi se razlikuje do 3×.
- **Napajalni scenariji**
  - samo 5 V na J1: deluje vse (Pico prek D2 → VSYS);
  - samo USB na Picu: deluje le Pico (programiranje), analogni del in LED sta brez napajanja (D2 blokira povratno napajanje).
    Pico pa prek GP0 (TX) in GP2 (READY), ki mirujeta visoko, napaja ESP32 skozi njegove zaščitne diode → pri delu s Picom
    prek USB plošča naj bo pod napetostjo na J1 ali pa ESP32 sname s podnožja;
  - ESP32 na svojem USB, plošča brez napajanja: ESP32 TX napaja Pico prek zaščitnih diod GPIO1 → pri programiranju ESP32 naj bo plošča pod napetostjo;
  - ESP32-S3-Zero nima diode med USB VBUS in pinom 5V (preverjeno v Waveshare shemi) → D5 na plošči; USB-C na ESP32 in napajalnik sta lahko priklopljena hkrati.
- **Stanja ob zagonu**: WLED_OFF ima pull-up R19 4,7k (LED ugasnjena; RP2040 ima med resetom, zagonom in v BOOTSEL vklopljen
  pull-down 50–80 kΩ, ki bi 100k premagal), IR je kapacitivno sklopljen (ne more ostati vklopljen), RUN ima pull-down na vratih Q1, START ima notranji pull-up (ESP32 naj ga vodi kot open-drain). ✔
- **Moč uporov**: R16 0,42 W v 2512; R11 0,3 W in R23 0,09 W med impulzom pri 300 mA (2512); ostali < 0,05 W. ✔

## PCB – kontrolni seznam
**Izdelava (JLCPCB, po izkušnjah iz projekta ESP32 CAN)**
- 2 sloja z neprekinjeno maso spodaj zadostujeta; 4 sloji (Sig/GND/PWR/Sig) so boljši za TIA in pri JLC poceni. HASL je dovolj (ni fine pitch), ENIG po želji.
- Če naročaš montažo (PCBA): **Part Placement Confirmation = Yes**; 3D predogled po uploadu ni prava postavitev.
  JLC je SOT-23 in JST obračal za 180°, SOIC za +90° → vse preveri v potrditvi postavitve.
  JLC montira iz LCSC (ne TME) → v BOM dodaj stolpec „LCSC Part #“. Ročno spajkane dele daj v ločen BOM/CPL.
- JLC doda tehnološke robove, če so SMD deli tik ob robu; namerni izrezi na Edge.Cuts → napiši v Remark.
- Uvoz v SLO (DHL): IOSS pokrije DDV, od 1. 7. 2026 še carina 3 € na tarifno oznako.

**KiCad 10**
- Osnovna pravila so v `.kicad_pro` (board.design_settings.rules), net classes v `net_settings`; napolni seznam `track_widths`.
- Lastna pravila v `.kicad_dru`: ena napačna lastnost pokvari celo datoteko; `kicad-cli pcb drc` jo **tiho** preskoči → preveri s „kanarčkom“.
- R16, Q3 in J1 nosijo ~1 A. Na tej plošči imajo thermal relief (reža 0,4 mm, kraki 0,5 mm), kar je za ta tok dovolj
  in olajša ročno spajkanje; `zone_connection solid` bi bil potreben šele pri večjem toku.
- U8/Q2/R23 (IR ponor): kratka zanka, R23 s Kelvinovo povezavo do R27; C25 po potrebi prilagodi (hitrost/stabilnost).
- Pred DRC in gerberji ponovno zalij cone (B); `kicad-cli pcb export gerbers --check-zones`.
- JLC: steza/razmik 0,10 mm, via 0,15 mm, PTH obroček ≥ 0,20 mm. Gerberji: Protel končnice, brez X2, format 4.6; drill Excellon mm, PTH/NPTH ločeno.
- Skripta za izvoz: `fab/make_fab.py`.

**Postavitev**
- TIA: vozlišče −IN pri U2 čim krajše (BPW21, R3/C9, R4/C10 in U9 tik ob U2); okoli njega **guard ring na potencialu VBIAS**;
  krmilna linija GAIN_LO naj ne teče ob vozlišču −IN;
  pod TIA neprekinjena masa; digitalni signali stran. Po spajkanju **očisti flux** (ostanki puščajo pri nA).
- GNDA speljati ločeno do Picovega pina AGND.
- Q3 in R16 potrebujeta baker za hlajenje (~1,2 W).
- BPW21 na strani plošče, ki gleda proti ADF.
- J1 (WAGO 254): ohišje moli 1,7–4,2 mm čez rob plošče; na strani pina 1 pusti 1,5 mm za končno ploščico
  in jo postavi kot odtis `project_parts:TerminalBlock_WAGO_254_EndPlate` (isti x, y, zasuk kot J1), da DRC ujame trk.
- Luknje M3: do roba ~6,5 mm za podložko; obris z okroglimi merami in vzporednimi robovi.
- 3D/STEP za ohišje: `kicad-cli pcb export step`; 3D modele preveri po nožicah, ne po bounding boxu.

## PCB – stanje
- `hardware/ADF_tester.kicad_pcb`: 170 × 50 mm, 4 sloji (F.Cu / In1 GND / In2 +5V in +3.3VA / B.Cu), zaobljeni robovi, 4× M3.
  `ADF_tester_3D_top.png` je 3D pogled od zgoraj.
- **Zvezana:** 0 nepovezanih povezav, DRC brez napak in brez opozoril.
  Parity s shemo: odtisi in neti se ujemajo; razlikujejo se le opisna polja (Description, Datasheet, MPN) – v KiCadu jih prenese F8 (Update PCB from Schematic).
  Od 5. 11. 2026 se razlikujejo še vrednosti R19 (100k → 4,7k) in C1 (10 V → 25 V) ter MPN J1. Vrednosti so samo na F.Fab,
  zato F8 ne spremeni gerberjev; dokler ga ne narediš, `make_fab.py` (DRC z `--exit-code-violations`) javi 3 parity opozorila.
- D5 je ob ESP32 (anoda z vijo na +5V ravnino In2). Peta luknja, dodana ročno, je preimenovana v **H5** (prej podvojena H4 – zaradi tega izvoz za Freerouting ni deloval).
- Postopek vezave: vsak SMD pad na GND/+5V/+3.3VA ima kratek izhod z vijo v notranjo ravnino (skripta),
  signale je zvezal Freerouting 2.5.0 (Java 25). Vije na močnostnih netih so 0,8/0,4 mm.
- BPW21 na ozkem koncu (pada Ø2,4 mm, nožici vzporedno z robom, da ga lahko upogneš navzven), TIA tik ob njem.
  **Montaža na sestavljeni plošči:** nožici ležita ravno po zgornji strani plošče in gresta čez ozki rob; ohišje leži z
  osjo v ravnini zgornjega bakra, okno gleda vzdolž plošče navzven, zadnja stran prirobnice je ~5 mm pred robom.
  Za to montažo je narejen nos v ohišju glave (`ohisje/glava`, parametra `bpw_gap` in `bpw_z`).
  3D model v KiCadu je še iz prvotnega načrta: upognjen za 90° navzven, os 5,5 mm nad ploščo, okno 1,5 mm čez rob.
  Je splošni TO-5 z ohišjem 6,6 mm; pravi BPW21 je krajši (3,0–3,4 mm od prirobnice do čela, datasheet str. 8).
  Zato se v Fusionu model prekriva z nosom glave; to ni napaka.
- STEP za ohišje (Fusion): `kicad-cli pcb export step --subst-models --user-origin 100x150mm -f -o hardware/ADF_tester.step hardware/ADF_tester.kicad_pcb`.
  Izhodišče je spodnji levi vogal plošče (X desno, Y gor, Z iz zgornje strani). Datoteka ni v gitu (model WAGO se ne sme deliti).
  Brez modela sta F1 (PTC 1812, 4,5 × 3,2 mm, nizek) in EP1 (končna ploščica WAGO 254-400).
  Vozlišče −IN je dolgo ~15 mm in nima guard ringa; za nA območje je to sprejemljivo, po želji ga v KiCadu skrajšaj.
- ESP32-S3-Zero na sredini zgornjega roba: izrez 12 × 4,5 mm in območje brez bakra pod anteno; USB-C kaže proti sredini, pas pod njim je prost.
- Raspberry Pi Pico (RP2040, brez antene): odtis `project_parts:RaspberryPi_Pico_THT_NoAntenna` brez območja za anteno Pica W.
- FB1 je na +5V delu notranje ravnine, R17/R19 na +3.3VA delu, da se lahko povežeta na ravnino z vijo.
- Simbol in odtis za ESP32-S3-Zero sta v `libraries/` (mere iz Waveshare risbe: 18 × 23,5 mm, vrsti 15,24 mm, prvi pin 1,59 mm od roba).
  3D model modula je `libraries/3dmodels/ESP32-S3_Zero.step` (vir: GitHub Person20020/Waveshare_ESP32-S3-Zero).
  Tega modela in modela `WAGO_254-846.stp` (wago.com) zaradi licence ni v repozitoriju: prenesi ju v `libraries/3dmodels/`,
  sicer ju KiCad v 3D pogledu in izvozu STEP izpusti.
  Odtis ima še ženski letvici 1×9 (8,5 mm) in moški letvici modula (2,5 mm distančnik). Spodnja stran modula je zato 11 mm nad ploščo,
  kar je pomembno pri 3D tiskanem nosilcu (`kicad-cli pcb export step`).
- **Sitotisk:** oznake 1,0 mm / 0,15 mm (TP4 in okvir J9/J10 0,9 mm), vodoravno ali navpično (berljivo od spodaj/desno), tik ob svojem elementu,
  ne pod ohišji, ne čez pade in vsaj 0,5 mm narazen.
  - Konektorji imajo funkcijo in pinout:
    - J1: `+5V` / `GND` ob sponkah.
    - J5 `IR LED` in J6 `BELA LED`: `+` / `-` ob pinih.
    - J7: `GND 3V3 SDA SCL` v vrstnem redu pinov.
    - J4: `NTC`.
    - J8: `TIPKA`.
  - Testne točke imajo signal (`TP1 TIA`, `TP2 x101`, `TP3 VBIAS`, `TP4 I_IR 1V/A` v dveh vrsticah, `TP5 GND`).
  - Pod ESP32 je oznaka `USB-C` za pravilno orientacijo (vidna, ko je modul snet).
  - Kombinirana besedila uporabljajo `${REFERENCE}` / `${VALUE}`, zato ostanejo usklajena s shemo.
    Vsa besedila so del odtisov in se premikajo skupaj z elementi.
  - J9 in J10 sta preblizu za oznake ob konektorju, zato imata skupen „kupček“ (okvir s pinoutoma in črtama do konektorjev) pod njima.
  - Silk obrisi A1 (Pico), U10 (ESP32) in EP1 so obrezani ob robu plošče oz. ob J1. Enako je popravljeno v knjižnici `project_parts`.
- **Izdelava:** gerberji, šablona, risba za sestavo in seznam delov so v `fab/`; navodila za naročilo so v `fab/NAROCILO_JLCPCB.sl.md`.
  Po vsaki spremembi plošče znova zaženi `fab/make_fab.py`.

## Stanje

1. **PCB** – izdelana in sestavljena, deluje. Na sestavljeni plošči sta dve predelavi (glej Bloki na shemi):
   10 µF na EN modula ESP32-S3-Zero in 100 Ω vzporedno z belo LED (na LED ploščici, R19 je 4,7k).
   Odprto: v odtisu `TO-5-2_Window_LargePads` je jeziček BPW21 na sitotisku na napačni strani (glej zgoraj).
2. **Firmware** (`firmware/`, opis in protokol: [`firmware/README.sl.md`](firmware/README.sl.md)) – deluje na strojni opremi:
   - `pico/`: zajem ADC prek DMA, proženje IR na točnem vzorcu, preklop obsega in izračun časov po EN 379;
   - `esp32/`: spletni vmesnik z grafom, zgodovino na microSD in izvozom CSV / XLSX / PDF (slovensko ali angleško),
     zapisnik maske, e-pošta, profili mask, čarovnik za novo masko, luč v prostoru prek Home Assistanta in
     posodobitve ESP32, Pica in zaslona prek WiFi;
   - `nextion/`: projekt zaslona je generiran iz `spec.json`, s svetlostjo in spanjem zaslona.
3. **Ohišje** – glava za masko, stojalo za LED in ohišje zaslona: [`ohisje/README.sl.md`](ohisje/README.sl.md).

## Licenca

Vse je odprto, z navedbo vira: firmware in programi MIT, elektronika CERN-OHL-P-2.0, ohišje in dokumentacija
CC BY 4.0; pisava Inter na zaslonu je pod OFL 1.1, ikone pod Apache 2.0. Podrobno: [`LICENSE.md`](LICENSE.md).
