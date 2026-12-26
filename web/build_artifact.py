#!/usr/bin/env python3
"""Bundle the studio, the manual and the cheat sheet each into one self-contained page (build/valvette-*.html).
Links between them point at the published site. Bundle the studio into one self-contained page (build/valvette-studio.html): CSS, JS, the WebAssembly firmware and
the icons inline, the cheat sheet folded in, no service worker and no downloads. For hosts that serve one file."""
import base64
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
sys.path.insert(0, str(WEB))
from build_site import md_to_html, page_shell, with_clips  # noqa: E402

SITE_URL = "https://sfrey.github.io/valvette/"
REL = "https://github.com/sfrey/valvette/releases/latest"


# the published Claude artifacts: while the site is not public, the pages link to each other here
ARTIFACTS = {"index.html": "https://claude.ai/artifact/AntPvmotGsuvZyoRHHvDaZ",
             "manual.html": "https://claude.ai/artifact/M1fM33qCU95GK93TGJASYB",
             "cheatsheet.html": "https://claude.ai/artifact/L1tsLc3cg34GXuLi5VzZLY"}


def absolute(h: str) -> str:
    for f, url in ARTIFACTS.items():
        h = h.replace(f'href="{f}"', f'href="{url}"')
    h = h.replace('href="download.html"', f'href="{REL}"')
    for f in ("index.html", "manual.html", "cheatsheet.html", "download.html"):
        h = h.replace(f'href="{f}', f'href="{SITE_URL}{f}')
    return h


def data_uri(path: Path, mime: str) -> str:
    return f"data:{mime};base64," + base64.b64encode(path.read_bytes()).decode("ascii")


def main():
    h = (WEB / "index.html").read_text(encoding="utf-8")
    css = (WEB / "style.css").read_text(encoding="utf-8")
    js = (WEB / "app.js").read_text(encoding="utf-8")
    wasm = base64.b64encode((WEB / "valvette.wasm").read_bytes()).decode("ascii")
    icon = data_uri(WEB / "icons" / "icon-192.png", "image/png")
    cheat = md_to_html((ROOT / "docs" / "CHEATSHEET.md").read_text(encoding="utf-8"))
    cheat = cheat.replace("<p>&lt;!-- clips --&gt;</p>", '<p>The clips are on the <a href="cheatsheet.html">cheat sheet</a>.</p>')

    h = absolute(h)
    h = h.replace("<title>Valvette v0.2.1 beta: a tube keyboard for the M-VAVE FM-1</title>",
                  "<title>Valvette v0.2.1 beta studio</title>\n<meta name=\"claude:search\" content=\"A playable tube "
                  "keyboard synthesizer inspired by the Ondioline: press into the keys to swell, push sideways to bend, "
                  "toggle tone tabs, pick a model and preset, and play along with a little dance band in six styles. "
                  "A warm walnut and amber page with a glowing valve. Also called an expressive monosynth.\">")
    h = re.sub(r'<link rel="(icon|apple-touch-icon)"[^>]*>\n', "", h)
    h = h.replace('<link rel="manifest" href="manifest.webmanifest">\n', "")
    h = h.replace('<link rel="stylesheet" href="style.css">', f"<link rel=\"icon\" href=\"{icon}\">\n<style>\n{css}\n"
                  ".cheat table{width:100%;border-collapse:collapse;font-size:14px;margin:10px 0}"
                  ".cheat th,.cheat td{border:1px solid var(--line);padding:6px 8px;text-align:left}"
                  ".cheat h1{font-size:18px}\n</style>")
    h = h.replace('src="icons/icon-192.png"', f'src="{icon}"')
    h = h.replace("</main>", f"""  <section class="panel cheat" aria-labelledby="t-cheat">
    <details>
      <summary><h2 id="t-cheat">On the FM-1 itself</h2></summary>
      {cheat}
    </details>
  </section>
</main>""")
    lame = (WEB / "vendor" / "lame.min.js").read_text(encoding="utf-8")
    h = h.replace('<script src="vendor/lame.min.js"></script>', f"<script>\n{lame}\n</script>")
    h = h.replace('<script src="app.js"></script>',
                  f"<script>window.VALVETTE_ARTIFACT=1;window.VALVETTE_WASM_B64=\"{wasm}\";</script>\n<script>\n{js}\n</script>")
    h = h.replace("'icons/icon.svg'", f"'{icon}'")
    out = ROOT / "build" / "valvette-studio.html"
    out.parent.mkdir(exist_ok=True)
    out.write_text(h, encoding="utf-8")
    print(f"{out}: {out.stat().st_size:,} bytes")
    docs = {"manual": ("Manual", "MANUAL.md", "The user manual for Valvette v0.2.1 beta, firmware for the M-VAVE FM-1 inspired by the Ondioline: installing, playing with press, wobble and the knee, the tone tabs, models and presets, moves, the band, tune codes, the songbook, MIDI and the browser studio. A warm page of headings and tables."),
            "cheatsheet": ("Cheat sheet", "CHEATSHEET.md", "A one-page cheat sheet for Valvette v0.2.1 beta on the M-VAVE FM-1: buttons, the moves, tabs and models held with SEL, the knobs of every page, styles, tune codes and MIDI controllers, as tables. Printable quick reference.")}
    for name, (title, md, search) in docs.items():
        page = page_shell(title, name, with_clips(md_to_html((ROOT / "docs" / md).read_text(encoding="utf-8"))))
        page = page.replace(f"<title>{title} — Valvette v0.2.1 beta</title>", f"<title>Valvette v0.2.1 beta {title.lower()}</title>\n<meta name=\"claude:search\" content=\"{search}\">")
        page = page.replace('<link rel="icon" href="icons/icon.svg" type="image/svg+xml">', f'<link rel="icon" href="{icon}">')
        page = page.replace('href="download.html"', f'href="{REL}"')
        page = absolute(page)
        o = ROOT / "build" / f"valvette-{name}.html"
        o.write_text(page, encoding="utf-8")
        print(f"{o}: {o.stat().st_size:,} bytes")


if __name__ == "__main__":
    main()
