#!/usr/bin/env python3
"""build_pages.py -- generate the site guides and interactive demo page.

Edit the source files and regenerate their site pages:

  docs/terminal.md    -> pages/terminal.html    (with a walkthrough of examples)
  docs/tutorial.md    -> pages/tutorial.html
  docs/quickstart.md  -> pages/quickstart.html
  docs/porting.md     -> pages/porting.html
  tools/templates/try-xelp.html and pages/demo/console.* -> pages/try.html

Links are rewritten for the site: a guide that has a page links to it, any
other repository file links to GitHub.  Needs Python-Markdown
(pip install markdown).

Usage:
  python3 tools/build_pages.py           write the pages
  python3 tools/build_pages.py --check   fail if a page differs from its source
"""

import argparse
import html
import re
import sys
from pathlib import Path

try:
    import markdown
except ImportError:
    sys.exit("build_pages: needs Python-Markdown (pip install markdown)")

ROOT = Path(__file__).resolve().parents[1]
GITHUB = "https://github.com/deftio/xelp/blob/master/"
SITE = "https://deftio.github.io/xelp/pages/"

# docs/<name>.md that have a page in pages/
PAGES = {
    "tutorial.md": "tutorial.html",
    "examples.md": "examples.html",
    "api-reference.md": "api-reference.html",
    "configuration.md": "configuration.html",
    "porting.md": "porting.html",
    "terminal.md": "terminal.html",
    "quickstart.md": "quickstart.html",
}

NAV = [
    ("./", "<strong>xelp</strong>"),
    ("quickstart.html", "Quick Start"),
    ("tutorial.html", "Tutorial"),
    ("terminal.html", "Terminal"),
    ("examples.html", "Examples"),
    ("api-reference.html", "API"),
    ("configuration.html", "Configuration"),
    ("porting.html", "Porting"),
    ("releases.html", "Releases"),
    ("https://github.com/deftio/xelp", "GitHub"),
]

DESCRIPTIONS = {
    "tutorial.md": "Build an embedded console with xelp, register C commands, and add argument parsing, history and multiple instances.",
    "terminal.md": "xelp terminal behavior for embedded consoles, including line editing, Backspace, history, mode switching and reconnects over serial, USB and BLE.",
    "quickstart.md": "Set up xelp on your embedded target, register C or C++ commands, and connect a serial, USB or BLE terminal.",
    "porting.md": "Port the xelp embedded C command interpreter to a new board, RTOS or serial transport using byte input and output callbacks.",
}


def nav_html():
    return "\n".join(f'    <a href="{h}">{t}</a>' for h, t in NAV)


def slugify(value, separator="-"):
    """GitHub's heading anchors: lower case, punctuation dropped, spaces to -."""
    value = re.sub(r"<[^>]+>", "", value)
    value = html.unescape(value).strip().lower()
    value = re.sub(r"[^\w\- ]", "", value)
    return value.replace(" ", separator)


def rewrite_link(href, src):
    """A link in docs/<src> as it must read from pages/."""
    if re.match(r"^[a-z]+:", href) or href.startswith("#"):
        return href
    path, _, frag = href.partition("#")
    frag = "#" + frag if frag else ""
    target = (src.parent / path).resolve()
    try:
        rel = target.relative_to(ROOT)
    except ValueError:
        return href
    rel_s = str(rel).replace("\\", "/")
    if rel.parent == Path("docs") and rel.name in PAGES:
        return PAGES[rel.name] + frag
    if rel_s.startswith("pages/"):
        return rel_s[len("pages/"):] + frag
    kind = "tree" if target.is_dir() else "blob"
    return f"https://github.com/deftio/xelp/{kind}/master/{rel_s}{frag}"


def tutorial_slugify(value, separator):
    # Preserve the anchors from the hand-written tutorial page.
    return slugify(value.replace(" -- ", " "), separator)


