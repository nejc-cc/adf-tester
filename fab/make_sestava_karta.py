"""Hand-soldering order: fab/SESTAVA.md (checklist) and fab/SESTAVA_karta.html (interactive board map:
click a bag, the board shows where its parts go). Both come from the STEPS list below.

Run with KiCad's python (it needs pcbnew; the PCB is only read):
  "C:/Program Files/KiCad/10.0/bin/python.exe" fab/make_sestava_karta.py [--fragment OUT.html]

* Part positions, pads and silkscreen come from hardware/ADF_tester.kicad_pcb
  (silkscreen via kicad-cli SVG export, pads via pcbnew).
* Values and TME symbols come from the STEPS list below, not from the PCB
  (the PCB still has old values on F.Fab until "Update PCB from Schematic").
* Checks: every BOM reference is in exactly one part row, and its TME symbol matches NAROCILO_TME.md.
* Writes fab/SESTAVA.md and fab/SESTAVA_karta.html (a complete page for any browser).
  --fragment also writes the page without the <html>/<head> wrapper, for publishing as an Artifact.
"""
import csv, io, json, math, os, re, subprocess, sys, tempfile
import xml.etree.ElementTree as ET

import pcbnew

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PCB = os.path.join(ROOT, "hardware", "ADF_tester.kicad_pcb")
OUT = os.path.join(ROOT, "fab", "SESTAVA_karta.html")
OUT_MD = os.path.join(ROOT, "fab", "SESTAVA.md")
K = r"C:/Program Files/KiCad/10.0/bin/kicad-cli.exe"


# --------------------------------------------------------------------------------------------
# Build order for hand soldering. kind: part = a bag of parts for these refs,
# info = a check or measurement at these refs, off = goes off-board to this connector.

def R(sym, val, refs, desc="", note="", kos=None, kind="part", again=False):
    refs = refs.split()
    return dict(sym=sym, val=val, refs=refs, desc=desc, note=note,
                kos=str(kos if kos is not None else len(refs)), kind=kind, again=again)


