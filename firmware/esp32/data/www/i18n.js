'use strict';
// Slovenian / English. The page is written in Slovenian; EN maps each Slovenian string to English.
// T('…') translates a fixed string, L(sl, en) picks one of two (for sentences with values).
// Static text in index.html is translated in place by i18nApply(); paragraphs with markup come in
// two versions (data-lang="sl" / data-lang="en").

let lang = 'en';  // English unless Slovenian was chosen (the SL / EN buttons store the choice)
try { lang = localStorage.getItem('adf-lang') === 'sl' ? 'sl' : 'en'; } catch { /* no storage */ }

const EN = {
  // tabs, header
  'povezujem …': 'connecting …', 'Meritev': 'Measurement', 'Zgodovina': 'History', 'Nastavitve': 'Settings',
  'Navodila': 'Instructions', 'Postavitev, pogled od zgoraj': 'Set-up, seen from above',
  'ni povezave, ponovno povezujem …': 'no connection, reconnecting …', 'Pico se ne odziva': 'Pico not responding',
  'okolica': 'ambient', 'Svetla tema': 'Light theme', 'Temna tema': 'Dark theme',
  'Samodejno (po sistemu)': 'Automatic (system)',
  // measurement tab
  'Maska': 'Helmet', 'ni vpisana': 'not entered', 'Shrani kot profil': 'Save as profile', 'Izbriši profil': 'Delete profile',
  'Zatemnitev': 'Darkening', 'Odpiranje': 'Opening', 'Prag občutljivosti': 'Sensitivity threshold', 'Prekini': 'Abort',
  'Zatemnitev + odpiranje': 'Darkening + opening', 'zatemnitev + odpiranje': 'darkening + opening',
  'Odstopanja': 'Deviations', 'začetek': 'start', 'DIN temno': 'shade dark', 'opomba': 'note', 'do 10 %': 'to 10 %',
  'držanje': 'hold', 'najvišji r med držanjem': 'highest r while held', 't od vklopa IR (µs)': 't from IR on (µs)',
  't od izklopa IR (µs)': 't from IR off (µs)', 'Svetloba IR na senzorju (odšteta)': 'IR light at the sensor (taken off)',
  'svetloba IR (%)': 'IR light (%)',
  'Primerjava z zahtevami': 'Comparison with the requirements', 'profil': 'profile', 'vpisano pri maski': 'entered with the helmet',
  'Merilo': 'Criterion', 'Izmerjeno': 'Measured', 'Zahteva': 'Requirement', 'Vir': 'Source', 'Ocena': 'Verdict',
  'Preklopni čas t_s': 'Switching time t_s', 'Temno stanje (DIN)': 'Dark state (shade)', 'Svetlo stanje (DIN)': 'Light state (shade)',
  'Zakasnitev odpiranja (50 %)': 'Opening delay (50 %)',
  'Pripravljen': 'Ready', 'Ni meritve': 'No measurement', 'Optična gostota': 'Optical density', 'Prehod': 'Transition',
  'Celoten zajem': 'Full capture', 'oznake': 'marks', 'Izvoz:': 'Export:', 'Zapisnik maske (PDF)': 'Helmet report (PDF)',
  // wizard
  'Nova maska': 'New helmet', 'Naprej': 'Next', 'Nazaj': 'Back',
  // e-mail
  'Po e-pošti': 'By e-mail', 'Pošlji po e-pošti': 'Send by e-mail', 'Prejemniki': 'Recipients', 'Priloge': 'Attachments',
  'PDF meritve': 'Measurement PDF', 'CSV meritve': 'Measurement CSV', 'Jezik prilog in besedila': 'Language of the attachments and text',
  'Jezik': 'Language', 'slovensko': 'Slovenian', 'angleško': 'English', 'oba': 'both',
  'Združi v eno masko': 'Merge into one helmet',
  'Zaslon': 'Display', 'Osvetlitev': 'Brightness', 'Ugasni po': 'Sleep after', 'nikoli': 'never',
  'Jezik zaslona': 'Display language',
  'Zaslon ugasne, ko se ga toliko časa nihče ne dotakne, in se zbudi ob dotiku ali tipki START na testerju. Dotik, ki ga zbudi, ne pritisne ničesar. Nastavitev se shrani na testerju.':
    'The display goes dark when nobody touches it for that long and wakes on a touch or the START button on the tester. The touch that wakes it presses nothing. The setting is stored on the tester.', 'Pošlji': 'Send', 'Zapri': 'Close', 'E-pošta': 'E-mail',
  'Luč v prostoru': 'Room light', 'Pred meritvijo ugasni luč v prostoru': 'Switch the room light off before a measurement',
  'Naslov Home Assistanta': 'Home Assistant address', 'Dolgotrajni žeton': 'Long-lived token',
  'Certifikat CA (https z lastnim certifikatom)': 'CA certificate (https with your own certificate)',
  'Odstrani certifikat CA': 'Remove the CA certificate',
  'Luč v Home Assistantu': 'Light in Home Assistant', 'Po ugašanju počakaj (ms)': 'Wait after switching off (ms)',
  'Prižgi nazaj, ko toliko s ni nove meritve': 'Switch on again after this many s without a new measurement',
  'Preveri povezavo': 'Check the connection', 'Shrani': 'Save', 'Ugašam luč v prostoru …': 'Switching the room light off …',
  'Tester pred meritvijo (tudi s tipko START) prek Home Assistanta ugasne luč, če gori, počaka, da Home Assistant javi, da je ugasnjena, in še nastavljeni čas, nato meri. Ko nove meritve toliko časa ni, luč prižge nazaj, a samo, če jo je ugasnil sam. Žeton ustvariš v Home Assistantu (Profil → Varnost → Dolgotrajni žetoni za dostop) in ga prilepiš sem. Tester ga shrani in ga nikoli ne pošlje nazaj; prazno polje pusti shranjenega. Stran gre prek HTTP, zato žeton vpisuj samo v domačem omrežju. Če Home Assistant uporablja https s certifikatom lastnega CA, izberi še datoteko certifikata tega CA (samo certifikat, nikoli zasebnega ključa). Namesto tega lahko naslov in žeton zapišeš na kartico SD v datoteko ha.txt (vrstice url=…, token=…, po želji entity=…), ki jo tester ob zagonu prebere in izbriše.':
    'Before a measurement (also with the START button) the tester switches the light off through Home Assistant if it is on, waits until Home Assistant reports it off plus the set time, then measures. When no new measurement comes for that long, it switches the light on again, but only if it switched it off itself. Create the token in Home Assistant (Profile → Security → Long-lived access tokens) and paste it here. The tester stores it and never sends it back; an empty field keeps the stored one. The page uses HTTP, so enter the token only on your home network. If Home Assistant uses https with a certificate from your own CA, also choose the certificate file of that CA (only the certificate, never the private key). Instead, you can write the address and token to the SD card, file ha.txt (lines url=…, token=…, optionally entity=…), which the tester reads at start-up and deletes.',
  'Preizkusno sporočilo': 'Test message', 'Pošlji preizkusno sporočilo': 'Send a test message',
  'Popravi podatke o maski': 'Correct helmet data', 'Podatki o maski te meritve': 'Helmet data of this measurement',
  'Shrani popravek': 'Save correction', 'Tabela točk': 'Data points', 'Razlaga meritev': 'How the tests work',
  'Išči': 'Search', 'maska, serijska št., stranka, vrsta': 'helmet, serial no., customer, type',
  // settings
  'IR blisk': 'IR flash', 'Tok IR (mA)': 'IR current (mA)', 'Utripanje (Hz, 0 = trajno)': 'Modulation (Hz, 0 = steady)',
  'Razmerje vklopa (%)': 'Duty cycle (%)', 'Ponovitve': 'Repetitions',
  'Zamik proženja med ponovitvami (ločljivost 4 µs / ponovitve)': 'Shift the trigger between repetitions (resolution 4 µs / repetitions)',
  'Dolžina zajema (ms)': 'Capture length (ms)', 'Preklop na Rf 27 kΩ po (ms, 0 = brez)': 'Switch to Rf 27 kΩ after (ms, 0 = never)',
  'Čakanje po vklopu bele LED (ms, vse meritve)': 'Wait after the white LED turns on (ms, all tests)',
  'Obseg TIA': 'TIA range', 'samodejno': 'automatic', '27 kΩ (šibka svetloba)': '27 kΩ (weak light)',
  '2,7 kΩ (močna svetloba)': '2.7 kΩ (strong light)', '2,7 kΩ': '2.7 kΩ','Odpiranje in tipka': 'Opening and button',
  'Zatemnjeno pred izklopom IR (ms)': 'Dark before IR off (ms)', 'Zajem po izklopu IR (ms)': 'Capture after IR off (ms)',
  'Tipka START sproži': 'START button runs', 'zatemnitev': 'darkening', 'odpiranje': 'opening',
  'prag občutljivosti': 'sensitivity threshold', 'Shrani nastavitve': 'Save settings',
  'Statusne LED': 'Status LEDs', 'LED na modulih': 'Module LEDs',
  'Ugasni LED na ESP32 in Picu med meritvami in v živem pogledu': 'Turn the ESP32 and Pico LEDs off during tests and the live view',
  'Svetloba in kalibracija': 'Light and calibration',
  'Kalibracija izmeri belo LED brez maske. Potrebna je samo za absolutno svetlo stanje; časi in temno stanje maske z vpisanim svetlim stanjem so pravilni tudi brez nje. Postopek je v Navodilih.':
    'Calibration measures the white LED without a helmet. It is needed only for the absolute light state; the times and the dark state of a helmet with a known light state are right without it. See Instructions for the procedure.',
  'Izmeri svetlobo': 'Measure light', 'Kalibriraj (brez maske)': 'Calibrate (no helmet)', 'Senzor v živo': 'Live sensor',
  'Začni': 'Start', 'Ustavi': 'Stop', 'Bela LED': 'White LED', 'Obseg': 'Range', 'Ničla': 'Zero', 'Referenca': 'Reference',
  'Log. os': 'Log axis', 'Ime omrežja': 'Network name', 'Geslo': 'Password', 'Pokaži geslo': 'Show password',
  'Shrani in ponovno zaženi': 'Save and restart', 'Naprava': 'Device', 'Ponovno zaženi Pico': 'Restart Pico',
  'Posodobitve': 'Updates', 'Posodobi ESP32': 'Update ESP32', 'Pico (firmware.bin ali .gz)': 'Pico (firmware.bin or .gz)',
  'Posodobi Pico': 'Update Pico', 'Zaslon Nextion (.tft)': 'Nextion display (.tft)', 'Hitrost prenosa': 'Transfer speed',
  '921600 baud (hitro)': '921600 baud (fast)', '115200 baud (počasi, zanesljivo)': '115200 baud (slow, reliable)',
  'Posodobi zaslon': 'Update display',
  // mask form
  'Profil': 'Profile', 'Proizvajalec': 'Manufacturer', 'Model': 'Model', 'Številka artikla': 'Article number',
  'Serijska številka': 'Serial number', 'Stranka (lastnik)': 'Customer (owner)', 'Stranka': 'Customer', 'Svetlo stanje (DIN, znano)': 'Light state (shade, known)',
  'Nastavljena stopnja (DIN)': 'Shade set (DIN)', 'Meja t_s (µs)': 't_s limit (µs)', 'Opomba': 'Note',
  '– brez profila –': '– no profile –', 'Pomoč': 'Help',
  // summary
  'Preklopni čas t_s (EN 379)': 'Switching time t_s (EN 379)', 'Meja t_s': 't_s limit', 'Čas do 3× temnega stanja': 'Time to 3× dark state',
  'Začetek zatemnitve (−10 %)': 'Darkening starts (−10 %)', 'Do 10 % svetlobe': 'To 10 % light', 'Svetlo stanje': 'Light state',
  'Temno stanje': 'Dark state', 'Sprememba stopnje': 'Shade change', 'Nastavljena stopnja': 'Shade set',
  'Tok IR / utripanje': 'IR current / modulation', 'trajno': 'steady', 'Začetek odpiranja': 'Opening starts',
  'Do 50 % svetlobe': 'To 50 % light', 'Do 90 % svetlobe': 'To 90 % light', 'Temno stanje (ΔDIN)': 'Dark state (ΔDIN)',
  'Zatemnjeno pred izklopom': 'Dark before IR off', 'Utripanje': 'Modulation', 'Korakov': 'Steps',
  'Temperatura kasete': 'Cassette temperature', 'Okolica': 'Ambient', 'Fototok svetlo': 'Photocurrent, light state',
  'Opomba o maski': 'Helmet note', 'Napaka': 'Error', 'ustreza': 'pass', 'ne ustreza': 'fail',
  'vpisano': 'entered', 'kalibracija': 'calibration', 'brez kalibracije': 'not calibrated',
  // chart, table, exports
  'Ni krivulje za prikaz.': 'No curve to show.', 'Začni meritev ali izberi meritev v zgodovini.': 'Start a test or pick one in the history.',
  'optična gostota': 'optical density', 'stopnja DIN': 'shade number', 'ΔDIN (relativno)': 'ΔDIN (relative)',
  'čas (ms)': 'time (ms)', 'čas (µs)': 'time (µs)', 'korak': 'step', 'tok IR (mA)': 'IR current (mA)', 'IR vklop': 'IR on',
  '3× temno': '3× dark', 'IR izklop': 'IR off', 'ponovitev': 'run', 'kanal': 'channel', 'Čas': 'Time', 'zatemni': 'darkens',
  'r min': 'r min', 'da': 'yes', 'ne': 'no', 'Povzetek': 'Summary', 'Krivulja': 'Curve', 'meritev': 'measurement',
  'Preklopni čas t_s po EN 379: integral relativne prepustnosti od vklopa IR do 3× temnega stanja.':
    'Switching time t_s per EN 379: integral of the relative transmittance from IR on to 3× the dark state.',
  'Zapisnik preizkusa samodejnega varilnega filtra': 'Test report: automatic welding filter',
  'Proizvajalec in model': 'Manufacturer and model', 'Svetlo stanje (podatek)': 'Light state (datasheet)',
  'Stopnje ročno / samodejno': 'Shades manual / automatic', 'Meja preklopnega časa': 'Switching time limit',
  'Razred EN 379': 'EN 379 class', 'Skupna ocena: ': 'Overall: ', 'USTREZA': 'PASS', 'NE USTREZA': 'FAIL',
  'brez ocene (ni meje t_s ne nastavljene stopnje)': 'not rated (no t_s limit and no shade set)',
  // history
  'čas': 'time', 'vrsta': 'type', 'maska': 'helmet', 'rezultat': 'result', 'ocena': 'verdict', 'kaseta': 'cassette',
  'Briši': 'Delete', 'Izvozi izbrane (ZIP)': 'Export selected (ZIP)', 'Izbriši izbrane': 'Delete selected',
  'Izberi vse': 'Select all', 'Izberi': 'Select', 'Brišem …': 'Deleting …', 'Brisanje ni uspelo.': 'Delete failed.',
  'Meritev poteka, brisanje ni mogoče.': 'A test is running, cannot delete now.', 'Ni zadetkov.': 'No matches.','Ni shranjenih meritev.': 'No stored measurements.', 'prag': 'threshold',
  // states, notes
  'Merim …': 'Measuring …', 'Meritev že poteka.': 'A test is already running.', 'Ukaz ni uspel.': 'Command failed.',
  'Meritve ni mogoče naložiti.': 'Cannot load the measurement.', 'Najprej izberi meritev maske.': 'First pick a measurement of the helmet.',
  'Shranjeno.': 'Saved.', 'Poslano Picu …': 'Sent to the Pico …', 'Shranjevanje ni uspelo.': 'Saving failed.',
  'Shranjeno, velja za naslednje meritve.': 'Saved, applies to the next tests.', 'Za profil vpiši vsaj model.': 'Enter at least the model for a profile.',
  'Ta maska nima profila.': 'This helmet has no profile.', 'Profil izbrisan.': 'Profile deleted.',
  'Profila ni mogoče shraniti.': 'Cannot save the profile.', 'Meritev poteka, poskusi pozneje.': 'A test is running, try later.',
  'Shranjujem …': 'Saving …', 'Popravek ni uspel.': 'Correction failed.', 'Popravek shranjen.': 'Correction saved.',
  'Meritev poteka, živi pogled ni mogoč.': 'A test is running, no live view.',
  'Živi pogled se je ustavil (60 s brez odziva strani).': 'Live view stopped (60 s without the page).',
  'Pritisni Začni.': 'Press Start.', 'NASIČENO, preveč svetlobe': 'SATURATED, too much light', 'vklop': 'on', 'izklop': 'off',
  'ničla': 'zero', 'fototok': 'photocurrent', 'fototok (nA)': 'photocurrent (nA)', 'fototok (µA)': 'photocurrent (µA)',
  'Za oceno stopnje na maski izklopi ShadeTronic (ročni način). ': 'Switch ShadeTronic off on the helmet (manual mode) to rate the shade. ',
  'Brez znanega svetlega stanja se stopnja oceni iz kalibracije. ': 'Without a known light state the shade is rated from the calibration. ',
  'ročno': 'manual', 'odpiranje ': 'opening ', 't_s pri 55 °C': 't_s at 55 °C', 'nastavljena DIN': 'shade set',
  'Izberi firmware.bin za ESP32.': 'Pick firmware.bin for the ESP32.', 'Izberi firmware za Pico.': 'Pick the Pico firmware.',
  'Izberi .tft za zaslon.': 'Pick the .tft for the display.', 'Pripravljam zaslon …': 'Preparing the display …',
  'Nalagam firmware ESP32 …': 'Uploading the ESP32 firmware …', 'Pošiljam na ESP32 …': 'Sending to the ESP32 …',
  'Prenašam na Pico …': 'Transferring to the Pico …', 'Naloženo. ESP32 se ponovno zažene, stran se poveže sama.':
    'Uploaded. The ESP32 restarts, the page reconnects by itself.',
  'Zaslon ali Pico se še posodablja. ESP32 posodobi, ko se konča.':
    'The display or the Pico is still being updated. Update the ESP32 when it is done.', 'povezava prekinjena': 'connection lost', 'ni odziva': 'no answer',
};

