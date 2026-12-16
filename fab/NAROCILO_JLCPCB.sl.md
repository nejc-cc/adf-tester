[English](NAROCILO_JLCPCB.md) | **Slovensko**

# Naročilo pri JLCPCB – gola plošča + šablona, sestaviš sam

Vse v tej mapi naredi `make_fab.py` (**KiCad mora biti zaprt**). Zaženi ga s KiCadovim pythonom:

```
"C:\Program Files\KiCad\10.0\bin\python.exe" fab\make_fab.py
```

Skripta najprej požene DRC s preverjanjem sheme in se ustavi, če najde napako ali opozorilo.
Po vsaki spremembi plošče jo zaženi znova, da gerberji ne zaostajajo za ploščo.

Stanje ob izvozu (21. 10. 2026, rev v1.0 z napisom „ADF tester“ na plošči): DRC 0 napak, 0 opozoril, 0 nepovezanih, shema se ujema.

| Datoteka | Vsebina |
|---|---|
| `ADF_tester_gerber.zip` | gerberji (4 bakreni sloji, maska, sitotisk, pasta, obris) in vrtine; isti zip naložiš za ploščo in šablono |
| `ADF_tester_sestava_zgoraj.pdf`, `..._spodaj.pdf` | risba za ročno sestavo: sitotisk in padi, merilo 1,6 : 1 na A4 (spodnja stran zrcaljena) |
| `ADF_tester_BOM.csv` | seznam delov, združen po vrednosti in odtisu |
| `ADF_tester_drc.rpt` | DRC poročilo ob izvozu |
| `gerber/` | razpakirani gerberji za pregled (ni v gitu) |

---

## 1. Plošča

**Upload:** `ADF_tester_gerber.zip`

| Polje na JLC | Izberi | Zakaj |
|---|---|---|
| Layers | **4** | |
| Dimensions | 170 × 50 mm | JLC prebere sam iz obrisa |
| PCB Qty | 5 (najmanj) | |
| PCB Thickness | 1.6 mm | |
| PCB Color / Silkscreen | poljubno / white | zelena je najcenejša in najhitrejša |
| Surface Finish | **ENIG** (priporočam) ali LeadFree HASL | ravni padi: šablona lepše nanese pasto na SH 1,0 mm in SOT-23-5; HASL je cenejši in tudi deluje |
| Outer / Inner Copper Weight | 1 oz / 0.5 oz (privzeto) | |
| Layer stackup | privzeti JLC 4-slojni (JLC04161H-7628) | impedanca ni pomembna |
| Impedance Control | ne | |
| Via Covering | **Tented** (privzeto) | vije so v načrtu pokrite z masko |
| Min via hole size / diameter | 0.3 mm / 0.6 mm | najmanjša via na plošči; brez doplačila |
| Board Outline Tolerance | ±0.2 mm (privzeto) | |
| Mark on PCB | privzeto | JLC natisne svojo številko na mesto po lastni izbiri; plošča nima oznake `JLCJLCJLCJLC` za določeno mesto |
| Gold fingers, castellated holes, edge plating | ne | |

**V JLC predogledu gerberjev preveri vrstni red slojev:**
1. Top = `F_Cu.gtl`
2. Inner 1 = `In1_Cu.g1` – polna masa (GND)
3. Inner 2 = `In2_Cu.g2` – ravnini +5V in +3.3VA
4. Bottom = `B_Cu.gbl`

**Izrez 12 × 4,5 mm** na zgornjem robu (pod anteno ESP32) je del obrisa in ga JLC izrezka.
Notranja vogala bosta zaobljena (rezkar Ø ~1 mm); to ni težava. Opomba v naročilu ni potrebna.

Preverjeno ob izvozu: plošča je 170,0 × 50,0 mm z zaobljenimi vogali R2. Najožja steza je 0,25 mm, najmanjši razmik 0,15 mm.
Najmanjša via je 0,6/0,3 mm, najmanjša komponentna luknja 0,8 mm (obroček ≥ 0,30 mm). Ovalnih lukenj ni,
5 NPTH lukenj je Ø3,2 mm (M3, brez bakra). Vse vrtine so znotraj obrisa, vse PTH imajo bakren obroček. Baker ne sega čez rob.

## 2. Šablona (Stencil)

Dodaj jo k istemu naročilu (SMT-Stencil); naložen je isti zip.

