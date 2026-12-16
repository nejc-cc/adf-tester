[English](README.md) | **Slovensko**

# Ohišje ADF testerja

Trenutna različica je **glava** (`glava/`): varilno masko natakneš na natisnjeno glavo, tiskanina leži v glavi
na višini oči, pred masko pa stoji stojalo s ploščico LED. Prejšnja različica (stolp, `fusion/`) je opisana na koncu.

## Glava

- **Glava** je preprosto „jajce“ na vratu. Na višini traku nosilca meri 200 × 160 mm (obseg ~57 cm).
  Masko natakneš z njenim naglavnim nosilcem, kot da bi jo nosil, zato paše katerakoli maska.
  Glava je iz treh kosov: spodnji del z vratom in nogo, polica na višini oči in kupola.
  Kupola ima v pasu traku obroč, teme pa je polno, zato zdrži zategnjen nosilec in se natisne brez podpor.
- **Tiskanina** leži na **saneh** na polici. Skozi izrez v obrazu jo z **vretenom** pod polico premakneš do
  **100 mm** naprej, da se pena na **nosu** okoli BPW21 dotakne notranje leče ADF. Gumb vretena je zadaj
  na glavi, zato ga dosežeš tudi z nataknjeno masko.
- **Ploščica LED** stoji pred masko na **stojalu**:
  - bela LED sveti skozi cevko (Ø16 mm), ki se s peno dotakne zunanje leče, zato pride svetloba samo skozi
    vidno okno, ne na senzorje ADF. Cevka je dolga 45 mm, da ploščica ostane pred lupino tudi pri maskah, kjer
    je leča globoko v lupini (Optrel Panoramaxx);
  - IR LED (32,5 mm narazen) svetita naravnost v kaseto mimo cevke.
- Ker sta obe strani okna zatesnjeni, škatla ni potrebna. Če firmware javi svetlobo okolice, zatesni utora
  nožic BPW21 (glej Sestava, korak 6) ali čez vse pokrij črno krpo.
- **Nextion** je v svojem ohišju na dveh nogicah (nagib 65°), kabel podaljšaš do glave.

Model je v Fusionu v dokumentu **Nosilec - glava** (mapa *ADF tester*). Vedno ga lahko znova zgradiš s skriptami
v `glava/` iz uporabniških parametrov (*Modify → Change Parameters*).

### Deli

Datoteke STEP so v `glava/step/`, postavljene tako, kot stojijo v sestavu. V slicerju jih obrni, kot piše v stolpcu Tisk.

