[English](SESTAVA.md) | **Slovensko**

# Sestava po vrečkah – ročno spajkanje s simboli TME

Seznam za mizo: en korak = ena skupina delov, ena vrstica v tabeli = ena vrečka TME.
Simboli so iz [`NAROCILO_TME.sl.md`](NAROCILO_TME.sl.md), oznake iz `ADF_tester_BOM.csv`.

Kje je kateri del, pokaže interaktivna karta [`SESTAVA_karta.sl.html`](SESTAVA_karta.sl.html) (odpri v brskalniku):
klikni vrečko in na plošči zasvetijo mesta, klikni del in pokaže, kaj gre tja; pin 1, katodo in plus označi z obročem.
Oznake so tudi na sitotisku ob delih ter v `ADF_tester_sestava_zgoraj.pdf` in `ADF_tester_sestava_spodaj.pdf`.

> Ta seznam in karta sta generirana iz [`make_sestava_karta.py`](make_sestava_karta.py) (seznam `STEPS`).
> Spremembe vnesi tam in zaženi `"C:/Program Files/KiCad/10.0/bin/python.exe" fab/make_sestava_karta.py`.

**Vrstni red na kratko:** SMD deli od nizkih proti visokim (upori, kondenzatorji, SOT-23, diode, močnostni deli,
JST SH), nato pregled in čiščenje, nato tipka in THT deli, prvi vklop brez Pica in ESP32, na koncu Pico, ESP32 in BPW21.

Pravila za vse korake:
- **Odpri samo eno vrečko naenkrat**, zaspajkaj vse njene dele in jo zapri. Keramični kondenzatorji 0805 nimajo napisa,
  SOT-23 iz različnih vrečk so si zelo podobni: pomešanih ne ločiš več.
- Oznake iz stolpca *Oznake* si napiši na vrečke, preden začneš.
- SMD del: en pad pocini, del s pinceto potisni v stopljen cin, nato zaspajkaj še drugo stran (pri čipih ostale pine).

## 1. Upori 0805

Upori niso polarizirani. Vrednost preveri po napisu (štiri številke, zadnja pove število ničel). Postopek za vse SMD dele: en pad pocini, del s pinceto potisni v stopljen cin, nato zaspajkaj še drugo stran.

| ✓ | Simbol TME | Del | Opis | Oznake | Kos | Pazi |
|---|---|---|---|---|---|---|
| ☐ | `RC0805FR-071K` | 1k | napis 1001 | R2, R6, R7, R8, R15, R18, R20, R24, R27 | 9 |  |
| ☐ | `RC0805FR-074K7` | 4,7k | napis 4701 | R19, R21, R22, R30, R31 | 5 | R30 in R31 sta spodaj: zaspajkaj ju zdaj, ko je zgornja stran še prazna. R19 je 4,7k, ne 100k. |
| ☐ | `RC0805FR-07100K` | 100k | napis 1003 | R5, R12, R28, R29 | 4 |  |
| ☐ | `RC0805FR-0710K` | 10k | napis 1002 | R10, R13 | 2 |  |
| ☐ | `RC0805FR-07100R` | 100 Ω | napis 1000 | R14, R26 | 2 | Tretji kos shrani za belo LED (zadnji korak). |
| ☐ | `RC0805FR-0733K` | 33k | napis 3302 | R1 | 1 |  |
| ☐ | `RC0805FR-0727K` | 27k | napis 2702 | R3 | 1 |  |
| ☐ | `RC0805FR-073K` | 3k | napis 3001 | R4 | 1 |  |
| ☐ | `RC0805FR-07220R` | 220 Ω | napis 2200 | R9 | 1 |  |
| ☐ | `RC0805FR-0739K` | 39k | napis 3902 | R17 | 1 |  |
| ☐ | `RC0805FR-0747R` | 47 Ω | napis 47R0 | R25 | 1 |  |

## 2. Kondenzatorji 0805 in feritna perla

Keramični kondenzatorji nimajo napisa: odpri samo eno vrečko naenkrat in jo takoj zapri. C9, C10, C25 in C17/C18 so C0G v TIA in filtrih; zamenjava z X7R pokvari meritev.

| ✓ | Simbol TME | Del | Opis | Oznake | Kos |
|---|---|---|---|---|---|
| ☐ | `CL21B104KBCNNNC` | 100 nF | X7R | C7, C8, C11, C14, C16, C19, C22, C23, C24 | 9 |
| ☐ | `CL21B105KAFNNNE` | 1 µF | X7R | C3, C4, C6, C15 | 4 |
| ☐ | `CL21B225KAFNNNE` | 2,2 µF | X7R | C12 | 1 |
| ☐ | `CL21A106KAYNNNE` | 10 µF | X5R, 0805 | C26 | 1 |
| ☐ | `C0805C150J5GAC` | 15 pF | C0G – TIA | C9 | 1 |
| ☐ | `CL21C470JBANNNC` | 47 pF | C0G – TIA | C10 | 1 |
| ☐ | `C0805C102J5GAC` | 1 nF | C0G | C17, C18, C20 | 3 |
| ☐ | `CL21C221JBANNNC` | 220 pF | C0G | C25 | 1 |
| ☐ | `BLM21PG221SN1D` | FB1 | feritna perla 220 Ω | FB1 | 1 |