STEPS = [
    dict(title="Upori 0805",
         hint="Upori niso polarizirani. Vrednost preveri po napisu (štiri številke, zadnja pove število ničel). "
              "Postopek za vse SMD dele: en pad pocini, del s pinceto potisni v stopljen cin, nato zaspajkaj še drugo stran.",
         rows=[
             R("RC0805FR-071K", "1k", "R2 R6 R7 R8 R15 R18 R20 R24 R27", "napis 1001"),
             R("RC0805FR-074K7", "4,7k", "R19 R21 R22 R30 R31", "napis 4701",
               "R30 in R31 sta spodaj: zaspajkaj ju zdaj, ko je zgornja stran še prazna. R19 je 4,7k, ne 100k."),
             R("RC0805FR-07100K", "100k", "R5 R12 R28 R29", "napis 1003"),
             R("RC0805FR-0710K", "10k", "R10 R13", "napis 1002"),
             R("RC0805FR-07100R", "100 Ω", "R14 R26", "napis 1000", "Tretji kos shrani za belo LED (zadnji korak)."),
             R("RC0805FR-0733K", "33k", "R1", "napis 3302"),
             R("RC0805FR-0727K", "27k", "R3", "napis 2702"),
             R("RC0805FR-073K", "3k", "R4", "napis 3001"),
             R("RC0805FR-07220R", "220 Ω", "R9", "napis 2200"),
             R("RC0805FR-0739K", "39k", "R17", "napis 3902"),
             R("RC0805FR-0747R", "47 Ω", "R25", "napis 47R0"),
         ]),
    dict(title="Kondenzatorji 0805 in feritna perla",
         hint="Keramični kondenzatorji nimajo napisa: odpri samo eno vrečko naenkrat in jo takoj zapri. "
              "C9, C10, C25 in C17/C18 so C0G v TIA in filtrih; zamenjava z X7R pokvari meritev.",
         rows=[
             R("CL21B104KBCNNNC", "100 nF", "C7 C8 C11 C14 C16 C19 C22 C23 C24", "X7R"),
             R("CL21B105KAFNNNE", "1 µF", "C3 C4 C6 C15", "X7R"),
             R("CL21B225KAFNNNE", "2,2 µF", "C12", "X7R"),
             R("CL21A106KAYNNNE", "10 µF", "C26", "X5R, 0805"),
             R("C0805C150J5GAC", "15 pF", "C9", "C0G – TIA"),
             R("CL21C470JBANNNC", "47 pF", "C10", "C0G – TIA"),
             R("C0805C102J5GAC", "1 nF", "C17 C18 C20", "C0G"),
             R("CL21C221JBANNNC", "220 pF", "C25", "C0G"),
             R("BLM21PG221SN1D", "FB1", "FB1", "feritna perla 220 Ω"),
         ]),
    dict(title="Kondenzatorja 1206",
         hint="",
         rows=[R("CL31B106KAHNNNE", "10 µF", "C2 C27", "X7R, 1206")]),
    dict(title="Tranzistorji in čipi SOT-23",
         hint="Najprej zaspajkaj en sam pin, preveri, da vse nožice ležijo na padih, nato ostale. "
              "Na karti obroč označi pin 1. SOT-23 iz različnih vrečk so si zelo podobni: ena vrečka naenkrat.",
         rows=[
             R("2N7002-7-F", "2N7002", "Q1 Q4 Q5", "N-MOSFET, SOT-23"),
             R("SI2300DS-T1-GE3", "SI2300", "Q2", "N-MOSFET, SOT-23"),
             R("LM4040D30IDBZR", "LM4040 3,0 V", "U6", "referenca, SOT-23"),
             R("LP5907MFX-3.3/NOPB", "LP5907 3,3 V", "U1", "LDO, SOT-23-5"),
             R("OPA365AIDBVR", "OPA365", "U2 U3 U4 U8", "op. ojačevalnik, SOT-23-5"),
             R("MCP6001T-I/OT", "MCP6001", "U5", "op. ojačevalnik, SOT-23-5"),
             R("TMUX1101DBVR", "TMUX1101", "U9", "analogno stikalo, SOT-23-5"),
         ]),
    dict(title="Diode",
         hint="Črta na ohišju diode je katoda K. Na karti je pri katodi obroč in črta, tako kot na diodi; "
              "na sitotisku je to stran, kjer je okvir zaprt s prečno črto. Ko plošča leži kot na karti, "
              "so katode levo (D1, D4) ali zgoraj (D2, D5). Če črte ne vidiš, izmeri z multimetrom "
              "v načinu za diode: ko kaže ~0,2–0,7 V, je rdeča sonda na anodi, črna na katodi.",
         rows=[
             R("SMAJ5.0A-13-F", "SMAJ5.0A", "D1", "TVS 5 V, SMA"),
             R("SS14-TSC", "SS14", "D2 D4", "Schottky, SMA"),
             R("1N5819HW-7-F", "1N5819HW", "D5", "Schottky, SOD-123"),
         ]),
    dict(title="Močnostni deli",
         hint="Q3 in upori 2512 ležijo na velikih bakrenih ploskvah, ki odvajajo toploto: široka konica, ~380 °C, "
              "ali ploščo prej segrej z vročim zrakom. R11, R16 in R23 so vsi 2512, zato preveri napis.",
         rows=[
             R("MF-MSMF200-2", "PTC 2 A", "F1", "varovalka, 1812"),
             R("RC2512FK-071RL", "1 Ω", "R23", "2512, napis 1R00"),
             R("ERJ1TRQFR47U", "0,47 Ω", "R16", "2512, napis R47"),
             R("PWR2512-3R3-1%", "3,3 Ω", "R11", "2512, napis 3R30"),
             R("IRLR024NTRPBF", "IRLR024N", "Q3", "N-MOSFET, D-PAK"),
         ]),
    dict(title="Konektorja JST SH",
         hint="Raster 1,0 mm. Dodaj fluks, najprej zaspajkaj oba pritrdilna pada ob strani, nato štiri pine. "
              "Mostiček odstrani s fluksom in pletenico.",
         rows=[R("BM04B-SRSS-TB", "JST SH 4-pin", "J7 J9", "Qwiic")]),
    dict(title="Pregled in čiščenje",
         hint="Preden gredo na ploščo THT deli in tipka.",
         rows=[
             R("", "Mostički", "J7 J9 U1 U2 U3 U4 U5 U8 U9", "z lupo", kind="info"),
             R("", "Fluks okoli TIA", "U2 R3 C9 R4 C10 U9", "IPA ali ultrazvok",
               "Ostanki fluksa tu puščajo pri nA tokovih. Ultrazvok le zdaj, ko tipke še ni na plošči.", kind="info"),
         ]),
    dict(title="Tipka in THT",
         hint="THT spajkaš s spodnje strani, zato preklopi karto na Spodaj. "
              "Pini na masi in +5V so na ravninah: večja konica, ~350–380 °C.",
         rows=[
             R("PTS645SM43SMTR92", "Tipka 6×6", "SW1", "SMD, zgoraj", "Po čiščenju: tipka ne prenese IPA in ultrazvoka. Grej na kratko."),
             R("– (žica Ø0,8–1 mm)", "Testne zanke", "TP1 TP2 TP3 TP4 TP5", "", "Odrezane nožice uporov so dovolj."),
             R("B2B-XH-A", "JST XH 2-pin", "J4 J5 J6 J8", "", "Zaklep obrni tako kot na sitotisku."),
             R("B4B-XH-A", "JST XH 4-pin", "J10", ""),
             R("3296W-1-502LF", "Trimer 5k", "RV1", ""),
             R("EEUFR1C221", "220 µF 16 V", "C13", "elektrolit", "Plus na oznako + na sitotisku (na karti obroč)."),
             R("NXA25VB100M2.5TP", "100 µF 25 V", "C21", "elektrolit", "Plus na oznako + na sitotisku (na karti obroč)."),
             R("UPW1E471MPD", "470 µF 25 V", "C1", "elektrolit", "Plus na oznako + na sitotisku (na karti obroč)."),
             R("254-846", "WAGO 254", "J1", "2 modula", "Modula najprej spni skupaj. Končna ploščica 254-400 po želji kasneje.", kos=2),
             R("ZL262-10SG", "Letvici ESP32", "U10", "1×10 → prereži na 1×9",
               "Odrezani konec proti USB-C (pin 1, na karti obroč). Spajkaj z modulom vtaknjenim v letvici, da sta vrsti vzporedni.", kos=2),
         ]),
    dict(title="Prvi vklop",
         hint="Še brez Pica in ESP32: R19 drži belo LED ugasnjeno, IR je izklopljen. Polariteto preveri, "
              "nato 5 V iz laboratorijskega napajalnika z omejitvijo ~0,5 A. "
              "Tok naj bo 20–30 mA (štirje OPA365 po ~5 mA); če skoči na omejitev, takoj izklopi.",
         rows=[
             R("", "5 V v J1", "J1", "napajanje", "Plus in maso preveri na sitotisku.", kind="info"),
             R("", "+5V", "C2", "izmeri na C2", "Pričakuj ~5 V.", kind="info"),
             R("", "+3.3VA", "U1", "izhod U1, pin 5", "Pričakuj 3,3 V.", kind="info"),
         ]),
    dict(title="Pico, ESP32 in BPW21",
         hint="Po Picu izmeri ADC_VREF (~3,0 V) in preveri, da je Picov AGND (pin 33) povezan z GND. "
              "Ostale preverbe so v NAROCILO_JLCPCB.md, razdelek 4. Nazadnje še enkrat očisti z IPA okoli D3 in U2.",
         rows=[
             R("– (že imaš)", "Raspberry Pi Pico", "A1", "moški letvici 2× 1×20",
               "Letvice vtakni v ploščo, Pico nanje, nato spajkaj obe strani. Pico H ima letvice že nameščene."),
             R("– (že imaš)", "ESP32-S3-Zero", "U10", "samo vtakni", "Moški letvici 1×9, razen pri različici -M.", again=True),
             R("BPW21-O", "BPW21", "D3", "fotodioda",
               "Jeziček na ohišju je anoda, ne katoda (sitotisk ga kaže na napačni strani). Katodo vstavi v pad K (na karti obroč), "
               "jeziček bo nasproti oznake K. Preveri z multimetrom: dioda prevaja, ko je + na anodi. "
               "Nožici upogni 4,7–5,1 mm od prirobnice; lego preveri s sprednjo školjko."),
         ]),
    dict(title="Izven plošče",
         hint="Ti deli gredo na kable; karta pokaže konektor, na katerega pridejo.",
         rows=[
             R("LCM-100-SYNC", "Kabel XHP-2, 1 m", "J4 J5 J6 J8", "prereži na pol", kos=2, kind="off"),
             R("NTCLE100E3103JB0", "NTC 10k", "J4", "temperatura", kind="off"),
             R("TSAL6100", "IR LED 940 nm", "J5", "2 zaporedno", kos=2,
               note="Zaporedno: + na J5 → dolga nožica (anoda) prve LED; njena kratka nožica (katoda, ploščat rob ohišja) "
                    "→ dolga nožica druge; kratka nožica druge → − na J5. Katera žica je +, preveri z multimetrom "
                    "(kabel vtaknjen v J5, plošča brez napajanja). Spajkaj vsaj 2 mm od ohišja, največ 5 s.",
               kind="off"),
             R("PB2H-5MVE-HWFCR9A", "Bela LED", "J6", "3535 na zvezdi 20 mm za XP-E", kos="1 (+1)",
               note="Ne s spajkalnikom (datasheet): pasta na vse tri blazinice, zvezdo segrej od spodaj. "
                    "Zareza na sredinski blazinici LED je na strani katode, ta gre na − zvezde. Ne pritiskaj na lečo.",
               kind="off"),
             R("RC0805FR-07100R", "100 Ω", "J6", "vzporedno z belo LED",
               "Na LED ploščici, do takrat kar čez J6. Bela LED zato ostane povsem ugasnjena.", kind="off"),
         ]),
]


