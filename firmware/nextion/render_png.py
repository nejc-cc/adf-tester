"""Render the Nextion background pictures from the design sources.

usage:  python render_png.py            (needs Pillow + numpy; KiCad's python has both)

design/*.dc.html (Main, Settings, Numpad, Wifi, History, Mask, Profiles, Keyboard) are the Claude Design components
(canvas "ADF tester Nextion UI"); each takes a `variant` prop: normal / pressed / preview.
Every picture is rendered by headless Edge (or Chrome) at exactly 480 x 320, grayscale
antialiasing, then truncated to RGB565 (R, B & 0xF8, G & 0xFC) so the PNG shows what the
display shows. The checks at the end guard what the Nextion pages rely on.
"""
import os, re, subprocess, sys, tempfile, time
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
DESIGN, IMG = os.path.join(HERE, "design"), os.path.join(HERE, "img")
W, H = 480, 320

# picture id -> (name, source, variant)
PICTURES = [("main_0", "Main", "normal"), ("main_1", "Main", "pressed"),
            ("settings_0", "Settings", "normal"), ("settings_1", "Settings", "pressed"),
            ("numpad_0", "Numpad", "normal"), ("numpad_1", "Numpad", "pressed"),
            ("wifi_0", "Wifi", "normal"), ("wifi_1", "Wifi", "pressed"),
            ("history_0", "History", "normal"), ("history_1", "History", "pressed"),
            ("mask_0", "Mask", "normal"), ("mask_1", "Mask", "pressed"),  # picture ids 17, 18 (after the icons)
            ("profiles_0", "Profiles", "normal"), ("profiles_1", "Profiles", "pressed"),  # 19, 20
            ("keyboard_0", "Keyboard", "normal"), ("keyboard_1", "Keyboard", "pressed")]  # 21, 22

# small pictures (id 10-16) cut out of design/Icons.dc.html: name -> (x, y, w, h)
ICONS = [("ic_wifi", (8, 8, 20, 20)), ("ic_ap", (36, 8, 20, 20)), ("ic_wifioff", (64, 8, 20, 20)),
         ("ic_pico", (92, 8, 20, 20)), ("ic_picooff", (120, 8, 20, 20)),
         ("ic_ok", (156, 8, 26, 26)), ("ic_fail", (190, 8, 26, 26))]

# component rectangles (x, y, w, h) from komponente.md
BUTTONS = {
    "Main": [(312, 6, 104, 56), (424, 6, 48, 56), (312, 68, 48, 46), (368, 68, 48, 46), (424, 68, 48, 46)],
    "Settings": [(148, 176, 84, 44), (244, 270, 228, 44), (8, 270, 228, 44), (8, 4, 56, 44), (344, 4, 128, 44)],
    "Mask": [(8, 4, 56, 44), (8, 60, 56, 72), (416, 60, 56, 72), (296, 146, 48, 44), (420, 146, 48, 44),
             (296, 204, 48, 44), (420, 204, 48, 44), (8, 270, 228, 44)],
    "History": [(8, 4, 56, 44)],
    "Profiles": [(8, 4, 56, 44), (352, 4, 56, 44), (416, 4, 56, 44)] + [(8, 57 + 43 * i, 464, 40) for i in range(6)],
    "Numpad": [(x, y, 72, 70) for y in (8, 86, 164, 242) for x in (240, 320, 400)]
              + [(8, 164, 216, 70), (8, 242, 216, 70)],
    "Wifi": [(8, 4, 56, 44), (384, 270, 84, 44)],
    # keyboard: cancel, OK, 4 rows of 10 keys (x 6 + 47 i, y 102 + 44 r), space, backspace, clear
    "Keyboard": [(8, 4, 56, 44), (408, 4, 64, 44)] + [(6 + 47 * c, 102 + 44 * r, 44, 40) for r in range(4) for c in range(10)]
                + [(6, 278, 279, 40), (288, 278, 91, 40), (382, 278, 91, 40)],
}
FIELDS = {  # rectangles that must be one flat colour (the component's bco)
    "Main": [((8, 4, 292, 115), (16, 20, 24))],
    "Settings": [((148, 68, 76, 32), (32, 40, 48)), ((384, 68, 76, 32), (32, 40, 48)),
                 ((148, 126, 76, 32), (32, 40, 48)), ((384, 126, 76, 32), (32, 40, 48)),
                 ((384, 182, 76, 32), (32, 40, 48)), ((42, 229, 400, 34), (24, 32, 40))],
    "History": [((16, 58 + 52 * i + dy, 420, h), (24, 32, 40)) for i in range(5) for dy, h in ((6, 16), (22, 20))],
    "Numpad": [((8, 8, 216, 20), (16, 20, 24)), ((8, 30, 216, 16), (16, 20, 24)), ((16, 56, 200, 96), (32, 40, 48))],
    "Profiles": [((240, 16, 104, 20), (16, 20, 24)), ((72, 4, 164, 44), (16, 20, 24))],
    "Keyboard": [((72, 4, 328, 44), (16, 20, 24)), ((16, 58, 448, 34), (32, 40, 48))],
    "Mask": [((80, 78, 296, 20), (24, 32, 40)), ((80, 100, 296, 28), (24, 32, 40)),
             ((354, 152, 60, 32), (32, 40, 48)), ((354, 210, 60, 32), (32, 40, 48))],
    "Wifi": [((16, y, 200, 18), (24, 32, 40)) for y in (82, 132, 182, 232)]
            + [((232, 216, 240, 50), (16, 20, 24)),
               ((238, 64, 104, 104), (240, 244, 248)), ((362, 64, 104, 104), (240, 244, 248))],
}

