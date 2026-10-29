# Ohišje ADF testerja

Stolp s tiskanino pokonci (BPW21 na vrhu, okno gleda navzgor) na podstavku. Masko ali kaseto položiš na vrh
stolpa z EVA peno okoli senzorja. Belo in IR LED nosi ločen nosilec nad masko (še ni narisan).
Zaslon Nextion je v svojem ohišju na kablu.

Model je v Fusionu (dokument **ADF Tester**). Gradijo ga skripte v `fusion/` iz uporabniških parametrov
(*Modify → Change Parameters*), zato mere spreminjaš tam.

## Deli

| Del | Tisk (orientacija) | Opomba |
|---|---|---|
| Sprednja lupina | na sprednji ploskvi, odprta stran gor | zgornja stena z odprtino za BPW21, sprednji distančniki z vložki, luknja za trimer RV1 |
| Zadnja lupina | na zadnji ploskvi | zadnji distančniki, ugrezi za glave vijakov zadaj |
| Podstavek | na glavo (zgornja plošča na mizi) | odprtina za kable, navoja za uvodnici M20 × 1,5 zadaj (bloka visita z zgornje plošče, podpore niso potrebne), reže za senzor okolice desno |
| Dno podstavka | ravno | žepi za kvadratne matice spodaj |

Predlagan material: PETG. Debelina sten stolpa 2,4 mm (približno 6 obodov pri šobi 0,4 mm).

## Sestava

1. Vložki M3 (CNC Kitchen), 9 kosov:
   - 4 v sprednje distančnike (H1–H4);
   - 1 v zadnji distančnik H5;
   - 2 v stebrička spodaj na sprednji lupini;
   - 2 v stebrička spodaj na zadnji lupini.
2. Tiskanino položi na zadnje distančnike. Pri H5 (ob sponki WAGO) jo privij z **M3 × 10** od spredaj.
3. Nadeni sprednjo lupino; BPW21 gre skozi režo v zgornji steni. Od zadaj privij **4 × M3 × 12** (H1–H4)
   skozi zadnjo lupino in tiskanino v vložke sprednjih distančnikov.
4. Uvodnici **M20 × 1,5** privij v navoja v zadnji steni podstavka (8 mm navoja, protimatici nista potrebni).
   Če je navoj pretesen ali preohlapen, spremeni `gland_clear` in podstavek natisni znova.
   Kable speljaj skozi odprtino v podstavek in ven skozi uvodnici.
   Stolp privij na podstavek od znotraj s **4 × M3 × 10**.
5. Dno: **4 × M3 × 35** od zgoraj skozi vogale podstavka in dno v **4 kvadratne matice** M3.
   Za privijačenje na železno ploščo uporabi iste luknje (brez matic).

Trimer RV1 nastaviš skozi luknjo Ø3,5 v sprednji lupini.

## Parametri (izbor)

| Parameter | Privzeto | Pomen |
|---|---|---|
| `wall` | 2,4 mm | stene stolpa |
| `front_h` | 24 mm | prostor pred tiskanino (najvišji del: WAGO 16,4 mm nad ploščo) |
| `back_h` | 7 mm | prostor za tiskanino (nožice THT do 4,8 mm) |
| `bot_clear` | 15 mm | prostor pod tiskanino za žice |
| `top_t` | 2,4 mm | zgornja stena; okno BPW21 je 1,3 mm pod njeno površino |
| `bpw_d` | 10 mm | odprtina za BPW21 |
| `base_w`, `base_d`, `base_h` | 120 × 100 × 40 mm | podstavek |
| `gland_d`, `gland_dx` | 18,5 / 50 mm | luknji pod navoj M20 × 1,5 (Fusion ju preoblikuje v navoj) in razmik med njima |
| `gland_thread_l`, `gland_boss_w` | 8 / 28 mm | dolžina navoja (3 mm stene + blok znotraj) in širina bloka |
| `gland_clear` | 0,15 mm | radialna zračnost navoja za tisk |
| `ins_d`, `ins_l` | 4,0 / 6 mm | luknje za vložke |
| `corner_screw` | 35 mm | dolžina vogalnih vijakov; ugrez se prilagodi sam |

Mere tiskanine (`pcb_*`, `bpw_x`, `bpw_y`) in položaji lukenj so iz KiCada in jih ne spreminjaj.

## Skripte

`fusion/lib.py` vsebuje skupne funkcije, `front.py`, `rear.py`, `base.py` in `plate.py` pa posamezne dele.
Del ponovno zgradiš (stari se izbriše) z `run_part.py` (nastavi `PART`): v Fusionu *Utilities → Scripts and Add-Ins → Create* (Python) in prilepi vsebino, ali pa me prosi, da ga zaženem.
Tiskanina je v komponenti „Tiskanina (pokonci)“, ki jo zasuče pokonci.