| Polje | Izberi | Zakaj |
|---|---|---|
| Stencil Type | **Non-framework** (brez okvirja) | za ročno nanašanje; cenejša in lažja za pošiljanje |
| Size | najmanjša ponujena | plošča meri le 170 × 50 mm |
| Stencil Side | **Top** | spodaj sta samo R30 in R31 (0805), ki ju spajkaš ročno |
| Thickness | 0.12 mm (privzeto) | primerno za 0805, SOT-23-5, JST SH 1,0 mm in D-PAK |
| Electropolishing | ni nujno | |
| Fiducials | none | plošča jih nima; šablono poravnaš na oko |

Paste je 188 odprtin. Tab Q3 (D-PAK) ima štiri ločene odprtine (standardni KiCad odtis), da pasta ne odplava.
THT deli nimajo paste: Pico, letvici ESP32, WAGO, XH konektorji, BPW21, elektroliti, testne točke in RV1.

## 3. Sestava

Vrstni red po vrečkah za ročno spajkanje (brez šablone) je v [`SESTAVA.sl.md`](SESTAVA.sl.md). Mesta delov na plošči pokaže
interaktivna karta [`SESTAVA_karta.sl.html`](SESTAVA_karta.sl.html). Spodnji povzetek velja za sestavo s šablono in reflowom.

- Ploščo pritrdi na mizo med dva ali tri rezervne PCB-je enake debeline. Šablono poravnaj in jo na eni strani prilepi z lepilnim trakom kot tečaj.
- Nanesi pasto, postavi SMD dele po `ADF_tester_sestava_zgoraj.pdf` in naredi reflow (vroč zrak ali grelna plošča).
  Vrednosti so v `ADF_tester_BOM.csv`. **R19 je 4,7k** (ne 100k, kot je bil v prvi različici), da bela LED ob zagonu ne zasveti.
- Preglej mostičke na J7 in J9 (JST SH 1,0 mm) ter na SOT-23-5 (U1–U5, U8, U9).
- Polarnost preveri pri:
  - D1, D2, D4, D5: katoda je označena na sitotisku;
  - C1, C13, C21: elektroliti, `+` na sitotisku;
  - D3 (BPW21): jeziček na ohišju je **anoda**; katoda gre v pad z oznako `K`, jeziček je torej nasproti oznake
    (sitotisk ga kaže na napačni strani, glej README);
  - IC-jih: pika označuje pin 1.
- Spodaj ročno spajkaj R30 in R31.
- THT dele spajkaj od nizkih proti visokim:
  1. testne točke in RV1;
  2. XH konektorji J4, J5, J6, J8 in J10;
  3. elektroliti;
  4. J1 (WAGO 254-846 ×2); končna ploščica 254-400 na strani pina 1 je po želji (trenutno ni na zalogi), dodaš jo lahko kasneje;
  5. letvici za ESP32: ZL262-10SG, prerezani na 1×9, **odrezani konec proti USB-C koncu modula** (pin 1), ker je na drugem koncu
     rob plošče in izrez za anteno;
  6. Pico: potrebuje moške letvice 2× 1×20 (razen Pico H). Tudi ESP32-S3-Zero potrebuje moški letvici 1×9, razen različica -M.
- D3 (BPW21): nožici upogni za 90° **4,7–5,1 mm od prirobnice**, da je os 5,5 mm nad ploščo in čelo okna 1,5 mm čez levi rob.
  Pred spajkanjem preveri lego s sprednjo školjko ohišja.
- Po spajkanju z IPA očisti flux okoli TIA (U2, R3/C9, R4/C10, U9, D3), ker ostanki puščajo pri nA tokovih.

## 4. Prvi vklop

- Pred priklopom preveri polariteto na J1. Zaščita pred obrnjeno polariteto (D1 + F1) je šibka:
  napajalnik z 2–3 A PTC ne sproži, D1 pa se pregreje.
- Prvi vklop naredi z laboratorijskim napajalnikom 5 V, omejenim na ~0,5 A, brez Nextiona in brez LED.
- Z multimetrom preveri: +5V, +3.3VA, 3V3 Pica, ADC_VREF ~3,0 V in povezavo Picovega pina AGND (33) z GND.
- Pred priklopom Nextiona izmeri +5V in GND na J10.
- Med delom s Picom prek USB naj bo plošča napajana na J1 ali ESP32 snet, sicer ga Pico napaja prek GP0/GP2.
- Bela LED: pri WLED_OFF = 1 mora biti temna. Brez 100 Ω vzporedno z LED (glej README) lahko rahlo sveti, ker ponor pusti do ~13 mA.
- IR: pri nastavitvi 300 mA izmeri TP4 (1 V/A) z resničnima LED. Če ne doseže ~0,3 V, ponor nima dovolj napetosti
  (R11 3R3 + 2× TSAL6100); takrat omeji tok v FW na ~250 mA ali zamenjaj R11 z 2R2 (isti odtis 2512).
