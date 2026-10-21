"""Render the Nextion background pictures from the design sources.

usage:  python render_png.py            (needs Pillow + numpy; KiCad's python has both)

design/Main.dc.html and design/Settings.dc.html are the Claude Design components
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
            ("settings_0", "Settings", "normal"), ("settings_1", "Settings", "pressed")]

# component rectangles (x, y, w, h) from komponente.md
BUTTONS = {
    "Main": [(340, 6, 132, 56), (340, 68, 68, 46), (416, 68, 56, 46)],
    "Settings": [(384, 176, 84, 44), (244, 270, 228, 44), (8, 270, 228, 44), (8, 4, 56, 44)],
}
FIELDS = {  # rectangles that must be one flat colour (the component's bco)
    "Main": [((8, 4, 320, 114), (16, 20, 24))],
    "Settings": [((148, 68, 76, 32), (32, 40, 48)), ((384, 68, 76, 32), (32, 40, 48)),
                 ((148, 126, 76, 32), (32, 40, 48)), ((384, 126, 76, 32), (32, 40, 48)),
                 ((44, 228, 428, 36), (16, 20, 24))],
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


def render(exe, html, png, tmp):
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
    if marker != (0, 255, 0):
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
    bad = 0
    for source, (a, b) in (("Main", ("main_0", "main_1")), ("Settings", ("settings_0", "settings_1"))):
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
