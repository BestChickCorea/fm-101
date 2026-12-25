#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""What the guide says about the panel, the controls and the sounds, from the firmware itself: web/control/controls.json
(tools/make_controls.mjs, which turns every knob to see what it moves) and tools/fm101-mcp/lessons.json. make_guide.py
fills the guide's {{PANEL}}, {{CONTROLS}} and {{SOUNDS}} with it.
    tools/facts.py --check     what the guide, the README and the pages say by hand, held against the same"""
import html
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
C = json.loads((ROOT / "web/control/controls.json").read_text())
LESSONS = json.loads((ROOT / "tools/fm101-mcp/lessons.json").read_text())["chapters"]
BY = {c["key"]: c for c in C["controls"]}
FACTORY = C["names"][:C["factory"]]


def name(key):
    n = C["places"][key]["name"] if key in C["places"] else ""
    return "Ratio, or Fixed Hz" if key.endswith(".ratio") else n


def panel():
    """each page button, and what KNOB 1-4 are there"""
    out = ["<table><tr><th>Button</th><th>Page</th><th>KNOB 1</th><th>KNOB 2</th><th>KNOB 3</th><th>KNOB 4</th><th>Holding SEL</th></tr>"]
    for p in C["pages"]:
        if p.get("op", 1) != 1:
            continue
        sel = ", ".join(f"KNOB {i + 1}: {name(k)}" for i, k in enumerate(p["sel"]) if k)
        b = p["button"] + (" again" if p["presses"] == 2 and p["button"] == "FX" else "")
        note = " (again: the next operator)" if "op" in p else ""
        out.append(f"<tr><td><b>{b}</b></td><td>{html.escape(p['name'])}{note}</td>"
                   + "".join(f"<td>{html.escape(name(k)) if k else ''}</td>" for k in p["knobs"]) + f"<td>{html.escape(sel)}</td></tr>")
    lines = [C["places"][k]["name"] for k in BY if k.startswith("settings.")]
    out.append(f"<tr><td><b>GLO</b></td><td>Settings</td><td colspan=\"5\">SELECT picks a line, KNOB 1 changes it: {', '.join(lines)}</td></tr></table>")
    return "\n".join(out)


def where(key):
    p = C["places"][key]
    if isinstance(p["knob"], str):
        return f"<b>{p['knob']}</b>" + (", again for the next" if p.get("button") else ", on any page")
    way = f"<b>{p['button']}</b>" + (f", until {p['page']}" if p["presses"] > 1 else "")
    return way + (f", line {p['line']}" if p.get("line") else "") + (", hold <b>SEL</b>" if p.get("sel") else "") + f", KNOB {p['knob']}"


def values(c):
    if c["choices"]:
        return ", ".join(c["choices"])
    if c["key"].endswith(".level"):
        heard, bends = C["texts"][c["key"] + " 0"], next(t for a in range(5) if (t := C["texts"][f"op2.level {a}"]) != C["texts"]["op2.level 0"])
        return f"{heard[0]} to {heard[-1]} when you hear it. An index of {bends[0]} to {bends[-1]} when it bends another"
    t = C["texts"][c["key"]]
    return f"{t[0]} to {t[-1]}"


def controls():
    """every control: where it is, and what it can be"""
    out = ["<table><tr><th>Control</th><th>On the FM-1</th><th>Values</th></tr>"]
    for c in C["controls"]:
        if re.match(r"op[23]\.", c["key"]):
            continue
        g = re.match(r"(arp|chords|euclid|turing)\.", c["key"])
        who = "Each operator: " if c["key"].startswith("op1.") else f"{g[1].capitalize()}: " if g else ""
        out.append(f"<tr><td>{who}{html.escape(C['places'][c['key']]['name'])}</td><td>{where(c['key'])}</td><td>{html.escape(values(c))}</td></tr>")
    return "\n".join(out) + "</table>"


def nice(n):
    return n.title().replace("Ep", "EP").replace("Fm ", "FM ")


def by_lesson():
    """the sounds the assistant's notes name for each lesson (tools/fm101-mcp/reference.mjs)"""
    notes = re.findall(r"^    next: '(.*)' },$", (ROOT / "tools/fm101-mcp/reference.mjs").read_text(), flags=re.M)
    if len(notes) != len(LESSONS):
        raise SystemExit(f"reference.mjs: {len(notes)} notes for {len(LESSONS)} lessons")
    return [sorted(set(re.findall(r"\bF\d\d\b", n))) for n in notes]