PAGE = """<!doctype html><html><head><meta charset="utf-8">{head}
<style>html,body{{margin:0;background:#000;overflow:hidden}}</style></head><body>
<template id="t">{markup}</template>
<script>
class DCLogic {{ constructor(props) {{ this.props = props; this.state = {{}}; }} setState() {{}} forceUpdate() {{}} }}
{logic}
const vals = new Component({{ variant: {variant!r} }}).renderVals();
const look = k => k === 'true' ? true : k === 'false' ? false
  : k.split('.').reduce((o, p) => (o == null ? undefined : o[p]), vals);
document.body.innerHTML = document.getElementById('t').innerHTML
  .replace(/\\{{\\{{\\s*([\\w.$]+)\\s*\\}}\\}}/g, (_, k) => String(look(k)));
document.querySelectorAll('sc-if').forEach(e => {{ if (e.getAttribute('value') !== 'true') e.remove(); }});
// marker right of the picture: green when the Inter web font loaded, red when it did not
document.fonts.ready.then(() => {{
  const ok = [...document.fonts].some(f => f.family.replace(/"/g, '') === 'Inter' && f.status === 'loaded');
  const m = document.createElement('div');
  m.style.cssText = 'position:fixed;left:540px;top:0;width:100px;height:100px;background:' + (ok ? '#00ff00' : '#ff0000');
  document.body.appendChild(m);
}});
</script></body></html>"""


def browser():
    for p in (r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
              r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
              r"C:\Program Files\Google\Chrome\Application\chrome.exe"):
        if os.path.exists(p):
            return p
    sys.exit("no Edge or Chrome found")


def page_for(source, variant):
    src = open(os.path.join(DESIGN, source + ".dc.html"), encoding="utf-8").read()
    helmet = re.search(r"<helmet>(.*?)</helmet>", src, re.S).group(1)
    head = "\n".join(re.findall(r"<link [^>]*>", helmet))
    markup = re.search(r"</helmet>(.*?)</x-dc>", src, re.S).group(1)
    logic = re.search(r"<script type=\"text/x-dc\"[^>]*>(.*?)</script>", src, re.S).group(1)
    return PAGE.format(head=head, markup=markup, logic=logic, variant=variant)


def render(exe, html, png, tmp, need_font=True):
    path = os.path.join(tmp, os.path.basename(png) + ".html")
    open(path, "w", encoding="utf-8").write(html)
    url = "file:///" + path.replace("\\", "/")
    # --no-sandbox: Edge's renderer sandbox does not start under a restricted parent process
    common = [exe, "--headless=new", "--no-sandbox", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
              "--disable-lcd-text", "--window-size=640,480", "--virtual-time-budget=15000",
              "--user-data-dir=" + os.path.join(tmp, "profile")]
    shot = os.path.join(tmp, "shot.png")
    if os.path.exists(shot):
        os.remove(shot)
    subprocess.run(common + ["--screenshot=" + shot, url], capture_output=True, timeout=120)
    for _ in range(120):  # msedge.exe can return before its headless child has written the file
        if os.path.exists(shot) and os.path.getsize(shot) > 0:
            time.sleep(0.5)
            break
        time.sleep(0.5)
    else:
        sys.exit("%s: the browser made no screenshot" % png)
    full = Image.open(shot).convert("RGB")
    marker = full.getpixel((590, 50))
    if need_font and marker != (0, 255, 0):
        sys.exit("%s: the Inter web font did not load (marker %s; internet needed for fonts.googleapis.com)" % (png, marker))
    im = np.asarray(full.crop((0, 0, W, H))).copy()
    im[..., 0] &= 0xF8
    im[..., 1] &= 0xFC
    im[..., 2] &= 0xF8
    Image.fromarray(im, "RGB").save(png, optimize=True)
    return im


def outside(diff, rects):
    mask = diff.copy()
    for x, y, w, h in rects:
        mask[y:y + h, x:x + w] = False
    return int(mask.sum())


def main():
    exe = browser()
    os.makedirs(IMG, exist_ok=True)
    pics = {}
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:  # Edge may still hold its profile
        for name, source, variant in PICTURES:
            pics[name] = render(exe, page_for(source, variant), os.path.join(IMG, name + ".png"), tmp)
            print("img/%s.png" % name)
        sheet = render(exe, page_for("Icons", "normal"), os.path.join(tmp, "icons.png"), tmp, need_font=False)
        for name, (x, y, w, h) in ICONS:
            Image.fromarray(sheet[y:y + h, x:x + w].copy(), "RGB").save(os.path.join(IMG, name + ".png"), optimize=True)
            print("img/%s.png" % name)
    bad = 0
    for source in ("Main", "Settings", "Numpad", "Wifi", "History", "Mask", "Profiles", "Keyboard"):
        a, b = source.lower() + "_0", source.lower() + "_1"
        diff = (pics[a] != pics[b]).any(axis=2)
        n = outside(diff, BUTTONS[source])
        print("%s vs %s: %d px differ outside the buttons" % (a, b, n))
        bad += n
        for name in (a, b):
            for (x, y, w, h), col in FIELDS[source]:
                n = int((pics[name][y:y + h, x:x + w] != np.array(col, np.uint8)).any(axis=2).sum())
                if n:
                    print("  %s: field %s has %d px not equal to bco %s" % (name, (x, y, w, h), n, col))
                    bad += n
    for name in ("main_0", "main_1"):
        n = int(pics[name][120:].any(axis=2).sum())
        if n:
            print("  %s: %d px not black in the graph area" % (name, n))
            bad += n
    print("checks:", "OK" if not bad else "FAILED")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