// Pico error codes; the Pico's own message (Slovenian) stays for unknown codes
const ERR_EN = {
  ambient: 'Ambient light reaches the sensor: rest the nose and the tube on the helmet lenses or cover with a black cloth.',
  save: 'The measurement could not be saved: check the SD card (or the storage is full).',
  too_bright: 'Too much light: lower the white LED current (RV1).',
  too_dark: 'Too little light: the helmet may still be dark (longer wait after the LED turns on) or the white LED is too weak (RV1).',
  no_dark: 'The helmet did not darken: aim the IR LEDs at its sensors or raise the IR current.',
  no_dark_some: 'The helmet did not darken in every repetition; the ones where it did are used.',
  no_reopen: 'The helmet did not open within 5 s (check its delay setting).',
  hold_open: 'The helmet opened while the IR held it dark in some repetitions (see Repetitions).',
  no_open_some: 'The helmet did not open within the capture in some repetitions (longer capture after IR off).',
  capture: 'Capture failed.', busy: 'A test is running.', cmd: 'Unknown command.',
};
const NOTE_EN = {  // threshold notes from the Pico
  'Maska ne zatemni niti pri največjem toku.': 'The helmet does not darken even at the highest current.',
  'Meritev prekinjena.': 'Test aborted.', 'Maska se ni odprla.': 'The helmet did not open.',
  'Maska zatemni že pri najmanjšem toku.': 'The helmet darkens already at the lowest current.',
};