| Del | STEP | Tisk | Opomba |
|---|---|---|---|
| Glava spodaj | `glava_spodaj.step` | pokonci, noga na mizi, brez podpor | 4 stebrički pod robom z vložki, zaobljeni v steno (r 3 mm), blok za vreteno zadaj z utorom za zatič, ležaj vretena v obrazu, izhod kablov zadaj na vratu, vrat zaobljen v nogo, noga s 4 luknjami |
| Polica | `polica.step` | ravno | vodili za sani (lastovičji rep, 45° spodaj, brez podpor), dolga reža za voziček, reža za zatič zadaj, 2 luknji za kable, 2 bloka za kupolo z utoroma za matici od zgoraj, 4 robovi, ki zataknejo kupolo |
| Kupola | `kupola.step` | rob na mizi, **brez podpor** (glej spodaj) | obroč v pasu traku, polno teme nad stropom pod 35°, izrez v obrazu za sani, luknji za vijaka na sencih |
| Sani | `sani.step` | ravno | stranska robova dna kot lastovičji rep (1 mm navpično, nato 45°), sprednja vogala ob nosu odrezana (do leče seže samo nos), 5 distančnikov (H1–H5) z žepi za matice na spodnji strani, spodnja polovica nosu z utoroma za nožici in utoroma za matici s strani, reža s kanalom za glavo vijaka vozička |
| Nos | `nos.step` | delilna ploskev na mizi | zgornja polovica komore za BPW21, 2 ugreza za vijake |
| Vreteno | `vreteno.step` | pokonci, gumb na mizi, z robom (brim) | trapezni navoj TR16×4 **levi**, rukavec Ø10 spredaj, utor za zatič (sprednja stena pod 45°, da ni previsa), narebren gumb Ø30 |
| Voziček | `vozicek.step` | sprednje čelo na mizi (navoj pokonci) | matica vretena, stolpič skozi polico z luknjo za vijak in utorom za matico s strani |
| Zatič | `zatic.step` | ravno | ploščica 2 mm z ravnimi kraki (vilice), drži vreteno v bloku |
| Ploščica LED | `ploscica_led.step` | obrni (zadnja stran na mizo), **brez podpor** (glej spodaj) | zaobljena prosta vogala (R20), žep za belo LED, cevka (45 mm), luknji za IR LED (spredaj posneti 3,5 mm za širši snop), 2 vložka za pokrovček zadaj (po diagonali), jeziček z vodoravnim vložkom za steber in rebrom, ki v reži stebra drži ploščico navpično |
| Pokrovček LED | `pokrovcek_led.step` | ravno | 4 mm, nosi belo LED, 2 luknji po diagonali |
| Stojalo LED | `stojalo_led.step` | pokonci, z robom (brim) | noga z rezama (±40 mm naprej-nazaj), steber z režo (±25 mm po višini; reža je 10 mm daljša na vsakem koncu, da v njej drsi rebro ploščice) |
| Nextion spredaj | `nextion_spredaj.step` | obrni (čelo na mizo) | okno nad aktivnim poljem, 4 stebrički do stranskih sten s **kratkimi** vložki (3 mm) |
| Nextion zadaj | `nextion_zadaj.step` | dno na mizi | 4 ugrezi za vijake, izrez za kabel na strani konektorja |
| Nextion nogica | `nextion_nogica.step` | na bok, **natisni 2×** | poševna reža za spodnji rob ohišja |
| Test vodil | `test_vodila.step` | ravno, **natisni najprej** | 5 kratkih kanalov vodil (zračnost 0,10 / 0,15 / 0,20 / 0,25 / 0,30 mm, vtisnjena spredaj) in 30 mm kos sani |
| Test navoja | `test_navoja.step` | navoj pokonci, vse naenkrat, **natisni najprej** | 30 mm kos vretena (levi TR16×4) na šestrobem podstavku in 5 matic 12 mm (zračnost 0,15 / 0,20 / 0,25 / 0,30 / 0,35 mm, vtisnjena zgoraj) |

Material: PETG. **Nos, ploščico LED in pokrovček natisni v črni barvi**, da ne prepuščajo svetlobe. Črna je
dobra izbira tudi za glavo.

**Ploščica LED** se natisne brez podpor, če jo položiš z zadnjo stranjo na mizo (v Bambu Studiu *Lay on face* na
ravno zadnjo ploskev, cevka gleda navzgor). Podpore izklopi:
- strop žepa za belo LED je 45° posnetje (2,5 mm) do odprtine cevke, mostova sta le še v vogalih žepa in na dnu
  lukenj za vložka (Ø4);
- kanal za kabel ima streho pod 45°, ugreza IR LED imata 45° stopnico, luknja za vložek v jezičku je kapljica
  (konica navzgor).

**Kupola** je narejena za tisk brez podpor znotraj:
- **Teme:** glava je zgoraj preveč ploska, da bi se strop pod temenom natisnil sam. Votlina se zato 20 mm nad trakom
  konča s „streho“, ki se od stene dvigne pod 35° (previs največ 55°) do kratkega slemena ~12 mm pod vrhom.
  Teme nad streho je v modelu polno, slicer ga zapolni s polnilom. Polno teme hkrati utrdi kupolo proti zategnjenemu
  nosilcu.
- **Obroč:** v pasu traku, od vrha izreza do 18 mm nad trakom, je stena debelejša za 3 mm. Obroč porazdeli pritisk
  nosilca in nad izrezom v obrazu deluje kot preklada. Spodnji rob ima 45° posnetje.
- **Izrez v obrazu** ima zgornja vogala posneta pod 45°, zato nad njim ostane most ~42 mm.
  Podporo potrebuje samo ta most (*Support on build plate only* ali ročno pobarvana podpora).
- **Slicer:** model ima 602 cm³, z 10–15 % polnila (gyroid) bo kupola tehtala ~300–400 g (točno pokaže slicer).
  Prag za podpore (*Threshold angle*) naj bo 30° (privzeto v Bambu Studiu). Če uporabljaš višjega, nastavi
  `crown_slope` na 40° in `crown_z0` na 10 mm. Streha bo strmejša, kupola pa nekaj težja.

