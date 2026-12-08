# Licences

ADF tester © 2026 Nejc Koncan (nejc.cc). Everything in this repository is open: you may use, change and share it,
also commercially, as long as you name the source (the author and a link to this repository) and keep the licence
notices. Each part uses the licence that fits it:

| Part | Licence | Text |
|---|---|---|
| Firmware and software: `firmware/` (ESP32, Pico, web interface, Nextion project and tools) and the Python scripts in `fab/` and `ohisje/` | MIT | [`LICENSES/MIT.txt`](LICENSES/MIT.txt) |
| Electronics: `hardware/` (schematic, PCB), `libraries/` (symbols, footprints), `fab/` (Gerber files, BOM, assembly drawings and instructions, order lists) and `shema.pdf` | CERN-OHL-P-2.0 | [`LICENSES/CERN-OHL-P-2.0.txt`](LICENSES/CERN-OHL-P-2.0.txt) |
| Enclosure and documentation: `ohisje/` (STEP models, pictures, instructions) and this README | CC BY 4.0 | [`LICENSES/CC-BY-4.0.txt`](LICENSES/CC-BY-4.0.txt) |

Suggested attribution: *Based on ADF tester by Nejc Koncan (nejc.cc), https://github.com/nejc-cc/adf-tester*.

## Third-party parts

These keep their own licences:

- **Fonts** for the Nextion display (`firmware/nextion/*.zi`, also embedded in the `.HMI` projects) are converted from
  Inter, © The Inter Project Authors, SIL Open Font License 1.1: [`firmware/nextion/OFL.txt`](firmware/nextion/OFL.txt).
  The converted fonts stay under the OFL.
- **Icons** on the Nextion screens (`firmware/nextion/img/`, `firmware/nextion/design/`) are from Material Design Icons
  by Pictogrammers, Apache License 2.0: [`LICENSES/Apache-2.0.txt`](LICENSES/Apache-2.0.txt). Details in
  [`firmware/nextion/NOTICE.md`](firmware/nextion/NOTICE.md).
- **Root certificates** in `firmware/esp32/src/mail_ca.h` are public certificates of their certificate authorities.

## Not included

The 3D models of the Waveshare ESP32-S3-Zero and WAGO 254-846, the BPW 21 datasheet and the ESP32-S3-Zero schematic
may not be redistributed; download them from the manufacturers (see `hardware/` and
`libraries/3dmodels/WAGO_254-846_terms-of-use.txt`). The WAGO 254 footprint only uses dimensions measured on the model.

---

**Slovensko:** vse je odprto – uporabljaš, spreminjaš in deliš lahko tudi v komercialne namene, navesti moraš vir
(avtorja in povezavo do repozitorija) in ohraniti obvestila o licencah. Firmware in programi: MIT; elektronika:
CERN-OHL-P-2.0; ohišje in dokumentacija: CC BY 4.0; pisava Inter: OFL 1.1; ikone: Apache 2.0.