## 3. Kondenzatorja 1206

| ✓ | Simbol TME | Del | Opis | Oznake | Kos |
|---|---|---|---|---|---|
| ☐ | `CL31B106KAHNNNE` | 10 µF | X7R, 1206 | C2, C27 | 2 |

## 4. Tranzistorji in čipi SOT-23

Najprej zaspajkaj en sam pin, preveri, da vse nožice ležijo na padih, nato ostale. Na karti obroč označi pin 1. SOT-23 iz različnih vrečk so si zelo podobni: ena vrečka naenkrat.

| ✓ | Simbol TME | Del | Opis | Oznake | Kos |
|---|---|---|---|---|---|
| ☐ | `2N7002-7-F` | 2N7002 | N-MOSFET, SOT-23 | Q1, Q4, Q5 | 3 |
| ☐ | `SI2300DS-T1-GE3` | SI2300 | N-MOSFET, SOT-23 | Q2 | 1 |
| ☐ | `LM4040D30IDBZR` | LM4040 3,0 V | referenca, SOT-23 | U6 | 1 |
| ☐ | `LP5907MFX-3.3/NOPB` | LP5907 3,3 V | LDO, SOT-23-5 | U1 | 1 |
| ☐ | `OPA365AIDBVR` | OPA365 | op. ojačevalnik, SOT-23-5 | U2, U3, U4, U8 | 4 |
| ☐ | `MCP6001T-I/OT` | MCP6001 | op. ojačevalnik, SOT-23-5 | U5 | 1 |
| ☐ | `TMUX1101DBVR` | TMUX1101 | analogno stikalo, SOT-23-5 | U9 | 1 |

## 5. Diode

Črta na ohišju diode je katoda K. Na karti je pri katodi obroč in črta, tako kot na diodi; na sitotisku je to stran, kjer je okvir zaprt s prečno črto. Ko plošča leži kot na karti, so katode levo (D1, D4) ali zgoraj (D2, D5). Če črte ne vidiš, izmeri z multimetrom v načinu za diode: ko kaže ~0,2–0,7 V, je rdeča sonda na anodi, črna na katodi.

| ✓ | Simbol TME | Del | Opis | Oznake | Kos |
|---|---|---|---|---|---|
| ☐ | `SMAJ5.0A-13-F` | SMAJ5.0A | TVS 5 V, SMA | D1 | 1 |
| ☐ | `SS14-TSC` | SS14 | Schottky, SMA | D2, D4 | 2 |
| ☐ | `1N5819HW-7-F` | 1N5819HW | Schottky, SOD-123 | D5 | 1 |

## 6. Močnostni deli

Q3 in upori 2512 ležijo na velikih bakrenih ploskvah, ki odvajajo toploto: široka konica, ~380 °C, ali ploščo prej segrej z vročim zrakom. R11, R16 in R23 so vsi 2512, zato preveri napis.

| ✓ | Simbol TME | Del | Opis | Oznake | Kos |
|---|---|---|---|---|---|
| ☐ | `MF-MSMF200-2` | PTC 2 A | varovalka, 1812 | F1 | 1 |
| ☐ | `RC2512FK-071RL` | 1 Ω | 2512, napis 1R00 | R23 | 1 |
| ☐ | `ERJ1TRQFR47U` | 0,47 Ω | 2512, napis R47 | R16 | 1 |
| ☐ | `PWR2512-3R3-1%` | 3,3 Ω | 2512, napis 3R30 | R11 | 1 |
| ☐ | `IRLR024NTRPBF` | IRLR024N | N-MOSFET, D-PAK | Q3 | 1 |

## 7. Konektorja JST SH

Raster 1,0 mm. Dodaj fluks, najprej zaspajkaj oba pritrdilna pada ob strani, nato štiri pine. Mostiček odstrani s fluksom in pletenico.

| ✓ | Simbol TME | Del | Opis | Oznake | Kos |
|---|---|---|---|---|---|
| ☐ | `BM04B-SRSS-TB` | JST SH 4-pin | Qwiic | J7, J9 | 2 |

## 8. Pregled in čiščenje

Preden gredo na ploščo THT deli in tipka.

- ☐ **Mostički** (z lupo): J7, J9, U1, U2, U3, U4, U5, U8, U9
- ☐ **Fluks okoli TIA** (IPA ali ultrazvok): U2, R3, C9, R4, C10, U9. Ostanki fluksa tu puščajo pri nA tokovih. Ultrazvok le zdaj, ko tipke še ni na plošči.

## 9. Tipka in THT

THT spajkaš s spodnje strani, zato preklopi karto na Spodaj. Pini na masi in +5V so na ravninah: večja konica, ~350–380 °C.