def sounds():
    names = {n[:3]: nice(n[4:]) for n in FACTORY}
    out = ["<p>" + ", ".join(f"{k} {n}" for k, n in names.items()) + ".</p>", "<h3>Sounds that show a lesson</h3>",
           "<p>Load one after its lesson and find what the lesson was about.</p>", "<table><tr><th>Lesson</th><th>Hear it in</th></tr>"]
    for i, (c, fs) in enumerate(zip(LESSONS, by_lesson())):
        if fs:
            title = re.sub(r"\b(In|Into|And)\b", lambda m: m[0].lower(), c["title"].title())
            out.append(f"<tr><td>{i + 1} {title}</td><td>{', '.join(f + ' ' + names[f] for f in fs)}</td></tr>")
    return "\n".join(out) + "</table>"


FILL = {"{{PANEL}}": panel, "{{CONTROLS}}": controls, "{{SOUNDS}}": sounds}


def check():
    bad = []
    text = {f: re.sub(r"<[^>]+>", " ", (ROOT / f).read_text()) for f in ("docs/guide.html", "README.md", "web/index.html", "web/emulator.html", "docs/release-notes.md", "fmhub.json")}
    guide = (ROOT / "docs/guide.html").read_text()
    rows = [m.lower() for m in re.findall(r"<tr><td><b>\d+ ([^<]+)</b></td><td>", guide)]
    algos = [a[2:].lower().replace("+", " + ") for a in BY["algorithm"]["choices"]]
    if rows[:len(algos)] != algos:
        bad.append(f"the guide's wirings are {rows[:len(algos)]}, the firmware's {algos}")
    if rows[len(algos):] != [c["title"].lower() for c in LESSONS]:
        bad.append("the guide's table of lessons is not the lessons (tools/fm101-mcp/lessons.json)")
    known = {n[:3]: n[4:] for n in C["names"]}
    counts = {r"(\d+) lessons": len(LESSONS), r"(\d+) (?:short )?steps in|in (\d+) short steps": sum(len(c["steps"]) for c in LESSONS), r"(\d+)\s+factory\s+sounds": C["factory"],
              r"F01–F(\d+)": C["factory"], r"U01–U(\d+)": len(C["names"]) - C["factory"]}
    for f, t in text.items():
        for pat, want in counts.items():
            for m in re.finditer(pat, t):
                n = int(next(g for g in m.groups() if g))
                if n != want:
                    bad.append(f"{f}: \"{m.group(0)}\", and it is {want}")
        for m in re.finditer(r"\b(F\d\d) ((?:[A-Z][A-Za-z]+ ?)+)", t):       # a sound by its number and name
            n = known.get(m[1], "")
            if m[2].isupper() and not m[2].strip().startswith(n):
                bad.append(f"{f}: \"{m.group(0).strip()}\" is {m[1]} {n}")
    said = {"the lessons": " ".join(s["done"] + " " + s["text"] for c in LESSONS for s in c["steps"]), "the assistant": (ROOT / "tools/fm101-mcp/reference.mjs").read_text()}
    for f, t in said.items():
        for m in re.finditer(r"\b(F\d\d) ([A-Z][A-Z -]+[A-Z])", t):
            if not m[2].startswith(known.get(m[1], "?")):
                bad.append(f"{f}: \"{m.group(0)}\" is {m[1]} {known.get(m[1])}")
    shown = {f for fs in by_lesson() for f in fs}
    alone = [n for n in FACTORY[1:] if n[:3] not in shown]
    if alone:
        bad.append(f"sounds that no lesson's notes name (tools/fm101-mcp/reference.mjs): {', '.join(alone)}")
    card = json.loads((ROOT / "fmhub.json").read_text())         # The Firmware Hub's limits (thefirmwarehub.com/kb/#fmhub)
    pic = (ROOT / card["image"]).read_bytes()
    if len(card["what"]) > 300:
        bad.append(f"fmhub.json: \"what\" is {len(card['what'])} characters, and the hub cuts it at 300")
    if pic[16:24] != (240).to_bytes(4, "big") * 2 or len(pic) > 300_000:
        bad.append(f"fmhub.json: {card['image']} is not a 240 x 240 PNG of 300 KB at most")
    for k in FILL:
        if k not in guide:
            bad.append(f"docs/guide.html: no {k}")
    if bad:
        raise SystemExit("\n".join(["the documents and the firmware differ:"] + bad))
    print(f"documents: the guide, the README and the pages say what the firmware has ({len(BY)} controls, {len(LESSONS)} lessons, {C['factory']} sounds)")


if __name__ == "__main__":
    if sys.argv[1:] != ["--check"]:
        raise SystemExit(__doc__)
    check()
