#!/usr/bin/env python3
"""Writes the GitHub wiki from README.md and docs/: tools/wiki.py <clone of rs3d.wiki>

The docs stay the source; the wiki is a browsable copy of them. Links between them become wiki links, paths into the
source tree become links to the repository. Run it after changing the docs, then commit and push the wiki clone."""
import os, re, sys

REPO = "https://github.com/bkacjios/rs3d/blob/main/"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# docs file -> wiki page, in sidebar order
PAGES = [
    ("Using it", [("building.md", "Building"), ("running.md", "Running"), ("extracting.md", "Extracting the data"),
                  ("editor.md", "Level editor"), ("passcodes.md", "Passcodes")]),
    ("Versions", [("versions.md", "PC versions"), ("n64.md", "Nintendo 64"),
                  ("deviations.md", "Differences from the original")]),
    ("Developing", [("hooking.md", "Hooking, tools and tests")]),
    ("The engine", [("sim.md", "Simulation"), ("objects.md", "Objects"), ("missions.md", "Missions"),
                    ("frontend.md", "Front end"), ("hal.md", "Renderer (HAL)"), ("audio.md", "Audio"),
                    ("smush.md", "Movies (SMUSH)"), ("fett.md", "Fett shell"), ("insane_core.md", "INSANE core"),
                    ("insane_file.md", "INSANE files"), ("insane_script.md", "INSANE scripts"),
                    ("formats.md", "Archive formats")]),
]
TITLE = {f: t for _, pages in PAGES for f, t in pages}


def slug(title):
    return re.sub(r"[^A-Za-z0-9]+", "-", title).strip("-")


def convert(text):
    # [text](docs/x.md#anchor) and [text](x.md)
    def link(m):
        target, anchor = m.group(2), m.group(3) or ""
        name = os.path.basename(target)
        if name in TITLE:
            return f"[{m.group(1)}]({slug(TITLE[name])}{anchor})"
        if os.path.exists(os.path.join(ROOT, target)):
            return f"[{m.group(1)}]({REPO}{target}{anchor})"
        return m.group(0)
    text = re.sub(r"\[([^\]]+)\]\((?!https?:)([^)#\s]+)(#[^)]*)?\)", link, text)

    # `docs/x.md` in running text: a link to the page
    text = re.sub(r"`docs/([a-z_0-9]+\.md)`",
                  lambda m: f"[{TITLE[m.group(1)]}]({slug(TITLE[m.group(1)])})" if m.group(1) in TITLE else m.group(0),
                  text)

    # `src/...`, `tools/...`, `tests/...` that exist: links to the repository (not inside code blocks)
    out, fence = [], False
    for line in text.split("\n"):
        if line.startswith("```"):
            fence = not fence
        elif not fence:
            line = re.sub(r"(?<!\[)`((?:src|tools|tests|types|annotations|cmake|third_party)/[^`\s]+?)`",
                          lambda m: f"[`{m.group(1)}`]({REPO}{m.group(1)})"
                          if os.path.exists(os.path.join(ROOT, m.group(1).rstrip("/"))) else m.group(0), line)
        out.append(line)
    return "\n".join(out)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    wiki = sys.argv[1]
    footer = ("*This wiki is made from the repository's `README.md` and `docs/` by `tools/wiki.py`: change those, not the "
              "wiki.*\n")
    written = []
    for _, pages in PAGES:
        for f, title in pages:
            text = open(os.path.join(ROOT, "docs", f), encoding="utf-8").read()
            text = re.sub(r"\A# [^\n]*\n+", "", text)   # the wiki shows the page name as the title
            name = slug(title) + ".md"
            open(os.path.join(wiki, name), "w", encoding="utf-8").write(convert(text))
            written.append(name)

    home = open(os.path.join(ROOT, "README.md"), encoding="utf-8").read()
    home = re.sub(r"\A# [^\n]*\n+", "", home)
    home = re.sub(r"\*\*\[Documentation in the wiki\][^\n]*\n[^\n]*\n\n", "", home)
    open(os.path.join(wiki, "Home.md"), "w", encoding="utf-8").write(convert(home))

    side = ["**[Home](Home)**", ""]
    for group, pages in PAGES:
        side.append(f"**{group}**")
        side += [f"- [{t}]({slug(t)})" for _, t in pages]
        side.append("")
    side.append(f"[Source on GitHub](https://github.com/bkacjios/rs3d)")
    open(os.path.join(wiki, "_Sidebar.md"), "w", encoding="utf-8").write("\n".join(side) + "\n")
    open(os.path.join(wiki, "_Footer.md"), "w", encoding="utf-8").write(footer)

    # pages the docs no longer have
    keep = set(written) | {"Home.md", "_Sidebar.md", "_Footer.md"}
    for name in os.listdir(wiki):
        if name.endswith(".md") and name not in keep:
            os.remove(os.path.join(wiki, name))
            print("removed", name)
    print(f"{len(written) + 1} pages in {wiki}")


if __name__ == "__main__":
    main()
