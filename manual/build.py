"""Makes the manual's PDF from manual.html. Usage: build.py [folder of pictures]. tests/ makes the pictures: see README.md.
Needs Pillow, pypdf, and Chrome or Edge, which does the page layout. After the Radiophonic Studio's."""
import os, re, subprocess, sys, tempfile
from html import escape, unescape
from PIL import Image
from pypdf import PdfReader
here = os.path.dirname(os.path.abspath(__file__)); pictures = os.path.join(here, "images"); pdf = os.path.join(here, "Crystal Palace Manual.pdf")
if len(sys.argv) > 1:
    for n in ('window',): im = Image.open(os.path.join(sys.argv[1], n + ".png")).convert("RGB"); im.thumbnail((2000, 2000), Image.LANCZOS); im.save(os.path.join(pictures, n + ".jpg"), quality=88, optimize=True)
Image.open(os.path.join(pictures, "window.jpg")).crop((40, 85, 1130, 925)).save(os.path.join(pictures, "cover.jpg"), quality=90)
browser = next(b for b in (r"C:\Program Files\Google\Chrome\Application\chrome.exe", r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe") if os.path.exists(b))

def figure(m):
    """<fig> gives its numbered marks in the window's own coordinates, 1200 by 712."""
    a = dict(re.findall(r'(\w+)="([^"]*)"', m[1])); x, y, w, h = map(float, a.get("crop", "0,0,1200,712").split(",")); name = "images/%s.jpg" % a["src"]
    if "crop" in a:
        k = Image.open(os.path.join(here, name)).width / 1200; Image.open(os.path.join(here, name)).crop((round(x * k), round(y * k), round((x + w) * k), round((y + h) * k))).save(os.path.join(pictures, a["src"] + a.get("part", " part") + ".jpg"), quality=90); name = "images/%s%s.jpg" % (a["src"], a.get("part", " part"))
    marks = "".join('<i style="left:%.2f%%;top:%.2f%%">%d</i>' % ((float(p.split(",")[0]) - x) / w * 100, (float(p.split(",")[1]) - y) / h * 100, i + 1) for i, p in enumerate(a.get("marks", "").split()))
    return '<figure><div class="pic" style="width:%s%%"><img src="%s" alt="%s">%s</div><figcaption>%s</figcaption></figure>' % (a.get("wide", "100"), name, escape(unescape(m[2])), marks, m[2])

text = re.sub(r"<fig ([^>]*)>(.*?)</fig>", figure, open(os.path.join(here, "manual.html"), encoding="utf-8").read(), flags=re.S)
def key(m):
    """The numbered explanations in two columns of about the same length."""
    rows = ['<li data-n="%d">%s</li>' % (i + 1, x) for i, x in enumerate(re.findall(r"<li>(.*?)</li>", m[1], flags=re.S))]; size = [2 + len(re.sub("<[^>]*>", "", x)) // 45 for x in rows]
    half = min(range(len(rows) + 1), key=lambda k: abs(sum(size[:k]) - sum(size[k:]) - .5)); return '<div class="keys"><ol>%s</ol><ol>%s</ol></div>' % ("".join(rows[:half]), "".join(rows[half:]))
text = re.sub(r'<ol class="key">(.*?)</ol>', key, text, flags=re.S)
heads = []
def head(m):
    level, attributes, words = m[1], m[2], m[3]
    if 'class="plain"' in attributes: return m[0]
    name = re.search(r'id="([^"]+)"', attributes); name = name[1] if name else "h%d" % len(heads); heads.append((level, name, words)); return '<h%s%s id="%s">%s</h%s>' % (level, re.sub(r' id="[^"]+"', "", attributes), name, words, level)
cover, rest = text.split("</section>", 1); text = cover + "</section>" + re.sub(r"<h([12])([^>]*)>(.*?)</h\1>", head, rest)

def show(pages):
    rows = "".join('<li%s><a href="#%s">%s</a><span class="dots"></span>%s</li>' % (' class="sub"' if l == "2" else "", n, w, p) for (l, n, w), p in zip(heads, pages))
    work = os.path.join(here, "~manual.html")
    with open(work, "w", encoding="utf-8") as f: f.write(text.replace("<contents></contents>", '<ul class="toc">%s</ul>' % rows))
    try:
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as own:
            subprocess.run([browser, "--headless", "--disable-gpu", "--no-first-run", "--user-data-dir=" + own, "--no-pdf-header-footer", "--generate-pdf-document-outline", "--print-to-pdf=" + pdf, "file:///" + work.replace("\\", "/").replace("~", "%7E")], check=True, capture_output=True, timeout=120)
    finally: os.remove(work)
    return PdfReader(pdf)

def found(doc):
    """The page of each heading, from the links' own destinations."""
    places = doc.named_destinations; return [doc.get_destination_page_number(places["/" + n] if "/" + n in places else places[n]) + 1 for _, n, _ in heads]
first = found(show(["00"] * len(heads))); doc = show(first); assert found(doc) == first, "the page numbers moved"
print("%d pages, %.1f MB" % (len(doc.pages), os.path.getsize(pdf) / 1e6))
