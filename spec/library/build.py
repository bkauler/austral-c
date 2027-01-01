#!/usr/bin/env python3
"""Make spec.md and spec.html, the standard library reference.

Everything comes from the interface files, standard/src/**/*.aui: their
docstrings are the descriptions. Edit those, then, from the top of the
repository:

    python3 spec/library/build.py

Needs pandoc for spec.html. Stops if anything public has no description.
"""
import pathlib, re, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
SRC = HERE.parent.parent / "standard" / "src"
KINDS = ("function", "type", "record", "union", "typeclass", "constant", "instance")


def docstring(lines, i):
    """The docstring opening at line i: (its text, the line after it)."""
    first = lines[i].strip()[3:]
    if first.endswith('"""') and first:
        return first[:-3], i + 1
    body = [first] if first else []
    i += 1
    while not lines[i].strip().endswith('"""'):
        body.append(lines[i])
        i += 1
    body.append(lines[i].strip()[:-3])
    text = "\n".join(body).strip("\n")
    return text.replace("\\\\", "\\"), i + 1


def parse(path):
    lines = path.read_text().split("\n")
    module = {"path": path.relative_to(SRC).with_suffix("").as_posix(), "about": "", "items": []}
    i, doc, generic, inside = 0, "", [], False
    while i < len(lines):
        line = lines[i].strip()
        if line.startswith('"""'):
            doc, i = docstring(lines, i)
            continue
        if not inside:
            if line.startswith("import ") and "(" in line:
                while ")" not in lines[i]:
                    i += 1
            if line.startswith("module "):
                module["name"], module["about"] = line.split()[1], doc
                doc, inside = "", True
            i += 1
            continue
        if not line or line.startswith("--"):
            i += 1
            continue
        kind = line.split()[0]
        block = [lines[i]]
        if kind == "generic":
            while "".join(block).count("[") != "".join(block).count("]"):
                i += 1
                block.append(lines[i])
            generic = block
            i += 1
            continue
        if kind not in KINDS:
            sys.exit(f"{path}:{i + 1}: not understood: {line}")
        name = re.match(r"\w+\s+(\w+)", line)[1]
        if kind in ("record", "union", "typeclass"):
            while lines[i].strip() != f"end {name}":
                i += 1
                block.append(lines[i])
        elif kind == "function":
            while not re.search(r"\)\s*:", "".join(block)):
                i += 1
                block.append(lines[i])
        code = "\n".join(generic + block).expandtabs(4)
        if kind == "instance":
            name = line[len("instance "):]
        module["items"].append({"kind": kind, "name": name, "code": code, "doc": doc})
        doc, generic = "", []
        i += 1
    return module


def imports(path):
    """The library modules that `path` (without its suffix) imports."""
    found = []
    for suffix in (".aui", ".aum"):
        text = (SRC / (path + suffix)).read_text()
        for name in re.findall(r"^import Standard\.([\w.]+)", text, re.M):
            file = name.replace(".", "/")
            if name == "IO":
                file = "IO/IO"
            found.append(file)
    return found


def needed(path, seen):
    """`path` and all it needs, each after what it imports."""
    for other in imports(path):
        if other != path:
            needed(other, seen)
    if path not in seen:
        seen.append(path)
    return seen


def prose(text):
    """A docstring as markdown. Indented lines stay as they are."""
    out = []
    for line in text.split("\n"):
        if not line.startswith("    "):
            line = re.sub(r"(?<![`\w])([<>*_\[\]])(?![`])", r"\\\1", line) \
                if "`" not in line else line
        out.append(line)
    return "\n".join(out)


def first_sentence(text):
    para = " ".join(text.split("\n\n")[0].split())
    return re.split(r"(?<=[.?])\s+(?=[A-Z`])", para)[0]


def main():
    modules = sorted((parse(p) for p in SRC.rglob("*.aui")), key=lambda m: m["name"])
    missing = [m["name"] for m in modules if not m["about"]]
    missing += [f'{m["name"]}: {i["name"]}' for m in modules for i in m["items"]
                if i["kind"] != "instance" and not i["doc"]]
    if missing:
        sys.exit("No description for:\n  " + "\n  ".join(missing))

    anchor = lambda m, name="": m["name"].replace(".", "-") + ("-" + name if name else "")
    out = ["# The austral-c Standard Library", "",
           "Every module of the library in `standard/src`, and what each function does.",
           "The words built into the language, such as `print`, `printLn` and `abort`, need no",
           "`import`: see the [language specification](../austral-c/spec.md).", "",
           "## Using a module", "",
           "1. Name what you use in an `import` at the top of your program:",
           "   `import Standard.Text (find, trim)`.",
           "2. Give the compiler the module's files, and those of the modules it needs,",
           "   before your own. Each section lists them, in the right order:", "",
           "       austral-c compile <library files> Prog.aum --entrypoint=Prog:main --output=prog", "",
           "A type which is **linear** must be used exactly once: what you open you must",
           "close, and what you create you must destroy. The compiler checks this.", "",
           "## Modules", "", "| Module | What it is for |", "|---|---|"]
    for m in modules:
        out.append(f'| [{m["name"]}](#{anchor(m)}) | {prose(first_sentence(m["about"]))} |')
    for m in modules:
        out += ["", f'<a id="{anchor(m)}"></a>', "", f'## {m["name"]}', "", prose(m["about"]), "",
                "**Files**, in `standard/src`, in this order:", ""]
        out += [f"    {p}.aui,{p}.aum" for p in needed(m["path"], [])]
        types = [i for i in m["items"] if i["kind"] not in ("function", "instance")]
        functions = sorted((i for i in m["items"] if i["kind"] == "function"),
                           key=lambda i: i["name"].lower())
        instances = [i["name"] for i in m["items"] if i["kind"] == "instance"]
        if functions:
            out += ["", "**Functions:** " + ", ".join(
                f'[{i["name"]}](#{anchor(m, i["name"])})' for i in functions)]
        for title, items in (("Types", types), ("Functions", functions)):
            if not items:
                continue
            out += ["", f'### {title} in {m["name"]}']
            for i in items:
                out += ["", f'<a id="{anchor(m, i["name"])}"></a>', "", f'#### {i["name"]}', "",
                        "```austral", i["code"], "```", "", prose(i["doc"])]
        if instances:
            out += ["", "**Instances:** " + ", ".join(f"`{n}`" for n in instances)]

    index = sorted((i["name"].lower(), i["name"], m["name"], anchor(m, i["name"]))
                   for m in modules for i in m["items"] if i["kind"] != "instance")
    out += ["", '<a id="index"></a>', "", "## Index of names", "", "| Name | Module |", "|---|---|"]
    out += [f"| [{name}](#{link}) | {module} |" for _, name, module, link in index]
    (HERE / "spec.md").write_text("\n".join(out) + "\n")
    subprocess.run(["pandoc", "--standalone", "--from=gfm", "--to=html5",
                    "--metadata", "pagetitle=The austral-c Standard Library",
                    "--css=../austral-c/spec.css", "-o", "spec.html", "spec.md"],
                   cwd=HERE, check=True)
    print(len(modules), "modules,", len(index), "names")


main()