def render(src):
    heading_slug = tutorial_slugify if src.name == "tutorial.md" else slugify
    md = markdown.Markdown(extensions=["tables", "fenced_code", "toc"],
                           extension_configs={"toc": {"slugify": heading_slug}})
    body = md.convert(src.read_text(encoding="utf-8"))
    body = re.sub(r'href="([^"]+)"', lambda m: f'href="{rewrite_link(html.unescape(m.group(1)), src)}"', body)
    title = re.search(r"<h1[^>]*>(.*?)</h1>", body).group(1)
    return re.sub(r"<[^>]+>", "", title), body


def page(title, body, source, filename, description, assets=""):
    if assets:
        assets = "\n" + assets
    return f"""<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>{title} — xelp</title>
  <meta name="description" content="{html.escape(description)}">
  <link rel="canonical" href="{SITE}{filename}">
  <link rel="stylesheet" href="assets/main.css">
  <link rel="icon" href="../img/favicon-32x32.png" type="image/png">{assets}
</head>
<body>
<!-- Generated from {source} by tools/build_pages.py.  Edit the source, then run make pages. -->

<header>
  <nav>
{nav_html()}
  </nav>
</header>

<main>

{body}

</main>

<footer>
  <p>xelp &mdash; <a href="https://github.com/deftio/xelp">github.com/deftio/xelp</a> &middot;
  source: <a href="{GITHUB}{source}">{source}</a></p>
</footer>

</body>
</html>
"""


# --- the terminal walkthrough ----------------------------------------------
# Each demo: a title, the keys pressed, the screen afterwards, and a note.
# Screens are the bytes xelp sends with the default prompt, as the unit tests
# and the hardware checks (tests/hardware/esp32s3) see them.

def keys(*ks):
    return " ".join(f"<kbd>{html.escape(k)}</kbd>" for k in ks)


def typed(text):
    return f'<span class="typed">{html.escape(text)}</span>'


def screen(lines):
    return ('<div class="terminal"><div class="terminal-bar"><span class="terminal-dot red"></span>'
            '<span class="terminal-dot yellow"></span><span class="terminal-dot green"></span></div>'
            f'<div class="terminal-body">{lines}</div></div>')


P = '<span class="prompt">xelp&gt;</span>'


def demo(title, keyrow, scr, note, rule):
    return (f'<div class="demo">\n<h3>{title}</h3>\n<p class="keys">{keyrow}</p>\n{scr}\n'
            f'<p>{note} <span class="rule">{rule}</span></p>\n</div>')


DEMOS = [
    demo("Fix a word in the middle of a line",
         typed("echo hllo") + " " + keys("←", "←", "←") + " " + typed("e") + " " + keys("Enter"),
         screen(f'{P}<span class="cmd">echo hello</span>\n<span class="output">hello</span>\n{P}'),
         "Left moves the cursor, typing inserts at it, and xelp redraws the rest of the line. "
         "Enter runs the whole line wherever the cursor is.",
         '<a href="#cli-typing-and-editing-a-line">TIO-07</a>'),
    demo("Run it again",
         keys("↑") + " " + keys("Enter"),
         screen(f'{P}<span class="cmd">echo hello</span>\n<span class="output">hello</span>\n{P}'),
         "Up brings back the last line, ready to edit. Down goes forward again, back to what you were typing.",
         '<a href="#history">TIO-10</a>'),
    demo("Start over",
         typed("echo helo wrld") + " " + keys("Ctrl+U") + " " + typed("echo hello world") + " " + keys("Enter"),
         screen(f'{P}<span class="cmd">echo hello world</span>\n<span class="output">hello world</span>\n{P}'),
         "Ctrl+U clears the line without running it. Backspace erases one character.",
         '<a href="#clearing-a-line">TIO-16</a>'),
    demo("Type a secret",
         typed("login") + " " + keys("Enter") + " " + typed("unlock 1234") + " " + keys("Enter"),
         screen(f'{P}<span class="cmd">login</span>\n<span class="output">Type unlock followed by your code, then press Enter.</span>\n'
                f'{P}<span class="cmd">***********</span>\n<span class="output">Unlocked</span>\n{P}'),
         "The application selects a mask before the line starts. Every character shows as <code>*</code>, "
         "and the line is never saved to history.",
         '<a href="#echo-mask-and-mute">TIO-11</a>'),
    demo("Talk to a modem, then come back",
         typed("bridge") + " " + keys("Enter") + " " + typed("AT") + " " + keys("Enter") + " " + keys("Ctrl+P"),
         screen(f'{P}<span class="cmd">bridge</span>\n<span class="output">bridge on, Ctrl+P to return</span>\n'
                '<span class="dim">AT  &rarr; sent to the modem</span>\n<span class="dim">(back in CLI, silently)</span>'),
         "A command switches to THR mode, which forwards each key to another device. "
         "Ctrl+P returns to the command line. Switching modes prints nothing.",
         '<a href="#modes-cli-key-and-thr">TIO-04, TIO-18</a>'),
    demo("A line that is too long",
         typed("echo xxxx…") + " (70 characters) " + keys("Enter") + " " + typed("info") + " " + keys("Enter"),
         screen(f'{P}<span class="cmd">echo {"x" * 58}</span>\n'
                f'{P}<span class="cmd">info</span>\n<span class="output">xelp 0.4.4</span>\n{P}'),
         "Echo stops when the line buffer is full. Enter then discards the line instead of running "
         "a cut-off command, and reports it in <code>r0</code>. The next line works normally.",
         '<a href="#full-line">TIO-19</a>'),
]

