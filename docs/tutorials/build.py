#!/usr/bin/env python3
"""Rebuild the tutorial HTML pages and code files, and check the programs compile.

Edit only the .md files. Then, from the top of the repository:

    python3 docs/tutorials/build.py            # rewrite the .html files and code/
    python3 docs/tutorials/build.py --check    # also compile every program

The HTML needs the Python packages "markdown" and "pygments"
(Debian: apt install python3-markdown python3-pygments).
--check needs ./austral-c to have been built (run make).
"""
import html, pathlib, re, subprocess, sys, tempfile
import markdown
from pygments import highlight
from pygments.formatters import HtmlFormatter
from pygments.lexer import RegexLexer, words
from pygments.lexers import CLexer
from pygments.token import Comment, Keyword, Name, Number, Operator, String, Text, Punctuation

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
# Standard library modules the tutorials use, each after those it imports.
LIBRARY = "Buffer ByteString StringBuilder Text Table Regex Utf8 Process IO/IO IO/Terminal IO/File IO/Filesystem IO/Serial GUI/Gtkdialog GUI/Gtk Thread".split()

KEYWORDS = """and as body borrow case constant do else end false for foreign from
function generic if import in instance method module nil not of or pragma
break continue reborrow record return skip then to true typeclass union var let when while""".split()
TYPES = """Free Linear Type Region Unit Bool Nat8 Nat16 Nat32 Nat64 Int8 Int16 Int32
Int64 Index ByteSize Float32 Float64 Span Address Pointer RootCapability ExitCode
Option""".split()

class Austral(RegexLexer):
    name = "Austral"
    tokens = {"root": [
        (r"--.*$", Comment.Single),
        (r'"""(.|\n)*?"""', String.Doc),
        (r'"(\\.|[^"\\\n])*"', String),
        (r"'(\\.|[^'\\])'", String.Char),
        (words(KEYWORDS, prefix=r"\b", suffix=r"\b"), Keyword),
        (words(TYPES, prefix=r"\b", suffix=r"\b"), Keyword.Type),
        (r"\b\d+\b", Number),
        (r"[A-Za-z_]\w*(?=\()", Name.Function),
        (r"[A-Za-z_]\w*", Name),
        (r":=|=>|->|/=|<=|>=|&!|&~|[-+*/=<>&]", Operator),
        (r"[(){}\[\];:,.@]", Punctuation),
        (r"\s+", Text),
    ]}

fmt = HtmlFormatter(style="default", cssclass="code")
CSS = """
body{max-width:46rem;margin:2rem auto;padding:0 1.2rem;font:17px/1.6 system-ui,sans-serif;color:#1d1d1f;background:#fff}
h1,h2,h3{line-height:1.25;margin-top:2em} h1{border-bottom:2px solid #ddd;padding-bottom:.3em}
code,pre{font-family:ui-monospace,"DejaVu Sans Mono",Menlo,Consolas,monospace;font-size:.88em}
code{background:#f1f1f3;border-radius:3px;padding:.1em .3em}
pre{background:#f6f8fa;border:1px solid #ddd;border-radius:6px;padding:.8em 1em;overflow-x:auto;line-height:1.45}
pre code{background:none;padding:0;font-size:1em} .code{background:none}
table{border-collapse:collapse;width:100%;margin:1em 0} th,td{border:1px solid #ccc;padding:.4em .7em;text-align:left;vertical-align:top} th{background:#f1f1f3}
a{color:#0a58ca}
@media print{body{max-width:none;margin:0;font-size:11pt} pre,table{break-inside:avoid} h1,h2,h3{break-after:avoid} pre{white-space:pre-wrap}}
""" + fmt.get_style_defs(".code")


def build_html(source):
    text = source.read_text()
    text_for_html = re.sub(r"\]\((\d\d-[\w-]+)\.md\)", r"](\1.html)", text)
    md = markdown.Markdown(extensions=["tables", "fenced_code"])

    def block(m):
        lexer = Austral() if m[1] == "ada" else CLexer()
        return md.htmlStash.store(highlight(m[2], lexer, fmt))

    class Highlight(markdown.preprocessors.Preprocessor):
        def run(self, lines):
            return re.sub(r"(?ms)^```(ada|c)\n(.*?)^```$", block, "\n".join(lines)).split("\n")

    md.preprocessors.register(Highlight(md), "highlight", 27)
    body = md.convert(text_for_html)
    title = html.escape(text.splitlines()[0].lstrip("# "))
    source.with_suffix(".html").write_text(
        f'<!DOCTYPE html>\n<html lang="en"><head><meta charset="utf-8">'
        f'<meta name="viewport" content="width=device-width,initial-scale=1"><title>{title}</title>'
        f"<style>{CSS}</style></head><body>\n{body}\n</body></html>\n")


def write_code(source):
    """Save each marked block of NN-name.md under code/NN-name/."""
    folder = HERE / "code" / source.stem
    seen = set()
    blocks = re.findall(r"(?ms)^<!-- file: (\w+\.au[mi]) -->\n```ada\n(.*?)^```$", source.read_text())
    for name, code in blocks:
        # a later program with the same file name goes in a folder of its own
        target = folder / "second" / name if name in seen else folder / name
        seen.add(name)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(code)


def check(sources):
    """Compile each complete program (an ada block marked with its file name)."""
    failures = count = 0
    with tempfile.TemporaryDirectory() as tmp:
        work = pathlib.Path(tmp)
        library = [f"{ROOT}/standard/src/{m}.aui,{ROOT}/standard/src/{m}.aum" for m in LIBRARY]
        interfaces = {}
        for source in sources:
            # The comment above a block names the file it is saved as.
            blocks = re.findall(r"(?ms)^<!-- file: (\w+)\.(au[mi]) -->\n```ada\n(.*?)^```$",
                                source.read_text())
            for name, kind, code in blocks:
                if kind == "aui":
                    interfaces[name] = code
                    continue
                (work / f"{name}.aum").write_text(code)
                files = f"{name}.aum"
                if name in interfaces:
                    (work / f"{name}.aui").write_text(interfaces[name])
                    files = f"{name}.aui,{files}"
                units = list(library)
                # A module the program imports from an earlier block, such as Shell.
                units += [f"{m}.aui,{m}.aum" for m in re.findall(r"(?m)^import (\w+) ", code)
                          if (work / f"{m}.aum").exists()]
                command = [str(ROOT / "austral-c"), "compile", *units, files]
                if "function main(" in code:
                    command += [f"--entrypoint={name}:main", f"--output={name}"]
                else:
                    continue  # a library module: compiled with whatever imports it
                count += 1
                result = subprocess.run(command, cwd=work, capture_output=True, text=True)
                if result.returncode:
                    failures += 1
                    print(f"{source.name}: {name} failed:\n{result.stdout}{result.stderr}")
    print(f"{count} programs compiled, {failures} failed")
    return failures


sources = sorted(HERE.glob("[0-9][0-9]-*.md"))
for source in sources:
    build_html(source)
    write_code(source)
    print("wrote", source.with_suffix(".html").name)
if "--check" in sys.argv[1:]:
    sys.exit(1 if check(sources) else 0)