# --------------------------------------------------------------------------------------------
def tables(path):
    header = None
    for line in io.open(path, encoding="utf-8"):
        line = line.rstrip("\n")
        if not line.startswith("|"):
            header = None
            continue
        cells = [c.strip() for c in line.strip("|").split("|")]
        if header is None:
            header = cells
            continue
        if set("".join(cells)) <= set("-: "):
            continue
        yield dict(zip(header, cells))


def check_against_bom():
    bom = {}
    for row in csv.DictReader(io.open(os.path.join(ROOT, "fab", "ADF_tester_BOM.csv"), encoding="utf-8")):
        for r in row["Oznake"].split(","):
            bom[r.strip()] = row["Vrednost"]
    tme = {}
    for row in tables(os.path.join(ROOT, "fab", "NAROCILO_TME.md")):
        if "Oznake" in row and "Simbol TME" in row:
            cell = re.sub(r"\([^)]*\)", "", row["Oznake"])
            for r in re.findall(r"\b[A-Z]{1,2}\d{1,2}\b", cell):
                tme.setdefault(r, set()).add(row["Simbol TME"].strip("`"))
    seen, problems = {}, []
    for st in STEPS:
        for row in st["rows"]:
            if row["kind"] != "part" or row["again"]:
                continue
            for r in row["refs"]:
                seen[r] = seen.get(r, 0) + 1
                if r in tme and row["sym"] not in tme[r]:
                    problems.append("%s: %s here, %s in NAROCILO_TME" % (r, row["sym"], tme[r]))
    for r in sorted(set(bom) | set(seen)):
        if seen.get(r, 0) != 1 or r not in bom:
            problems.append("%s: in BOM %s, in part rows %d times" % (r, r in bom, seen.get(r, 0)))
    if problems:
        raise SystemExit("STEPS do not match the BOM:\n  " + "\n  ".join(problems))
    print("check: %d BOM refs, each in one part row, TME symbols match" % len(bom))


