# Ohišje ADF testerja

Trenutna različica je **glava** (`glava/`): varilno masko natakneš na natisnjeno glavo, tiskanina leži v glavi
na višini oči, pred masko pa stoji stojalo s ploščico LED. Prejšnja različica (stolp, `fusion/`) je opisana na koncu.

## Glava

- **Glava** je preprosto „jajce“ na vratu. Na višini traku nosilca meri 200 × 160 mm (obseg ~57 cm).
  Masko natakneš z njenim naglavnim nosilcem, kot da bi jo nosil, zato paše katerakoli maska.
  Glava je iz treh kosov: spodnji del z vratom in nogo, polica na višini oči in kupola.
  Kupola ima v pasu traku obroč, teme pa je polno, zato zdrži zategnjen nosilec in se natisne brez podpor.
- **Tiskanina** leži na **saneh** na polici. Skozi izrez v obrazu jo potisneš do **100 mm** naprej, da se
  pena na **nosu** okoli BPW21 dotakne notranje leče ADF. Sani zakleneš z **gumbom** pod polico, do katerega
  sežeš skozi usta.
- **Ploščica LED** stoji pred masko na **stojalu**:
  - bela LED sveti skozi cevko (Ø16 mm), ki se s peno dotakne zunanje leče, zato pride svetloba samo skozi
    vidno okno, ne na senzorje ADF;
  - IR LED (32,5 mm narazen) svetita naravnost v kaseto mimo cevke.
- Ker sta obe strani okna zatesnjeni, škatla ni potrebna. Če firmware javi svetlobo okolice, zatesni utora
  nožic BPW21 (glej Sestava, korak 3) ali čez vse pokrij črno krpo.
- **Nextion** je v svojem ohišju na dveh nogicah (nagib 65°), kabel podaljšaš do glave.

Model je v Fusionu v dokumentu **Nosilec - glava** (mapa *ADF tester*). Vedno ga lahko znova zgradiš s skriptami
v `glava/` iz uporabniških parametrov (*Modify → Change Parameters*).

### Deli

Datoteke STEP so v `glava/step/`, postavljene tako, kot stojijo v sestavu. V slicerju jih obrni, kot piše v stolpcu Tisk.

| Del | STEP | Tisk | Opomba |
|---|---|---|---|
| Glava spodaj | `glava_spodaj.step` | pokonci, noga na mizi, brez podpor | 4 stebrički pod robom z utori za matice (odprti proti sredini glave), usta za gumb, izhod kablov zadaj na vratu, noga s 4 luknjami |
| Polica | `polica.step` | ravno | vodili za sani, luknja za vijak gumba, 2 luknji za kable, 2 bloka za kupolo z utoroma za matici od zgoraj |
| Kupola | `kupola.step` | rob na mizi, **brez podpor** (glej spodaj) | obroč v pasu traku, polno teme nad stropom pod 35°, izrez v obrazu za sani, luknji za vijaka na sencih |
| Sani | `sani.step` | ravno | 5 distančnikov (H1–H5) z žepi za matice na spodnji strani, spodnja polovica nosu z utoroma za nožici in utoroma za matici s strani, reža z utorom za matico zaklepa |
| Nos | `nos.step` | delilna ploskev na mizi | zgornja polovica komore za BPW21, 2 ugreza za vijake |
| Gumb | `gumb.step` | obrni (ravno čelo na mizo) | žep za glavo vijaka M3 |
| Ploščica LED | `ploscica_led.step` | obrni (zadnja stran na mizo) | žep za belo LED, cevka, luknji za IR LED, 2 utora za matici pokrovčka od zgornjega roba, jeziček z utorom za matico za steber |
| Pokrovček LED | `pokrovcek_led.step` | ravno | nosi belo LED |
| Stojalo LED | `stojalo_led.step` | pokonci, z robom (brim) | noga z rezama (±40 mm naprej-nazaj), steber z režo (±25 mm po višini) |
| Nextion spredaj | `nextion_spredaj.step` | obrni (čelo na mizo) | okno nad aktivnim poljem, 4 stebrički do stranskih sten z utori za matice skozi steno |
| Nextion zadaj | `nextion_zadaj.step` | dno na mizi | 4 ugrezi za vijake, izrez za kabel na strani konektorja |
| Nextion nogica | `nextion_nogica.step` | na bok, **natisni 2×** | poševna reža za spodnji rob ohišja |

Material: PETG. **Nos, ploščico LED in pokrovček natisni v črni barvi**, da ne prepuščajo svetlobe. Črna je
dobra izbira tudi za glavo.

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

### Material za sestavo

- **Matice M3**, 21 kosov: 4 glava spodaj, 2 polica, 5 + 2 + 1 sani, 2 + 1 ploščica LED, 4 Nextion spredaj.
  - Vsi utori in žepi so široki 5,8 mm in debeli 2,6 mm (`nut_s`, `nut_h`).
  - Paše 6-kotna (ISO 4032: ključ 5,5 mm, debelina 2,4 mm) ali 4-kotna matica (DIN 562: 5,5 mm, 1,8 mm), lahko tudi mešano.
  - 6-kotno vstavi s ploskvijo ob dno utora. Nobena se v utoru ne more zavrteti.
- **Vijaki M3 × 10**, 15 kosov: 4 polica, 2 kupola, 5 tiskanina, 2 nos, 2 pokrovček LED.
- **M3 × 12**, 1 kos: gumb.
- **M3 × 20**, 5 kosov: 1 ploščica na steber (s podložko), 4 Nextion.
- Vijaki za ploščo: 4 za nogo glave in 2 s podložkama za stojalo. Dolžina je odvisna od plošče.
- **EVA pena** 3–5 mm:
  - obroček na nos: 28 × 22 mm, luknja Ø8;
  - obroček na cevko: Ø16, luknja Ø10,5.