**Vodila** držijo sani kot lastovičji rep:
- **Zakaj:** pri polnem hodu je ~100 mm sani zunaj obraza in le ~65 mm med vodili (vodili segata 82 mm pred os
  glave). Vodili sani držita navzdol po vsej dolžini, zato se nos povesi za največ ~0,3 mm. Voziček sani samo
  potiska.
- **Oblika:** rob dna sani je spodaj 1 mm navpičen (`rail_land`), nato gre pod 45° navznoter do vrha dna.
  Vodilo mu sledi z režo `rail_cl` pravokotno na ploskve. Sani se dvignejo za največ `rail_cl` × 1,41,
  vstran se premaknejo za `rail_cl` na vsako stran.
- **Testni kos:** preden tiskaš polico in sani, natisni `test_vodila.step` (~30 min, v istem materialu).
  Kos sani potisni v vseh pet kanalov. Izberi najožjega, v katerem drsi brez zatikanja, in nastavi `rail_cl`
  (privzeto 0,25 mm). Nato znova zgradi polico in sani. Na X1-C je bil 20. 11. 2026 dober kanal 0,15 mm,
  zato je `rail_cl` zdaj 0,15 mm.

**Vreteno** premika sani od zadaj:
- **Pogon:** vreteno teče pod polico po osi glave, v bloku zadaj in v ležaju v obrazu. Voziček na vretenu sega
  s stolpičem skozi režo v polici in je privit na sani.
- **Hitrost:** en obrat premakne sani za 4 mm, ves hod (100 mm) je 25 obratov. Navoj je samozaporen, zato
  sani ostanejo, kjer jih pustiš.
- **Smer:** navoj je levi, zato gredo sani naprej, ko gumb vrtiš v smeri urinega kazalca (gledano od zadaj).
- **Zatič:** vreteno drži v obeh smereh. Sprednja stena utora je pod 45°, da se vreteno natisne brez previsa.
  Zato ima zatič ravne krake (vilice): utor se jih dotakne samo ob straneh, v višini osi, in ga ne more
  izriniti navzgor. Zračnost je 0,2 mm v vsako smer.
- **Zračnost:** matica vozička ima v navoju zračnost 0,25 mm (`thread_cl`), zato ima vreteno ~0,7 mm
  mrtvega hoda (pri zamenjavi smeri ~60° gumba). Mrtvi hod tu ne moti, ker vrtiš, dokler nos ne nasede na
  steklo, zato je bolje ohlapno kot tesno.
- **Testni kos:** boki navoja so pri tisku pokonci le 15° od vodoravne in se malo povesijo. Koliko zračnosti
  to poje, je odvisno od tiskalnika in materiala, zato pred vretenom in vozičkom natisni `test_navoja.step`
  (v istem materialu, vseh 6 kosov naenkrat). Matice privij na kos vretena. Izberi najtesnejšo, ki gre z roko
  gladko čez ves navoj, prištej 0,10 mm (voziček je 18 mm dolg, testna matica 12 mm, pravo vreteno je dolgo)
  in nastavi `thread_cl`. Nato znova zgradi voziček. Mrtvi hod je pri 0,15 mm ~0,5 mm, pri 0,35 mm ~0,9 mm.
  Na X1-C je bila 20. 11. 2026 testna matica 0,15 mm dobra, voziček s 0,15 mm pa se je na pravem vretenu
  zatikal, zato je `thread_cl` zdaj 0,25 mm.
- **Tisk vretena:** ~205 mm visoko, zato uporabi rob (brim) in 3–4 stene. Tako bo tudi navoj poln.

### Material za sestavo

- **Vložki M3** (CNC Kitchen), luknje Ø4,0 mm (`ins_d`):
  - 7 standardnih (5,7 mm): 4 glava spodaj, 2 + 1 ploščica LED;
  - 4 kratki (3 mm): Nextion spredaj (standardni bi segel skoraj do čela).
- **Matice M3**, 10 kosov: 2 polica, 5 + 2 sani, 1 voziček.
  - Vsi utori in žepi so široki 5,8 mm in debeli 2,6 mm (`nut_s`, `nut_h`).
  - Paše 6-kotna (ISO 4032: ključ 5,5 mm, debelina 2,4 mm) ali 4-kotna matica (DIN 562: 5,5 mm, 1,8 mm), lahko tudi mešano.
  - 6-kotno vstavi s ploskvijo ob dno utora. Nobena se v utoru ne more zavrteti.
