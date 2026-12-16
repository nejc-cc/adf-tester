[English](ZAGON.md) | **Slovensko**

# Prvi zagon

Postopek gre od preprostega k celoti, zato je vsako napako mogoče najti posebej.
Ukaze za Pico pošiljaš v USB terminalu (115200), npr. `pio device monitor -d firmware/pico`, vsak ukaz v svoji vrstici.

## 1. Napajanje brez modulov
- Pico in ESP32 še nista nameščena. Na J1 priklopi 5 V z omejitvijo toka (npr. 0,3 A).
- Izmeri: +5V, +3.3VA (LP5907, 3,30 V), VBIAS na TP3 ≈ 97 mV.

## 2. Pico
- Naloži `firmware.uf2` (BOOTSEL + USB) ali `pio run -d firmware/pico -t upload`.
- V terminalu se izpiše `{"ev":"hello",...}` in `{"ev":"config",...}`. Zelena LED na Picu na kratko utripa vsako sekundo.
- `{"cmd":"status"}`: brez NTC je `ntc_c` `null`, z NTC sobna temperatura.

## 3. Svetloba in obseg TIA
- Bela LED priklopljena, maske še ni na glavi.
- `{"cmd":"light"}` vrne fototok in obseg. TP1 (TIA) pri tem kaže 0,1–2,8 V.
- Če je fototok izven 30–1000 µA, nastavi RV1 (pri `too_bright` zmanjšaj tok, pri `too_dark` ga povečaj).
- `{"cmd":"calibrate"}` shrani referenco brez maske (potrebna samo za absolutno svetlo stanje in maske brez vpisanega
  svetlega stanja; razdalja mora biti enaka kot z masko, glej zavihek Navodila v spletnem vmesniku).
- Spletni vmesnik, **Nastavitve → Senzor v živo**: ko vklopiš belo LED, mora vrednost narasti (SIG_LO nad VBIAS).
  Če oba kanala padeta na ~20 kod, je BPW21 obrnjena (pri BPW21-O je jeziček anoda, katoda gre v pad `K`).

## 4. IR
- Osciloskop na TP4 (1 V/A).
- `{"cmd":"config","ir_ma":100,"mod_hz":0}` in nato `{"cmd":"darken"}`: na TP4 je impulz 0,1 V, dolg ~10–15 ms (strojna omejitev).
- `{"cmd":"config","mod_hz":1000}`: med zajemom pravokotni signal 1 kHz.

## 5. Maska
- Maska na glavi, pena nosu na notranji leči, pena cevke na zunanji leči (IR LED tako svetita v njene senzorje).
- `{"cmd":"darken"}` vrne `curve` vrstice in `result` z `t3x`, `ts`, `d_od`.
- Če maska zatemni že ob vklopu bele LED (njeni senzorji vidijo LED), mora biti čakanje po vklopu (`settle_ms`,
  privzeto 1500 ms) daljše od zakasnitve maske, sicer meritev javi `too_dark`. V živem pogledu se vidi, koliko časa
  je maska temna.
- `{"cmd":"raw","from":0,"n":600}` izpiše surove kode ADC prvih 1,2 ms (sode = SIG_LO, lihe = SIG_HI) za pregled.

## 6. ESP32 in Nextion
- Naloži ESP32 prek USB: `pio run -d firmware/esp32 -t upload` (spletni vmesnik je vgrajen v firmware).
  Pozneje gredo posodobitve ESP32, Pica in zaslona prek spletnega vmesnika (Nastavitve → Posodobitve).
- Brez shranjenega WiFi omrežja odpre točko `ADF-Tester` (geslo `adf-tester`), stran je na `http://192.168.4.1`.
- Na zavihku **Nastavitve** vpiši domače omrežje. Po ponovnem zagonu je stran na `http://adf-tester.local`.
- Nextion: najprej v Editorju naredi strani po `firmware/README.sl.md`, naloži `.tft` prek kartice SD, nato priklopi J10.
