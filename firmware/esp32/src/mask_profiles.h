#pragma once
// Built-in filter profiles, written to /cfg/profiles.json on the first start (later edits stay on the device).
// A built-in profile added in a later firmware is appended once (mask::begin, /cfg/builtin.json), so a profile
// the user deleted does not come back.
// optrel data as published by optrel (light state, shade ranges, switching time light -> dark at 23 / 55 °C,
// opening delay, EN 379 / EN ISO 16321 class). din_light anchors the DIN scale ("known light state"),
// ts_max_us is the switching-time limit used for the verdict.
// iWeld (iweld.hu) and Telwin (telwin.com) data from their product pages, 21. 11. 2026. Model names without the
// colour of the shell (iWeld sells one model in several designs, so no article number); Telwin VANTAGE keeps the
// colour, it is part of the model name. Where iWeld gives "0.00001 mp" (10 µs) or "0,04 mp" as the switching
// time, that is not comparable with t_s by EN 379, so no ts_max_us is set and the claim is in the note.
// EWM Powershield (maker "EWM", the product line is part of the model name; ewm-sales.com product pages and
// the English manuals, 21. 11. 2026): light state from the manuals; t_s limit 40 us from "Response time
// light/dark (23 °C) 0.04 ms" in the technical data, which names EN 379 as the standard (the ECLIPSE manual says 1/25,000 s at 55 °C, the PROTECT description 1/20,000 s).
static const char DEFAULT_PROFILES[] = R"JSON([
{"maker":"optrel","model":"vegaview 2.5","art":"1006.600","din_light":2.5,"manual":[8,12],"ts_max_us":100,"ts55_us":70,"delay_s":[0.05,1],"en379":"1/1/1/2"},
{"maker":"optrel","model":"crystal 2.0","art":"1006.900","din_light":2.0,"auto":[4,12],"manual":[4,12],"ts_max_us":100,"ts55_us":70,"delay_s":[0.1,2],"en379":"1/1/1/2"},
{"maker":"optrel","model":"e684","art":"1006.500","din_light":4.0,"auto":[5,13],"manual":[5,13],"ts_max_us":170,"ts55_us":110,"delay_s":[0.1,2],"en379":"1/1/1/1"},
{"maker":"optrel","model":"neo p550","art":"1007.000","din_light":4.0,"manual":[9,13],"ts_max_us":100,"ts55_us":100,"delay_s":[0.05,1],"en379":"1/1/1/2"},
{"maker":"optrel","model":"sphereX quattro","art":"1006.580","din_light":3.0,"auto":[5,13],"manual":[5,13],"ts_max_us":170,"ts55_us":110,"delay_s":[0.05,2],"en379":"1/1/1/1","iso16321":"V1"},
{"maker":"optrel","model":"sphereX 2.5","art":"1006.680","din_light":2.5,"auto":[5,12],"manual":[4,12],"ts_max_us":100,"ts55_us":70,"delay_s":[0.05,2],"en379":"1/1/1/2","iso16321":"V2"},
{"maker":"optrel","model":"sphereX CLT","art":"1006.980","din_light":2.0,"auto":[5,12],"manual":[4,12],"ts_max_us":100,"ts55_us":70,"delay_s":[0.05,2],"en379":"1/1/1/2","iso16321":"V2"},
{"maker":"optrel","model":"panoramaxx 2.5","art":"1010.000","din_light":2.5,"auto":[5,12],"manual":[7,12],"ts_max_us":90,"ts55_us":70,"delay_s":[0.1,2],"en379":"1/1/1/2"},
{"maker":"optrel","model":"panoramaxx quattro","art":"1010.100","din_light":3.0,"auto":[4,13],"manual":[8,13],"ts_max_us":90,"ts55_us":70,"delay_s":[0.1,2],"en379":"1/1/1/1"},
{"maker":"optrel","model":"panoramaxx CLT","art":"1010.200","din_light":2.0,"auto":[4,12],"manual":[7,12],"ts_max_us":90,"ts55_us":70,"delay_s":[0.1,2],"en379":"1/1/1/2"},
{"maker":"optrel","model":"panoramaxx hybrid","art":"1010.301","din_light":3.0,"auto":[5,13],"manual":[4,9],"ts_max_us":90,"ts55_us":70,"delay_s":[0.1,2],"en379":"1/1/1/2","iso16321":"V2","note":"laser EN 207 D LB7 IR LB7 1030-1100 nm; za laser ročni način"},
{"maker":"optrel","model":"panoramaxx hybrid CLT","art":"1010.302","din_light":2.5,"auto":[4,12],"manual":[3,8],"ts_max_us":90,"ts55_us":70,"delay_s":[0.1,2],"en379":"1/1/1/2","iso16321":"V2","note":"laser EN 207 D LB7 IR LB7 1030-1100 nm; za laser ročni način"},
{"maker":"optrel","model":"panoramaxx L","art":"1010.300","din_light":2.0,"note":"pasivna laserska maska (EN 207 D LB7 IR LB8 1000-1086 nm), ne zatemni"},
{"maker":"optrel","model":"helix 2.5","art":"1050.010","din_light":2.5,"auto":[5,12],"manual":[7,12],"ts_max_us":100,"ts55_us":70,"delay_s":[0.1,2],"en379":"1/1/1/2"},
{"maker":"optrel","model":"helix quattro","art":"1050.110","din_light":3.0,"auto":[4,13],"manual":[8,13],"ts_max_us":90,"ts55_us":70,"delay_s":[0.1,2],"en379":"1/1/1/1"},
{"maker":"optrel","model":"helix CLT","art":"1050.210","din_light":2.0,"auto":[4,12],"manual":[7,12],"ts_max_us":90,"ts55_us":70,"delay_s":[0.1,2],"en379":"1/1/1/2"},
{"maker":"iWeld","model":"FALCON 5.6","din_light":4.0,"manual":[5,13],"ts_max_us":100,"delay_s":[0.1,1],"en379":"1/1/1/1","note":"4 senzorji, 100×100 mm"},
{"maker":"iWeld","model":"FANTOLIGHT DIGITAL 5.3","din_light":4.0,"manual":[5,13],"delay_s":[0.1,1],"en379":"1/1/1/2","note":"preklop po proizvajalcu 0,00001 s, meja t_s ni vpisana; 4 senzorji, 108×74 mm"},
{"maker":"iWeld","model":"FANTOM 4.6+ DIGITAL","din_light":3.0,"manual":[4,13],"delay_s":[0.05,2],"en379":"1/1/1/2","note":"oznaka CE 4/5-8/9-13: preveri svetlo stanje; preklop po proizvajalcu 0,00001 s; 4 senzorji"},
{"maker":"iWeld","model":"FANTOMAT 5.3","din_light":4.0,"manual":[5,13],"delay_s":[0.1,1],"en379":"1/1/1/2","note":"preklop po proizvajalcu 0,00001 s, meja t_s ni vpisana; 4 senzorji, 108×74 mm"},
{"maker":"iWeld","model":"NORED EYE 3","din_light":4.0,"manual":[9,13],"delay_s":[0.1,1],"en379":"1/1/1/2","note":"preklop po proizvajalcu 0,00001 s, meja t_s ni vpisana; 2 senzorja, 96×39 mm"},
{"maker":"iWeld","model":"NORED EYE 4+ DIGITAL","din_light":3.0,"manual":[4,13],"delay_s":[0.05,1],"en379":"1/1/1/2","note":"oznaka CE 4/5-8/9-13: preveri svetlo stanje; preklop po proizvajalcu 0,00001 s; 2 senzorja"},
{"maker":"iWeld","model":"PANTHER 4.6+","din_light":4.0,"manual":[5,13],"ts_max_us":80,"delay_s":[0.1,0.9],"en379":"1/1/1/1","note":"stran navaja temno 9-13, oznaka CE 4/5-8/9-13; 4 senzorji, 100×60 mm"},
{"maker":"iWeld","model":"PANTHER DIGITAL 5.1+","din_light":4.0,"manual":[5,13],"ts_max_us":80,"delay_s":[0.1,0.9],"en379":"1/1/1/1","note":"4 senzorji, 100×83 mm"},
{"maker":"iWeld","model":"PANTHER LENSCAPE 5.8","din_light":3.0,"manual":[5,13],"delay_s":[0.1,0.9],"note":"preklop po proizvajalcu »0,04 mp«, meja t_s ni vpisana; ISO 16321; 4 senzorji, 125×60 mm"},
{"maker":"iWeld","model":"ROBOTIC 5.2 DIGITAL","din_light":4.0,"manual":[5,13],"ts_max_us":100,"delay_s":[0.1,1],"en379":"1/1/1/1","note":"4 senzorji, 98×87 mm"},
{"maker":"Telwin","model":"ROUNDVIEW LED","art":"804800","din_light":3.0,"manual":[4,13],"ts_max_us":80,"delay_s":[0.09,2],"en379":"1/1/1/2","note":"4 senzorji, TIG > 2 A, svetilka LED spredaj"},
{"maker":"Telwin","model":"GRANDVIEW AIR PAPR","art":"804792","din_light":3.0,"manual":[4,14],"ts_max_us":80,"delay_s":[0.05,1.5],"en379":"1/1/1/1","note":"PAPR TH3, Bluetooth; 4 senzorji, TIG > 2 A"},
{"maker":"Telwin","model":"VANTAGE GREY XXL","art":"802937","din_light":4.0,"manual":[5,13],"ts_max_us":100,"delay_s":[0.1,1],"en379":"1/1/1/2","note":"4 senzorji, TIG > 2 A, 100×93 mm"},
{"maker":"Telwin","model":"VANTAGE RED XL","art":"802936","din_light":4.0,"manual":[5,13],"ts_max_us":100,"delay_s":[0.1,1],"en379":"1/1/1/2","note":"4 senzorji, TIG > 2 A, 100×67 mm"},
{"maker":"EWM","model":"Powershield ECLIPSE","art":"398-017809-00000","din_light":3.0,"manual":[5,13],"ts_max_us":40,"ts55_us":40,"delay_s":[0.1,1],"en379":"1/1/1/2","note":"4+2 senzorji; navodila: 1/25 000 s pri 55 °C"},
{"maker":"EWM","model":"Powershield ECLIPSE AIR","art":"398-018869-00001","din_light":3.0,"manual":[5,13],"ts_max_us":40,"ts55_us":40,"delay_s":[0.1,1],"en379":"1/1/1/2","note":"filter kot ECLIPSE (Real Lens)"},
{"maker":"EWM","model":"Powershield CLEAN","art":"398-017811-00000","din_light":4.0,"manual":[5,13],"ts_max_us":40,"delay_s":[0.1,1],"en379":"1/1/1/1","note":"4 senzorji; tabela na strani navaja razred 1/1/1/2"},
{"maker":"EWM","model":"Powershield PROTECT","art":"398-017807-00000","din_light":2.5,"manual":[4,13],"ts_max_us":40,"delay_s":[0.05,1],"en379":"1/1/1/1","note":"4 senzorji, 100×50 mm; opis navaja 1/20 000 s"}
])JSON";