- **Vijaki M3 × 10**, 16 kosov: 4 polica, 2 kupola, 5 tiskanina, 2 nos, 1 voziček, 2 pokrovček LED.
- **M3 × 20**, 5 kosov: 1 ploščica na steber (s podložko), 4 Nextion.
- Vijaki za ploščo: 4 za nogo glave in 2 s podložkama za stojalo. Dolžina je odvisna od plošče.
- **EVA pena** 3–5 mm:
  - obroček na nos: 28 × 22 mm, luknja Ø8;
  - obroček na cevko: Ø16, luknja Ø10,5.
- Obojestranski (termični) trak za belo LED.

### Sestava

1. **Vložki** (spajkalnik, ~240 °C za PETG):
   - 4 od zgoraj v stebričke spodnjega dela;
   - 2 v zadnjo stran ploščice LED in 1 s strani v jeziček;
   - 4 kratke v stebričke Nextiona spredaj.
2. **Matice:**
   - 2 od zgoraj v utora blokov police;
   - 2 s strani v utora nosu sani;
   - 1 s strani v utor stolpiča vozička (potisni do konca);
   - Če matica pade iz utora, jo pritrdi s kapljico lepila ali koščkom traku.
3. **Polica, sani in voziček** (na mizi):
   - polico postavi na dve škatlici, da bo voziček visel pod njo;
   - 5 matic vstavi v žepe na spodnji strani sani. Sani potisni v vodili s sprednje strani police (od zgoraj ne
     gredo, ker jih vodili držita) čisto nazaj. Matice v žepih ostanejo, ker jih od spodaj zapre polica;
   - voziček od spodaj potisni s stolpičem v dolgo režo police;
   - vijak M3 × 10 od zgoraj spusti v kanal na sredini sani, 2 mm pred zadnjim koncem kanala. Skozi polico ga
     privij v matico stolpiča (voziček pri tem drži od spodaj).
4. **Polica** na spodnji del: 4 × M3 × 10. Voziček zdaj visi v glavi.
5. **Vreteno:**
   - potisni ga od zadaj skozi blok v glavi do vozička;
   - privij ga skozi voziček (~30 obratov), dokler rukavec ne zdrsne v ležaj v obrazu. Sani pri tem drži z roko;
   - zatič spusti skozi režo zadaj v polici v blok, da objame utor vretena. Če ne zdrsne do konca, vreteno malo
     premakni naprej-nazaj.
6. **Tiskanina** na sani:
   - nožici BPW21 položi v utora na nosu sani, tiskanino privij s 5 × M3 × 10 (H1–H5);
   - privij **nos** (2 × M3 × 10) in s tem stisneš nožici;
   - utora za nožici od zadaj zatesni s črnim kitom ali trakom;
   - na čelo nosu prilepi obroček iz pene.
7. **Kabli:**
   - napajanje in Nextion gredo skozi stranski luknji v polici, po vratu navzdol in ven zadaj;
   - kabla LED (J5, J6) in NTC (J4) gredo s sanmi naprej skozi obraz. Pusti dovolj kabla za 100 mm hoda.
8. **Kupola:** posadi jo na polico čez 4 robove in privij 2 × M3 × 10 na sencih.
9. **Plošča:** vrtanje je v tabeli spodaj. Nogo glave privij s 4 vijaki, stojalo z 2 vijakoma in podložkama skozi reži.
10. **Ploščica LED:**
   - belo LED z obojestranskim trakom prilepi na pokrovček (zadnja stran LED na pokrovček, kabel navzdol);
   - pokrovček privij z 2 × M3 × 10, da LED sede v žep;
   - IR LED potisni od zadaj (prirobnica v ugrez);
   - jeziček prisloni na steber, da rebro sede v režo, in ga privij z M3 × 20 in podložko skozi režo.
11. **Nextion:**
   - tiskanino položi v sprednji del;
   - kabel položi v izrez;
   - zadnji del privij s 4 × M3 × 20.

### Uporaba