- Obojestranski (termični) trak za belo LED.

### Sestava

1. **Matice:**
   - 4 v utore stebričkov spodnjega dela, od znotraj glave (utor je odprt proti sredini);
   - 2 od zgoraj v utora blokov police;
   - 2 s strani v utora nosu sani;
   - 2 od zgornjega roba v utora ploščice LED (potisni do konca) in 1 od zgoraj v utor jezička;
   - 4 v Nextion spredaj, od zunaj skozi utore v stranskih stenah.
   - Če matica pade iz utora, jo pritrdi s kapljico lepila ali koščkom traku.
2. **Polica** na spodnji del: 4 × M3 × 10.
3. **Tiskanina** na sani:
   - 5 matic vstavi v žepe na spodnji strani sani in sani postavi na mizo, da ne padejo ven;
   - nožici BPW21 položi v utora na nosu sani, tiskanino privij s 5 × M3 × 10 (H1–H5);
   - privij **nos** (2 × M3 × 10) in s tem stisneš nožici;
   - utora za nožici od zadaj zatesni s črnim kitom ali trakom;
   - na čelo nosu prilepi obroček iz pene.
4. **Zaklep:** matico vstavi v utor na sredini sani in sani položi med vodili.
   Vijak M3 × 12 potisni v gumb (glavo prilepi). Skozi usta ga od spodaj privij skozi polico v matico.
5. **Kabli:**
   - napajanje in Nextion gredo skozi stranski luknji v polici, po vratu navzdol in ven zadaj;
   - kabla LED (J5, J6) in NTC (J4) gredo s sanmi naprej skozi obraz. Pusti dovolj kabla za 100 mm hoda.
6. **Kupola:** posadi jo na polico in privij 2 × M3 × 10 na sencih.
7. **Plošča:** vrtanje je v tabeli spodaj. Nogo glave privij s 4 vijaki, stojalo z 2 vijakoma in podložkama skozi reži.
8. **Ploščica LED:**
   - belo LED z obojestranskim trakom prilepi na pokrovček (zadnja stran LED na pokrovček, kabel navzdol);
   - pokrovček privij z 2 × M3 × 10, da LED sede v žep;
   - IR LED potisni od zadaj (prirobnica v ugrez);
   - jeziček privij na steber z M3 × 20 in podložko skozi režo.
9. **Nextion:**
   - tiskanino položi v sprednji del;
   - kabel položi v izrez;
   - zadnji del privij s 4 × M3 × 20.

### Uporaba

1. Odvij gumb in sani potisni nazaj.
2. Masko z dvignjenim vizirjem natakni na glavo, nastavi trak in spusti vizir.
3. Sani potisni naprej, da se pena nosu rahlo dotakne notranje leče, in privij gumb.
4. Stojalo pomakni proti maski, da se pena na cevki dotakne zunanje leče.
   Višino in nagib ploščice nastaviš z vijakom na stebru.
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
| `sled_pos` | 0 mm | prikazan položaj sani (samo za ogled) |
| `bpw_gap`, `bpw_len`, `bpw_z` | 5 / 3,7 / 0,25 mm | BPW21: od roba tiskanine do prirobnice, od zadnje strani prirobnice do čela okna, os nad tiskanino |
| `nose_w`, `nose_ch`, `nose_ap` | 28 / 12 / 7 mm | širina nosu, komora za BPW21 in odprtina pred oknom |
| `notch_up`, `notch_ch` | 28 / 10 mm | izrez v obrazu nad očmi (za kable na konektorjih) in posneta zgornja vogala |
| `ring_t`, `ring_up` | 3 / 18 mm | obroč v kupoli: odebelitev stene in koliko sega nad trak |
| `crown_z0`, `crown_slope` | 20 mm / 35° | streha pod polnim temenom: začetek nad trakom in nagib od vodoravne |
| `tube_l`, `tube_od`, `tube_id` | 25 / 16 / 10,5 mm | cevka bele LED |
| `ir_dx` | 32,5 mm | razmik IR LED |
| `led_y`, `led_dz` | 235 / 0 mm | prikazan položaj ploščice LED pred osjo glave in nad očmi |
| `post_adj`, `sfoot_slot` | 25 / 80 mm | nastavitev stojala po višini (±) in dolžina rež v nogi |
| `nx_tilt` | 65° | nagib Nextiona na nogicah |
| `slide` | 0,4 mm | zračnost drsnih delov (sani med vodili) |
| `nut_s`, `nut_h` | 5,8 / 2,6 mm | utori in žepi za matice M3: širina in debelina |

**BPW21:** mere ohišja so iz datasheeta (`BPW_21_EN.pdf`, stran 8):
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
- Vsak del ima svojo skripto (`glava_spodaj.py`, `polica.py`, `kupola.py`, `sani.py`, `nos.py`, `gumb.py`, `ploscica.py`,
  `pokrovcek.py`, `stojalo.py`, `nextion_spredaj.py`, `nextion_zadaj.py`, `nextion_stojalo.py`).
- `run_part.py` zgradi del, ki ga nastaviš v `PART`; stari del se pri tem izbriše. Vrednosti `PART`:
  - `vse`: vsi deli;
  - `tiskanina`: model tiskanine za preverjanje trkov, potrebuje `hardware/ADF_tester.step`, ki ni v gitu;
  - `izvoz_step`: izvoz STEP.
- Skripto zaženeš v Fusionu (*Utilities → Scripts and Add-Ins → Create*, Python) ali pa me prosi, da jo zaženem.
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