# --------------------------------------------------------------------------------------------
NUM = re.compile(r"-?\d+(?:\.\d+)?")


def f2(v):
    s = ("%.2f" % v).rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


def compact(d):
    return NUM.sub(lambda m: f2(float(m.group())), " ".join(d.split()))


def silk_svg(path, cls):
    """kicad-cli SVG layer -> a few merged <path> elements, coloured by CSS."""
    root = ET.parse(path).getroot()
    strokes, fills = {}, []

    def style(e, inh):
        st = dict(inh)
        for part in e.attrib.get("style", "").split(";"):
            if ":" in part:
                k, v = part.split(":", 1)
                st[k.strip()] = v.strip()
        return st

    def walk(e, inh, transformed):
        tag = e.tag.split("}")[-1]
        if tag in ("text", "desc", "title"):
            return
        st = style(e, inh)
        transformed = transformed or "transform" in e.attrib and e.attrib["transform"] not in ("translate(0 0) scale(1 1)",)
        d = None
        if tag == "path":
            d = compact(e.attrib["d"])
        elif tag == "circle":
            cx, cy, r = (float(e.attrib[k]) for k in ("cx", "cy", "r"))
            d = "M%s %sa%s %s 0 1 0 %s 0a%s %s 0 1 0 %s 0Z" % (
                f2(cx - r), f2(cy), f2(r), f2(r), f2(2 * r), f2(r), f2(r), f2(-2 * r))
        elif tag not in ("svg", "g"):
            raise SystemExit("silk: unexpected <%s> in %s" % (tag, path))
        if d is not None:
            if transformed:
                raise SystemExit("silk: transformed geometry in %s" % path)
            if st.get("fill", "none") != "none":
                fills.append(d)
            elif st.get("stroke", "none") != "none":
                strokes.setdefault(f2(float(st.get("stroke-width", "0.1"))), []).append(d)
        for c in e:
            walk(c, st, transformed)

    walk(root, {}, False)
    out = ['<g class="%s">' % cls]
    for w, ds in sorted(strokes.items()):
        out.append('<path class="sk" stroke-width="%s" d="%s"/>' % (w, "".join(ds)))
    for d in fills:
        out.append('<path class="sf" d="%s"/>' % d)
    out.append("</g>")
    return "".join(out)