WALKTHROUGH = """<div class="walkthrough">
<h2 id="at-a-glance">At a glance</h2>
<p>What you type, and what the terminal shows, with the default prompt. The rest of
this page is the full reference: every key, byte and rule, with the tests that check it.</p>
""" + "\n".join(DEMOS) + "\n</div>\n"


def build(name):
    src = ROOT / "docs" / name
    title, body = render(src)
    assets = ""
    if name == "tutorial.md":
        title = "Build an embedded command-line console"
        assets = ('  <link rel="stylesheet" href="assets/tutorial-highlight.css">\n'
                  '  <script defer src="libs/highlight.min.js"></script>\n'
                  '  <script defer src="assets/tutorial-highlight.js"></script>')
    if name == "terminal.md":
        # the walkthrough goes after the opening paragraphs, before the first section
        i = body.index("<h2")
        body = body[:i] + WALKTHROUGH + "\n" + body[i:]
    return page(title, body, f"docs/{name}", PAGES[name], DESCRIPTIONS[name], assets)


def build_demo():
    source = "tools/templates/try-xelp.html"
    body = (ROOT / source).read_text(encoding="utf-8")
    for key, name in (("C", "console.c"), ("CPP", "console.cpp")):
        code = (ROOT / "pages" / "demo" / name).read_text(encoding="utf-8")
        body = body.replace(f"@@SOURCE_{key}@@", html.escape(code, quote=False))
    assets = ('  <link rel="stylesheet" href="libs/bitwrench.css">\n'
              '  <link rel="stylesheet" href="demo/console.css">\n'
              '  <script defer src="libs/bitwrench.min.js"></script>\n'
              '  <script type="module" src="demo/console.js"></script>')
    return page("Try xelp in your browser", body, source, "try.html",
                "Try the real xelp embedded C CLI in your browser. Use line editing and history, control a simulated board, and view the C and C++ source.",
                assets)


BUILT = ["tutorial.md", "terminal.md", "quickstart.md", "porting.md"]


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true", help="fail if a page is out of date")
    args = ap.parse_args()
    stale = []
    outputs = {PAGES[name]: build(name) for name in BUILT}
    outputs["try.html"] = build_demo()
    for filename, text in outputs.items():
        out = ROOT / "pages" / filename
        if args.check:
            if not out.is_file() or out.read_text(encoding="utf-8") != text:
                stale.append(str(out.relative_to(ROOT)))
        else:
            out.write_text(text, encoding="utf-8")
            print(f"build_pages: wrote {out.relative_to(ROOT)}")
    if stale:
        sys.exit("build_pages: out of date (run make pages): " + ", ".join(stale))
    if args.check:
        print("build_pages: pages match their sources")


if __name__ == "__main__":
    main()
