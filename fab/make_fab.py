"""Build the JLCPCB order package: bare 4-layer PCB + SMD stencil, assembled by hand.

Run from anywhere (KiCad must be closed):  python fab/make_fab.py
(KiCad's own python works too: "C:/Program Files/KiCad/10.0/bin/python.exe" fab/make_fab.py)

* Gerbers + Excellon drill with JLC's recommended KiCad settings: Protel extensions, no X2,
  no netlist attributes, soldermask subtracted from silkscreen, 6-digit coordinates, Excellon
  in mm, PTH and NPTH in separate files, zones refilled before plotting. Zipped.
  F.Paste / B.Paste are in the zip, so the same zip is uploaded for the stencil.
* Assembly drawings (top, and bottom mirrored): board outline + fab layer with pad outlines
  and reference designators, for placing parts by hand.
* Parts list grouped by value and footprint.
"""
import os, subprocess, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
K = r"C:/Program Files/KiCad/10.0/bin/kicad-cli.exe"
FAB = os.path.join(ROOT, "fab")
NAME = "ADF_tester"
PCB = os.path.join(ROOT, "hardware", NAME + ".kicad_pcb")
SCH = os.path.join(ROOT, "hardware", NAME + ".kicad_sch")
LAYERS = "F.Cu,In1.Cu,In2.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts"


def run(*a):
    r = subprocess.run([K, *a], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("kicad-cli %s failed:\n%s%s" % (" ".join(a[:3]), r.stdout, r.stderr))
    return r.stdout


def gerbers():
    out = os.path.join(FAB, "gerber")
    os.makedirs(out, exist_ok=True)
    for f in os.listdir(out):
        os.remove(os.path.join(out, f))
    run("pcb", "export", "gerbers", "--layers", LAYERS,
        "--no-x2", "--no-netlist", "--subtract-soldermask", "--precision", "6", "--check-zones",
        "-o", out + os.sep, PCB)
    run("pcb", "export", "drill", "--format", "excellon", "--excellon-units", "mm",
        "--excellon-zeros-format", "decimal", "--excellon-oval-format", "alternate",
        "--excellon-separate-th", "--drill-origin", "absolute", "-o", out + os.sep, PCB)
    z = os.path.join(FAB, NAME + "_gerber.zip")
    with zipfile.ZipFile(z, "w", zipfile.ZIP_DEFLATED) as zf:
        for f in sorted(os.listdir(out)):
            if not f.endswith(".gbrjob"):
                zf.write(os.path.join(out, f), f)
    print("gerbers:", ", ".join(sorted(os.listdir(out))))
    return z


def assembly():
    # file names are Slovenian: zgoraj = top, spodaj = bottom
    for side, layers, extra in (("zgoraj", "Edge.Cuts,F.Mask,F.Silkscreen", []), ("spodaj", "Edge.Cuts,B.Mask,B.Silkscreen", ["--mirror"])):
        pdf = os.path.join(FAB, "%s_sestava_%s.pdf" % (NAME, side))
        run("pcb", "export", "pdf", "--layers", layers, "--mode-single",
            "--black-and-white", "--drill-shape-opt", "1", "--scale", "1.6",
            *extra, "-o", pdf, PCB)
        print("assembly:", os.path.basename(pdf))


def parts_list():
    csv = os.path.join(FAB, NAME + "_BOM.csv")
    # Slovenian column labels (Oznake = refs, Vrednost = value, Odtis = footprint, Kos = qty);
    # make_sestava_karta.py reads the CSV by these names.
    run("sch", "export", "bom", "--fields", "Reference,Value,Footprint,MPN,${QUANTITY}",
        "--labels", "Oznake,Vrednost,Odtis,MPN,Kos", "--group-by", "Value,Footprint,MPN",
        "--ref-range-delimiter", "", "-o", csv, SCH)
    print("parts list:", os.path.basename(csv))


if __name__ == "__main__":
    print(run("pcb", "drc", "--schematic-parity", "--refill-zones", "--exit-code-violations",
              "-o", os.path.join(FAB, NAME + "_drc.rpt"), PCB).strip().splitlines()[-3:])
    gerbers()
    assembly()
    parts_list()
