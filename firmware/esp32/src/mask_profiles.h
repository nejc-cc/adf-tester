#pragma once
// Built-in filter profiles, written to /cfg/profiles.json on the first start (later edits stay on the device).
// optrel data as published by optrel (light state, shade ranges, switching time light -> dark at 23 / 55 °C,
// opening delay, EN 379 / EN ISO 16321 class). din_light anchors the DIN scale ("known light state"),
// ts_max_us is the switching-time limit used for the verdict.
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
{"maker":"optrel","model":"helix CLT","art":"1050.210","din_light":2.0,"auto":[4,12],"manual":[7,12],"ts_max_us":90,"ts55_us":70,"delay_s":[0.1,2],"en379":"1/1/1/2"}
])JSON";
