[English](CLAUDE_DESIGN.md) | **Slovensko**

# Grafika za Nextion – navodila za Claude Design

Zaslon: **Nextion NX4832K035_011** (Enhanced, 3,5", 480 × 320, ležeče, 32 MB flash). Strani in ID-ji
komponent so določeni v `firmware/README.sl.md` (razdelek *Nextion*); ta dokument opisuje, kako zanje
narediš grafiko.

**Design je narejen:** [ADF tester Nextion UI](https://claude.ai/artifact/3xEUoqQZKfhaFKCnuXnmA1)
(Claude Design, zaseben). Koordinate, pisave in paleta so v [`komponente.sl.md`](komponente.sl.md).
Brief spodaj ostaja za nov design ali večje spremembe.

## Kaj potrebuješ

| Kaj | Kdo naredi | Opomba |
|---|---|---|
| 10 slik ozadja (480 × 320) in 7 ikon, PNG brez prosojnosti | Claude Design → `render_png.py` | `main`, `settings`, `numpad`, `wifi`, `history`, vsaka `_0` in `_1`, ter ikone stanja (ID slik 0–16) |
| Tabela komponent (x, y, w, h, pisava, barve) | Claude Design | iz nje vpisuješ atribute v Nextion Editorju |
| Paleta (hex + RGB565 decimalno) | Claude Design | Nextion barve vpisuješ kot RGB565 število |
| Pisave `.zi` (0 = 24 px, 1 = 16 px, 2 = 16 px Regular, 3 = 40 px) | ti, v Nextion Editorju (*Tools → Font Generator*, najmanj 16 px) | iz pisave **Inter Medium**, kodiranje **utf-8**, znaki v [`komponente.sl.md`](komponente.sl.md) |
| Nextion Editor (Windows, brezplačen) | – | nov projekt za NX4832K035_011 (R ali C po tvojem modelu), *Horizontal* |
| Prenos `.tft` | – | microSD kartica (najlažje) ali USB-TTL 5 V |

**Zakaj tako:** serija Enhanced (K) **ne pozna prosojnosti**. Ikone, napisi in okvirji gumbov so zato
narisani v celozaslonsko ozadje. Gumbi uporabljajo *crop image*: v normalnem stanju pokažejo izrez iz
`_0`, ob pritisku pa izrez istega pravokotnika iz `_1`. Dinamična besedila izriše Nextion s svojo
pisavo na enobarvni ploskvi (`sta = solid color`, `bco` = barva ploskve), zato zanje ni treba rezati slik.

**Ikone:** Material Design Icons (Pictogrammers) ali Google Material Symbols. Obe sta pod Apache 2.0,
zato sta primerni tudi za objavo na GitHubu (v repozitorij priloži licenco in navedbo vira). Ker so ikone
vrisane v ozadje, na zaslonu ne potrebuješ ikonske pisave.

**Pisava:** za objavo kot open source ne uporabi sistemskih pisav (Arial, Segoe UI), ker so lastniške.
Inter je pod SIL OFL 1.1; v repozitorij priloži `OFL.txt`.

## Postopek

1. Na claude.ai odpri Claude Design in prilepi **brief** spodaj (vse med črtama).
2. Ko ti je oblikovanje všeč: *Export → Handoff to Claude Code* v ta projekt (ali *Standalone HTML* /
   `.zip` v `firmware/nextion/design/`). Claude Design PNG izvoza nima.
3. PNG točno 480 × 320 brez alfa kanala naredi `render_png.py` (glej [`komponente.sl.md`](komponente.sl.md)) in jih shrani v
   `firmware/nextion/img/`. Preveri tudi, da sta `_0` in `_1` enaki povsod zunaj gumbov.
4. V Nextion Editorju:
   1. Uvozi slike v vrstnem redu ID 0–16 (tabela v [`komponente.sl.md`](komponente.sl.md)).
   2. Ustvari pisave in strani `main` (0), `settings` (1), `numpad` (2), `wifi` (3) in `history` (4). Ozadje strani je `sta = image`, `pic` po tabeli.
   3. Komponente dodajaj **v vrstnem redu ID-jev** (ID dobijo po vrstnem redu dodajanja). Koordinate in barve so v [`komponente.sl.md`](komponente.sl.md).
   4. Gumbi: `sta = crop image`, `picc` = ozadje strani, `picc2` = pritisnjeno, besedilo prazno. Preklopniki: `picc0` / `picc1`.
   5. Številkam (`nIr` …) prilepi skripto za tipkovnico in jim nastavi `vscope = global` (vse v `komponente.sl.md`).
   6. *Send Component ID* ob *Touch Release* vklopi, kjer je v tabeli (stolpec *Send ID*). V `Program.s` je `bauds=115200`.
   7. *Compile* in naloži `.tft`.
5. `.HMI`, slike in pisave shrani v `firmware/nextion/`.

---

## Brief za Claude Design

```text
Oblikuj uporabniški vmesnik za zaslon na dotik Nextion NX4832K035 (3,5", 480 × 320 px, ležeče)
za merilnik časa zatemnitve avtomatskih varilnih mask (ADF tester po EN 379). Orodje je za delavnico,
jezik vmesnika je slovenščina. Videz: temna tema, pregledno, veliki gumbi, delavniško-tehnično, brez okraskov.

TEHNIČNE OMEJITVE (obvezno)
1. Vsak zaslon je artboard točno 480 × 320 CSS px, brez skaliranja, vse koordinate celoštevilske.
   Vsak artboard naj bo svoj element <section class="screen" id="IME" style="width:480px;height:320px">.
2. Zaslon je 16-biten (RGB565): samo ravne barve. Brez prelivov, senc, zameglitve, prosojnosti in
   polprosojnih prekrivanj. Tanke črte naj bodo poravnane na piksle.
3. Zaslon ne pozna prosojnosti. Vse statično (ikone, napisi, enote, okvirji, gumbi z napisi) nariši v ozadje.
4. Za vsako stran naredi DVA celozaslonska artboarda:
   - IME_0: vse v normalnem stanju (preklopnik izklopljen),
   - IME_1: vsi gumbi narisani pritisnjeni (preklopnik vklopljen).
   IME_0 in IME_1 morata biti piksel za pikslom enaka povsod razen znotraj pravokotnikov gumbov.
   Zaslon ob pritisku izreže pravokotnik gumba iz IME_1.
5. Polja za dinamično besedilo in številke so v obeh artboardih prazna enobarvna ploskev (brez besedila).
   Zaslon besedilo izriše sam. Primere besedil pokaži le v dodatnem artboardu IME_preview.
6. Pisava: Inter Medium. Dinamična besedila bodo v Inter 24 px (pisava 0), 16 px (pisava 1)
   ali 12 px (pisava 2, manj pomembni podatki). Statične napise nariši z Inter.
7. Ikone: Material Design Icons (Pictogrammers, Apache 2.0) kot inline SVG, 24 ali 32 px.
   Predlogi: play (meri), swap-horizontal (način), cog (nastavitve), content-save (shrani),
   arrow-left (nazaj), crosshairs-gps (kalibracija), wifi, thermometer, timer-outline (t_s),
   brightness-6 (DIN), led-on (IR tok), sine-wave (utripanje), percent, repeat, clock-fast (ETS).
8. Gumbi najmanj 56 × 44 px (dotik, tudi z rokavicami). Razmik med gumbi najmanj 8 px.
9. Zaslon stoji ob temni merilni škatli: ozadje temno, svetle ploskve le, kjer so nujne.

FIKSNE BARVE GRAFA (določene v firmware, ne spreminjaj, preostala paleta naj se ujema z njimi)
ozadje grafa #000000, mreža #212021, oznake osi #848684, krivulja #FFFF00 (rumena),
navpične oznake časov #00FFFF (cian).
Za vsako barvo palete podaj hex in RGB565 decimalno: (R>>3)<<11 | (G>>2)<<5 | (B>>3).

STRAN 0 "main" (artboarda main_0, main_1, main_preview)
- Območje grafa x 0–479, y 120–319 mora biti v main_0 in main_1 popolnoma črno (#000000) in prazno.
  Graf z osmi in oznakami riše mikrokrmilnik.
- Vse komponente so v pasu y 0–119:
  | ime      | tip    | ID | vsebina / najdaljši primer |
  | tStat    | besedilo | 1 | stanje: "Pripravljen", "Merim 3/8", "Kalibrirano: brez maske 123,4 µA" |
  | tTs      | besedilo | 2 | "t_s 2,3 ± 0,1 µs" (glavni rezultat) |
  | t3x      | besedilo | 3 | "3× temno 45,6 ± 1,2 µs" |
  | tDin     | besedilo | 4 | "DIN 3,0 → 11,2" ali "ΔDIN 8,2 (brez kalibracije)" |
  | tTemp    | besedilo | 5 | "Kaseta 23,4 °C  okolica 22,1 °C 45 %" (manj pomembno, lahko 16 px) |
  | bMeasure | gumb   | 6 | začni meritev – najbolj opazen gumb |
  | bMode    | gumb   | 7 | zamenjaj način |
  | bSet     | gumb   | 8 | nastavitve (lahko samo ikona) |
  | tMode    | besedilo | 9 | ime načina: "Zatemnitev", "Odpiranje", "Prag občutljivosti" |
  Pri načinih "Odpiranje" in "Prag" polja tTs/t3x/tDin pokažejo npr. "50 % po 12,3 ms", "Prag 85,0 mA".

STRAN 1 "settings" (artboarda settings_0, settings_1, settings_preview)
  | ime    | tip       | ID | vsebina |
  | nIr    | številka  | 1 | tok IR LED, 0–300, enota mA |
  | nHz    | številka  | 2 | frekvenca utripanja IR, 0–20000 Hz (0 = trajno) |
  | nDuty  | številka  | 3 | razmerje vklopa, 5–95 % |
  | nReps  | številka  | 4 | število ponovitev, 1–16 |
  | cEts   | preklopnik | 5 | "Zamik prožilca (ETS)", izklop/vklop |
  | bSave  | gumb      | 6 | "Shrani" (shrani in nazaj) |
  | bCal   | gumb      | 7 | "Kalibracija" (meritev brez maske) |
  | tWifi  | besedilo  | 8 | do 60 znakov: "WiFi DomaceOmrezje, 192.168.1.57 (adf-tester.local)" ali
  |        |           |   | "WiFi ADF-Tester (geslo adf-tester), 192.168.4.1" – 16 px, po potrebi v dveh vrsticah |
  | bBack  | gumb      | 9 | "Nazaj" (brez shranjevanja) |
  Napise in enote ob številkah nariši v ozadje. Polja s številkami naj bodo videti tapljiva:
  ob dotiku se odpre numerična tipkovnica zaslona.

PREDAJA
1. Artboardi main_0, main_1, main_preview, settings_0, settings_1, settings_preview.
2. Tabela komponent (markdown in JSON) za obe strani:
   page, ime, tip, id, x, y, w, h, pisava (0/1/2), pco (barva besedila, RGB565 dec),
   bco (barva ploskve, RGB565 dec), xcen (0 levo / 1 sredina / 2 desno), ycen,
   za gumbe picc / picc2, za preklopnik picc0 / picc1.
   ID-ji slik: main_0 = 0, main_1 = 1, settings_0 = 2, settings_1 = 3.
3. Paleta (ime, hex, RGB565 dec) in seznam uporabljenih ikon (ime MDI).
```