1. Gumb zadaj vrti v nasprotni smeri urinega kazalca (gledano od zadaj), da umakneš sani nazaj.
2. Masko z dvignjenim vizirjem natakni na glavo, nastavi trak in spusti vizir.
3. Gumb vrti v smeri urinega kazalca, dokler se pena nosu rahlo ne dotakne notranje leče.
   En obrat je 4 mm, sani ostanejo na mestu brez zaklepa.
4. Stojalo pomakni proti maski, da se pena na cevki dotakne zunanje leče.
   Višino ploščice nastaviš z vijakom na stebru. Rebro na jezičku jo drži navpično (pravokotno na os BPW21),
   zato je nagiba ni treba nastavljati.
5. Nastavitev sani in stojala velja za to masko. Pri drugi maski jo ponovi.

### Plošča in vrtanje

Plošča naj bo velika vsaj **450 × 200 mm**, material in debelina sta poljubna.
- Os glave je na sredini širine, 90 mm od zadnjega roba.
- Mere v tabeli so od osi glave. Pri X je + desno, gledano od spredaj; pri Y je − naprej, proti stojalu.

| Luknja | X | Y |
|---|---|---|
| Noga glave (4×) | ±55 | ±65 |
| Stojalo (2×) | −63 in −33 | −239 |

Stojalo je levo od osi, gledano od spredaj, ker je steber ob levem robu ploščice. V rezah se premakne ±40 mm.

### Parametri (izbor)

| Parameter | Privzeto | Pomen |
|---|---|---|
| `head_l`, `head_w` | 200 / 160 mm | glava na višini traku (obseg ~57 cm) |
| `eye_z` | 190 mm | višina oči (os BPW21) nad ploščo |
| `band_dz`, `crown_h` | 35 / 85 mm | trak nad očmi, teme nad trakom |
| `travel` | 100 mm | hod sani iz obraza |
| `screw_dz`, `knob_d`, `thread_cl` | 16 / 30 / 0,25 mm | vreteno: os pod polico, premer gumba, zračnost navoja v vozičku (preizkusi s `test_navoja`) |
| `dome_lip` | 3 mm | višina robov na polici, ki zataknejo kupolo |
| `sled_pos` | 0 mm | prikazan položaj sani (samo za ogled) |
| `bpw_gap`, `bpw_len`, `bpw_z` | 5 / 3,7 / 0,25 mm | BPW21: od roba tiskanine do prirobnice, od zadnje strani prirobnice do čela okna, os nad tiskanino |
| `nose_w`, `nose_ch`, `nose_ap` | 28 / 12 / 7 mm | širina nosu, komora za BPW21 in odprtina pred oknom |
| `notch_up`, `notch_ch` | 28 / 10 mm | izrez v obrazu nad očmi (za kable na konektorjih) in posneta zgornja vogala |
| `ring_t`, `ring_up` | 3 / 18 mm | obroč v kupoli: odebelitev stene in koliko sega nad trak |
| `crown_z0`, `crown_slope` | 20 mm / 35° | streha pod polnim temenom: začetek nad trakom in nagib od vodoravne |
| `tube_l`, `tube_od`, `tube_id` | 45 / 16 / 10,5 mm | cevka bele LED (25 mm je bilo za Panoramaxx 15 mm prekratko) |
| `ir_dx` | 32,5 mm | razmik IR LED |
| `led_y`, `led_dz` | 235 / 0 mm | prikazan položaj ploščice LED pred osjo glave in nad očmi |
| `post_adj`, `sfoot_slot` | 25 / 80 mm | nastavitev stojala po višini (±) in dolžina rež v nogi |
| `nx_tilt` | 65° | nagib Nextiona na nogicah |
| `rail_cl`, `rail_land` | 0,15 / 1 mm | vodila: reža lastovičjega repa (pravokotno na ploskve) in navpični del spodaj |
| `slide` | 0,4 mm | zračnost drsnih delov (voziček v reži, zatič) |
| `ins_d`, `ins_l`, `ins_ls` | 4,0 / 6 / 3 mm | vložki M3: luknja, standardni (luknja `ins_l` + 1 mm), kratki |
| `nut_s`, `nut_h` | 5,8 / 2,6 mm | utori in žepi za matice M3: širina in debelina |