| ✓ | Simbol TME | Del | Opis | Oznake | Kos | Pazi |
|---|---|---|---|---|---|---|
| ☐ | `PTS645SM43SMTR92` | Tipka 6×6 | SMD, zgoraj | SW1 | 1 | Po čiščenju: tipka ne prenese IPA in ultrazvoka. Grej na kratko. |
| ☐ | – (žica Ø0,8–1 mm) | Testne zanke |  | TP1, TP2, TP3, TP4, TP5 | 5 | Odrezane nožice uporov so dovolj. |
| ☐ | `B2B-XH-A` | JST XH 2-pin |  | J4, J5, J6, J8 | 4 | Zaklep obrni tako kot na sitotisku. |
| ☐ | `B4B-XH-A` | JST XH 4-pin |  | J10 | 1 |  |
| ☐ | `3296W-1-502LF` | Trimer 5k |  | RV1 | 1 |  |
| ☐ | `EEUFR1C221` | 220 µF 16 V | elektrolit | C13 | 1 | Plus na oznako + na sitotisku (na karti obroč). |
| ☐ | `NXA25VB100M2.5TP` | 100 µF 25 V | elektrolit | C21 | 1 | Plus na oznako + na sitotisku (na karti obroč). |
| ☐ | `UPW1E471MPD` | 470 µF 25 V | elektrolit | C1 | 1 | Plus na oznako + na sitotisku (na karti obroč). |
| ☐ | `254-846` | WAGO 254 | 2 modula | J1 | 2 | Modula najprej spni skupaj. Končna ploščica 254-400 po želji kasneje. |
| ☐ | `ZL262-10SG` | Letvici ESP32 | 1×10 → prereži na 1×9 | U10 | 2 | Odrezani konec proti USB-C (pin 1, na karti obroč). Spajkaj z modulom vtaknjenim v letvici, da sta vrsti vzporedni. |

## 10. Prvi vklop

Še brez Pica in ESP32: R19 drži belo LED ugasnjeno, IR je izklopljen. Polariteto preveri, nato 5 V iz laboratorijskega napajalnika z omejitvijo ~0,5 A. Tok naj bo 20–30 mA (štirje OPA365 po ~5 mA); če skoči na omejitev, takoj izklopi.

- ☐ **5 V v J1** (napajanje): J1. Plus in maso preveri na sitotisku.
- ☐ **+5V** (izmeri na C2): C2. Pričakuj ~5 V.
- ☐ **+3.3VA** (izhod U1, pin 5): U1. Pričakuj 3,3 V.

## 11. Pico, ESP32 in BPW21

Po Picu izmeri ADC_VREF (~3,0 V) in preveri, da je Picov AGND (pin 33) povezan z GND. Ostale preverbe so v NAROCILO_JLCPCB.sl.md, razdelek 4. Nazadnje še enkrat očisti z IPA okoli D3 in U2.

| ✓ | Simbol TME | Del | Opis | Oznake | Kos | Pazi |
|---|---|---|---|---|---|---|
| ☐ | – (že imaš) | Raspberry Pi Pico | moški letvici 2× 1×20 | A1 | 1 | Letvice vtakni v ploščo, Pico nanje, nato spajkaj obe strani. Pico H ima letvice že nameščene. |
| ☐ | – (že imaš) | ESP32-S3-Zero | samo vtakni | U10 | 1 | Moški letvici 1×9, razen pri različici -M. |
| ☐ | `BPW21-O` | BPW21 | fotodioda | D3 | 1 | Jeziček na ohišju je anoda, ne katoda (sitotisk ga kaže na napačni strani). Katodo vstavi v pad K (na karti obroč), jeziček bo nasproti oznake K. Preveri z multimetrom: dioda prevaja, ko je + na anodi. Nožici upogni 4,7–5,1 mm od prirobnice; lego preveri s sprednjo školjko. |

## 12. Izven plošče

Ti deli gredo na kable; karta pokaže konektor, na katerega pridejo.

| ✓ | Simbol TME | Del | Opis | Kam | Kos | Pazi |
|---|---|---|---|---|---|---|
| ☐ | `LCM-100-SYNC` | Kabel XHP-2, 1 m | prereži na pol | J4, J5, J6, J8 | 2 |  |
| ☐ | `NTCLE100E3103JB0` | NTC 10k | temperatura | J4 | 1 |  |
| ☐ | `TSAL6100` | IR LED 940 nm | 2 zaporedno | J5 | 2 | Zaporedno: + na J5 → dolga nožica (anoda) prve LED; njena kratka nožica (katoda, ploščat rob ohišja) → dolga nožica druge; kratka nožica druge → − na J5. Katera žica je +, preveri z multimetrom (kabel vtaknjen v J5, plošča brez napajanja). Spajkaj vsaj 2 mm od ohišja, največ 5 s. |
| ☐ | `PB2H-5MVE-HWFCR9A` | Bela LED | 3535 na zvezdi 20 mm za XP-E | J6 | 1 (+1) | Ne s spajkalnikom (datasheet): pasta na vse tri blazinice, zvezdo segrej od spodaj. Zareza na sredinski blazinici LED je na strani katode, ta gre na − zvezde. Ne pritiskaj na lečo. |
| ☐ | `RC0805FR-07100R` | 100 Ω | vzporedno z belo LED | J6 | 1 | Na LED ploščici, do takrat kar čez J6. Bela LED zato ostane povsem ugasnjena. |