def export_silk():
    tmp = tempfile.mkdtemp(prefix="karta_")
    r = subprocess.run([K, "pcb", "export", "svg", "--layers", "F.Silkscreen,B.Silkscreen", "--mode-multi",
                        "--exclude-drawing-sheet", "--page-size-mode", "0", "--black-and-white",
                        "--drill-shape-opt", "0", "-o", tmp + os.sep, PCB], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("kicad-cli failed:\n" + r.stdout + r.stderr)
    f = os.path.join(tmp, "ADF_tester-F_Silkscreen.svg")
    b = os.path.join(tmp, "ADF_tester-B_Silkscreen.svg")
    return silk_svg(f, "silkF") + silk_svg(b, "silkB")


# --------------------------------------------------------------------------------------------
mm = pcbnew.ToMM
SHAPES = {pcbnew.PAD_SHAPE_RECT: "rect", pcbnew.PAD_SHAPE_ROUNDRECT: "roundrect",
          pcbnew.PAD_SHAPE_CIRCLE: "circle", pcbnew.PAD_SHAPE_OVAL: "oval"}


def box_of(bb):
    return [mm(bb.GetLeft()), mm(bb.GetTop()), mm(bb.GetRight()), mm(bb.GetBottom())]


def union(a, b):
    return b if a is None else [min(a[0], b[0]), min(a[1], b[1]), max(a[2], b[2]), max(a[3], b[3])]


def pad_svg(p, lay):
    x, y = mm(p.GetPosition().x), mm(p.GetPosition().y)
    sz = p.GetSize(lay)
    w, h = mm(sz.x), mm(sz.y)
    a = p.GetOrientation().AsDegrees() % 360
    shape = SHAPES.get(p.GetShape(lay), "poly")
    rot = ' transform="rotate(%s %s %s)"' % (f2(-a), f2(x), f2(y)) if abs(a) > 0.01 else ""
    if shape == "circle":
        s = '<circle class="p" cx="%s" cy="%s" r="%s"/>' % (f2(x), f2(y), f2(w / 2))
    elif shape in ("rect", "roundrect", "oval"):
        rx = min(w, h) / 2 if shape == "oval" else (p.GetRoundRectRadiusRatio(lay) * min(w, h) if shape == "roundrect" else 0)
        s = '<rect class="p" x="%s" y="%s" width="%s" height="%s"%s%s/>' % (
            f2(x - w / 2), f2(y - h / 2), f2(w), f2(h), ' rx="%s"' % f2(rx) if rx else "", rot)
    else:
        ps = p.GetEffectivePolygon(lay, pcbnew.ERROR_INSIDE)
        d = ""
        for i in range(ps.OutlineCount()):
            ol = ps.Outline(i)
            d += "M" + "L".join("%s %s" % (f2(mm(ol.CPoint(j).x)), f2(mm(ol.CPoint(j).y))) for j in range(ol.PointCount())) + "Z"
        s = '<path class="p" d="%s"/>' % d
    if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH:
        dr = p.GetDrillSize()
        s += '<circle class="drill" cx="%s" cy="%s" r="%s"/>' % (f2(x), f2(y), f2(min(mm(dr.x), mm(dr.y)) / 2))
    return s


def pin_mark(ref, pads):
    """Pad to mark with a dot: cathode of diodes, + of electrolytics, pin 1 of chips and connectors."""
    def find(pred):
        """[x, y, ring radius, 1 if through-hole] of the first matching pad."""
        for p in pads:
            if pred(p):
                lay = pcbnew.F_Cu if p.IsOnLayer(pcbnew.F_Cu) else pcbnew.B_Cu
                sz = p.GetSize(lay)
                ring = round(max(mm(sz.x), mm(sz.y)) / 2 + 0.3, 2)
                return [round(mm(p.GetPosition().x), 2), round(mm(p.GetPosition().y), 2), ring,
                        1 if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH else 0]
    def mark(at, label):  # -> [x, y, label, ring radius, through-hole]
        return at[:2] + [label] + at[2:] if at else None
    if ref.startswith("D"):
        return mark(find(lambda p: p.GetPinFunction().startswith("K")), "K")
    if ref in ("C1", "C13", "C21"):
        return mark(find(lambda p: p.GetNumber() == "1"), "+")
    if re.match(r"(U|Q|J|A|RV)\d", ref):
        return mark(find(lambda p: p.GetNumber() == "1"), "1")
    return None


def cathode_band(ref, pads):
    """Stripe across an SMD diode body near the cathode, like the band printed on the part.

    Returns [x1, y1, x2, y2, width] in mm, or None for anything that is not a two-pad SMD diode."""
    if not ref.startswith("D") or len(pads) != 2 or any(p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH for p in pads):
        return None
    k = [p for p in pads if p.GetPinFunction().startswith("K")]
    a = [p for p in pads if p.GetPinFunction().startswith("A")]
    if len(k) != 1 or len(a) != 1:
        return None
    kx, ky = mm(k[0].GetPosition().x), mm(k[0].GetPosition().y)
    ax, ay = mm(a[0].GetPosition().x), mm(a[0].GetPosition().y)
    dx, dy = ax - kx, ay - ky
    d = math.hypot(dx, dy)
    ux, uy = dx / d, dy / d                      # cathode -> anode
    bb = k[0].GetBoundingBox()                   # already rotated with the footprint
    bw, bh = mm(bb.GetWidth()), mm(bb.GetHeight())
    pad_along, pad_across = (bw, bh) if abs(ux) >= abs(uy) else (bh, bw)
    gap = d - pad_along                          # copper-free gap between the pads
    width = round(min(0.6, max(0.35, gap * 0.4)), 2)
    off = pad_along / 2 + width / 2 + 0.08       # just past the inner edge of the cathode pad
    cx, cy = kx + ux * off, ky + uy * off
    half = pad_across / 2 + 0.3
    return [round(v, 2) for v in (cx - uy * half, cy + ux * half, cx + uy * half, cy - ux * half)] + [width]


def board_data(used_refs):
    b = pcbnew.LoadBoard(PCB)
    ps = pcbnew.SHAPE_POLY_SET()
    b.GetBoardPolygonOutlines(ps, True)
    outline = ""
    for i in range(ps.OutlineCount()):
        chains = [ps.Outline(i)] + [ps.Hole(i, h) for h in range(ps.HoleCount(i))]
        for ch in chains:
            outline += "M" + "L".join("%s %s" % (f2(mm(ch.CPoint(j).x)), f2(mm(ch.CPoint(j).y))) for j in range(ch.PointCount())) + "Z"
    bb = box_of(b.GetBoardEdgesBoundingBox())

    groups, holes, parts = [], [], {}
    for fp in b.GetFootprints():
        ref = fp.GetReference()
        pads = [p for p in fp.Pads() if p.IsOnLayer(pcbnew.F_Cu) or p.IsOnLayer(pcbnew.B_Cu)
                or p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH]
        if not pads:
            continue
        if all(p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH for p in pads):
            for p in pads:
                holes.append('<circle class="npth" cx="%s" cy="%s" r="%s"/>' % (
                    f2(mm(p.GetPosition().x)), f2(mm(p.GetPosition().y)), f2(mm(p.GetDrillSize().x) / 2)))
            continue
        side = "B" if fp.GetLayer() == pcbnew.B_Cu else "F"
        tht = bool(fp.GetAttributes() & pcbnew.FP_THROUGH_HOLE)
        cy = None
        for it in fp.GraphicalItems():
            if it.GetLayer() in (pcbnew.F_CrtYd, pcbnew.B_CrtYd):
                cy = union(cy, box_of(it.GetBoundingBox()))
        pb = None
        for p in pads:
            pb = union(pb, box_of(p.GetBoundingBox()))
        box = cy or pb
        cls = "fp tht" if tht else "fp s" + side
        body = '<rect class="body" x="%s" y="%s" width="%s" height="%s" rx="0.3"/>' % (
            f2(box[0] + 0.25), f2(box[1] + 0.25), f2(box[2] - box[0] - 0.5), f2(box[3] - box[1] - 0.5))
        lay = pcbnew.B_Cu if side == "B" and not tht else pcbnew.F_Cu
        groups.append((ref, '<g class="%s" data-ref="%s">%s%s</g>' % (
            cls, ref, body, "".join(pad_svg(p, lay if p.IsOnLayer(lay) else pcbnew.B_Cu) for p in pads))))
        if ref in used_refs:
            parts[ref] = dict(s=side, t=1 if tht else 0, b=[round(v, 2) for v in box], pin=pin_mark(ref, pads))
            band = cathode_band(ref, pads)
            if band:
                parts[ref]["k"] = band
    missing = sorted(set(used_refs) - set(parts))
    if missing:
        raise SystemExit("refs not on the PCB: %s" % missing)
    groups.sort(key=lambda g: g[0])
    hits = sorted(parts.items(), key=lambda kv: -(kv[1]["b"][2] - kv[1]["b"][0]) * (kv[1]["b"][3] - kv[1]["b"][1]))
    hit = "".join('<rect class="hit" data-ref="%s" x="%s" y="%s" width="%s" height="%s"/>' % (
        ref, f2(p["b"][0] - 0.5), f2(p["b"][1] - 0.5), f2(p["b"][2] - p["b"][0] + 1), f2(p["b"][3] - p["b"][1] + 1))
        for ref, p in hits)
    return dict(board=[round(v, 2) for v in bb], outline=outline, pads="".join(g for _, g in groups),
                holes="".join(holes), hit=hit, parts=parts)


# --------------------------------------------------------------------------------------------
MD_HEAD = """# Sestava po vrečkah – ročno spajkanje s simboli TME

Seznam za mizo: en korak = ena skupina delov, ena vrstica v tabeli = ena vrečka TME.
Simboli so iz [`NAROCILO_TME.md`](NAROCILO_TME.md), oznake iz `ADF_tester_BOM.csv`.

Kje je kateri del, pokaže interaktivna karta [`SESTAVA_karta.html`](SESTAVA_karta.html) (odpri v brskalniku):
klikni vrečko in na plošči zasvetijo mesta, klikni del in pokaže, kaj gre tja; pin 1, katodo in plus označi z obročem.
Oznake so tudi na sitotisku ob delih ter v `ADF_tester_sestava_zgoraj.pdf` in `ADF_tester_sestava_spodaj.pdf`.

> Ta seznam in karta sta generirana iz [`make_sestava_karta.py`](make_sestava_karta.py) (seznam `STEPS`).
> Spremembe vnesi tam in zaženi `"C:/Program Files/KiCad/10.0/bin/python.exe" fab/make_sestava_karta.py`.

**Vrstni red na kratko:** SMD deli od nizkih proti visokim (upori, kondenzatorji, SOT-23, diode, močnostni deli,
JST SH), nato pregled in čiščenje, nato tipka in THT deli, prvi vklop brez Pica in ESP32, na koncu Pico, ESP32 in BPW21.

Pravila za vse korake:
- **Odpri samo eno vrečko naenkrat**, zaspajkaj vse njene dele in jo zapri. Keramični kondenzatorji 0805 nimajo napisa,
  SOT-23 iz različnih vrečk so si zelo podobni: pomešanih ne ločiš več.
- Oznake iz stolpca *Oznake* si napiši na vrečke, preden začneš.
- SMD del: en pad pocini, del s pinceto potisni v stopljen cin, nato zaspajkaj še drugo stran (pri čipih ostale pine).
"""


def write_md(steps):
    def cell(t):
        return str(t).replace("|", "\\|")

    out = [MD_HEAD]
    for st in steps:
        out += ["## %d. %s" % (st["n"], st["title"]), ""]
        if st["hint"]:
            out += [st["hint"], ""]
        rows = st["rows"]
        if all(r["kind"] == "info" for r in rows):
            for r in rows:
                line = "- ☐ **%s**" % r["val"] + (" (%s)" % r["desc"] if r["desc"] else "") + ": " + ", ".join(r["refs"])
                out.append(line + (". " + r["note"] if r["note"] else ""))
            out.append("")
            continue
        off = all(r["kind"] == "off" for r in rows)
        notes = any(r["note"] for r in rows)
        head = ["✓", "Simbol TME", "Del", "Opis", "Kam" if off else "Oznake", "Kos"] + (["Pazi"] if notes else [])
        out += ["| " + " | ".join(head) + " |", "|" + "---|" * len(head)]
        for r in rows:
            sym = "`%s`" % r["sym"] if r["sym"] and not r["sym"].startswith("–") else (r["sym"] or "–")
            cells = ["☐", sym, r["val"], r["desc"], ", ".join(r["refs"]), r["kos"]] + ([r["note"]] if notes else [])
            out.append("| " + " | ".join(cell(c) for c in cells) + " |")
        out.append("")
    io.open(OUT_MD, "w", encoding="utf-8", newline="\n").write("\n".join(out))
    print("wrote", os.path.relpath(OUT_MD, ROOT))


def build():
    check_against_bom()
    steps, used = [], set()
    for i, st in enumerate(STEPS, 1):
        rows = []
        for j, r in enumerate(st["rows"], 1):
            rows.append(dict(r, id="%d-%d" % (i, j)))
            used.update(r["refs"])
        steps.append(dict(n=i, title=st["title"], hint=st["hint"], rows=rows))
    write_md(steps)
    bd = board_data(used)
    silk = export_silk()
    x0, y0, x1, y1 = bd["board"]
    data = json.dumps(dict(board=bd["board"], parts=bd["parts"], steps=steps), ensure_ascii=False, separators=(",", ":"))
    svg = ('<svg id="map" class="top" viewBox="%s %s %s %s" preserveAspectRatio="xMidYMid meet" '
           'role="img" aria-label="Karta plošče ADF tester" xmlns="http://www.w3.org/2000/svg">'
           '<g id="flip"><path class="board" d="%s"/>%s<g id="hlU"></g><g id="pads">%s</g><g>%s</g>'
           '<g id="hlO"></g><g id="hit">%s</g></g><g id="labs"></g></svg>') % (
        f2(x0 - 4), f2(y0 - 5), f2(x1 - x0 + 8), f2(y1 - y0 + 9),
        bd["outline"], silk, bd["pads"], bd["holes"], bd["hit"])
    tpl = io.open(os.path.join(ROOT, "fab", "sestava_karta.tpl.html"), encoding="utf-8").read()
    page = tpl.replace("<!--SVG-->", svg).replace("/*DATA*/", data.replace("</", "<\\/"))
    full = ('<!doctype html>\n<html lang="sl">\n<head>\n<meta charset="utf-8">\n'
            '<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">\n'
            '</head>\n<body>\n' + page + '\n</body>\n</html>\n')
    io.open(OUT, "w", encoding="utf-8", newline="\n").write(full)
    print("wrote %s (%d kB)" % (os.path.relpath(OUT, ROOT), len(full.encode("utf-8")) // 1024))
    if "--fragment" in sys.argv:
        frag = sys.argv[sys.argv.index("--fragment") + 1]
        io.open(frag, "w", encoding="utf-8", newline="\n").write(page)
        print("wrote fragment", frag)


if __name__ == "__main__":
    build()