**BPW21:** mere ohišja so iz datasheeta (`BPW_21_EN.pdf` proizvajalca, stran 8; ni v repozitoriju):
- od zadnje strani prirobnice do čela pokrova 3,0–3,4 mm, steklo okna izstopa še do 0,3 mm, zato `bpw_len` = 3,7 mm;
- prirobnica Ø9,0–9,5 mm, jeziček sega 0,65–0,85 mm čeznjo (do polmera 5,6 mm), zato je komora Ø12 mm;
- okno Ø5,8–6,0 mm.

`bpw_gap` je ocenjen s fotografije, ker je odvisen od tega, kje so nožice upognjene. Izmeri, koliko je zadnja stran
prirobnice pred robom tiskanine (privzeto 5 mm). Komora ima zadaj 1 mm rezerve, spredaj pa 0,8–1,5 mm. Če se mera
razlikuje za več, popravi parameter in znova zgradi sani in nos.

Mere Nextiona so iz `NX4832K035_dimension.pdf`:
- tiskanina 100,5 × 54,94 mm, luknje Ø3,2 v rastru 94,1 × 48,54 mm;
- aktivno polje 73,44 × 48,96 mm je za 2,42 mm zamaknjeno proti strani s konektorjem.

### Skripte

- `glava/lib.py` ima skupne funkcije, parametre, obliko glave (eliptični prerezi, loft) ter lego tiskanine in ploščice.
- Vsak del ima svojo skripto (`glava_spodaj.py`, `polica.py`, `kupola.py`, `sani.py`, `nos.py`, `vreteno.py` (vreteno in zatič),
  `vozicek.py`, `ploscica.py`, `pokrovcek.py`, `stojalo.py`, `nextion_spredaj.py`, `nextion_zadaj.py`, `nextion_stojalo.py`,
  `test_vodila.py`, `test_navoja.py`).
- `run_part.py` zgradi del, ki ga nastaviš v `PART`; stari del se pri tem izbriše. Vrednosti `PART`:
  - `vse`: vsi deli;
  - `tiskanina`: model tiskanine za preverjanje trkov, potrebuje `hardware/ADF_tester.step`, ki ni v gitu;
  - `izvoz_step`: izvoz STEP.
- Skripto zaženeš v Fusionu (*Utilities → Scripts and Add-Ins → Create*, Python) ali pa prosi Clauda, da jo zažene.
- Po spremembi parametra znova zaženi skripto dela. Nekatere mere (vodila, bloki, stebrički) so izračunane
  iz oblike glave ob gradnji.
- Model BPW21 v STEP iz KiCada je še upognjen pokonci, zato preverjanje trkov pri nosu javi trk. To je pričakovano.

## Prejšnja različica: stolp (`fusion/`)

Stolp s tiskanino pokonci (BPW21 na vrhu, okno gleda navzgor) na podstavku. Masko ali kaseto položiš na vrh
stolpa z EVA peno okoli senzorja. Zaslon Nextion je v svojem ohišju na kablu. Model je v Fusionu (dokument
**ADF Tester**), gradijo ga skripte v `fusion/`.

| Del | Tisk (orientacija) | Opomba |
|---|---|---|
| Sprednja lupina | na sprednji ploskvi, odprta stran gor | zgornja stena z odprtino za BPW21, sprednji distančniki z vložki, luknja za trimer RV1 |
| Zadnja lupina | na zadnji ploskvi | zadnji distančniki, ugrezi za glave vijakov zadaj |
| Podstavek | na glavo (zgornja plošča na mizi) | odprtina za kable, navoja za uvodnici M20 × 1,5 zadaj, reže za senzor okolice desno |
| Dno podstavka | ravno | žepi za kvadratne matice spodaj |

Sestava:
1. Vstavi 9 vložkov M3.
2. Tiskanino privij na zadnje distančnike (H5: M3 × 10 od spredaj).
3. Nadeni sprednjo lupino. Od zadaj privij 4 × M3 × 12 (H1–H4).
4. Uvodnici M20 × 1,5 privij v navoja podstavka (`gland_clear` za prileganje).
   Stolp privij na podstavek s 4 × M3 × 10.
5. Dno privij s 4 × M3 × 35 v kvadratne matice.

`fusion/lib.py` vsebuje skupne funkcije, `front.py`, `rear.py`, `base.py` in `plate.py` pa posamezne dele;
`run_part.py` zgradi del, nastavljen v `PART`.