function T(s) { return lang === 'en' && s != null && EN[s] !== undefined ? EN[s] : s; }
function L(sl, en) { return lang === 'en' ? en : sl; }
function errText(e) { return lang === 'en' ? ERR_EN[e.code] || e.msg : e.msg; }
function noteText(s) { return lang === 'en' ? NOTE_EN[s] || s : s; }

// static texts of index.html: collected once, switched in place
const I18N_SKIP = '#conn, #masksum, #m_state, #e_state, #state, #mtitle, #summary, #ptable, #htable, #lightnote, #live_val, ' +
  '#live_rel, #live_raw, #wifinote, #devnote, #bootnote, #hselnote,#fwstate, #cfgnote, #dispnote, #dimval, #rlnote, #m_hint, #e_hint, #live_go, #m_prof, #e_prof, #helptip, ' +
  '[data-lang], script, style, code';
let i18nNodes = null;
function i18nCollect() {
  i18nNodes = [];
  const w = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
  for (let n; (n = w.nextNode());) {
    const key = n.textContent.replace(/\s+/g, ' ').trim();
    if (!key || EN[key] === undefined || n.parentElement.closest(I18N_SKIP)) continue;
    i18nNodes.push({ n, sl: n.textContent, key });
  }
  for (const el of document.querySelectorAll('[placeholder], [aria-label]')) {
    for (const a of ['placeholder', 'aria-label']) {
      const v = el.getAttribute(a);
      if (v && EN[v] !== undefined) i18nNodes.push({ el, a, sl: v });
    }
  }
}
function i18nApply() {
  if (!i18nNodes) i18nCollect();
  for (const it of i18nNodes) {
    if (it.n) it.n.textContent = lang !== 'en' ? it.sl : it.sl.includes(it.key) ? it.sl.replace(it.key, EN[it.key]) : ' ' + EN[it.key] + ' ';
    else it.el.setAttribute(it.a, lang === 'en' ? EN[it.sl] : it.sl);
  }
  for (const el of document.querySelectorAll('[data-lang]')) el.hidden = el.dataset.lang !== lang;
  for (const el of document.querySelectorAll('.help')) el.setAttribute('aria-label', T('Pomoč'));
  for (const b of document.querySelectorAll('#theme button')) b.title = b.getAttribute('aria-label');
  document.documentElement.lang = lang;
  for (const b of document.querySelectorAll('#lang button')) b.setAttribute('aria-pressed', String(b.dataset.l === lang));
}
