"""Minimal FHiCL reader for the GeoEff configuration files (no dependencies).

Supports the subset of FHiCL used by the GeoEff fcl files, with the same
include lookup as the C++ side (include/GeoEffConfig.h):

* ``key: value`` pairs, tables ``{ ... }``, sequences ``[ ... ]``
  (commas optional at the end),
* numbers, ``"strings"`` / ``'strings'`` / unquoted words, ``true`` / ``false``, ``@nil``,
* ``#`` and ``//`` comments (quotes are not allowed inside comments, because
  fhiclcpp-simple cannot handle them),
* ``#include "file.fcl"`` (looked up in the directory of the including file,
  then ``$FHICL_FILE_PATH``, then ``<GeoEff>/fcl``),
* ``BEGIN_PROLOG`` / ``END_PROLOG``,
* ``@local::a.b`` references and ``@table::a.b`` splicing inside tables,
* later definitions override earlier ones; dotted keys (``a.b: 1``) set
  nested values.

Anything else raises FclError instead of being guessed at.

Command line::

    python3 app/geoeff_fcl.py file.fcl                # print as JSON
    python3 app/geoeff_fcl.py --get step3.data_files file.fcl
"""

import copy
import json
import os
import re
import sys

GEOEFF_FCL_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "fcl")


class FclError(Exception):
    pass


_TOKEN_RE = re.compile(r"""
    (?P<ws>\s+)
  | (?P<string>"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*')
  | (?P<ref>@(?:local|table)::[A-Za-z_][A-Za-z0-9_.\[\]]*)
  | (?P<nil>@nil\b)
  | (?P<punct>[{}\[\]:,])
  | (?P<number>[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?(?![A-Za-z0-9_.]))
  | (?P<name>[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)*)
""", re.VERBOSE)


def _find_include(name, including_dir):
    if os.path.isabs(name):
        return name
    dirs = [including_dir]
    dirs += [d for d in os.environ.get("FHICL_FILE_PATH", "").split(":") if d]
    dirs.append(GEOEFF_FCL_DIR)
    for d in dirs:
        candidate = os.path.join(d, name)
        if os.path.isfile(candidate):
            return candidate
    raise FclError("include file %r not found in %s" % (name, dirs))


def _strip_comment(line, where):
    """Remove a # or // comment (outside strings) from one line."""
    quote = None
    i = 0
    while i < len(line):
        c = line[i]
        if quote:
            if c == "\\":
                i += 1
            elif c == quote:
                quote = None
        elif c in "\"'":
            quote = c
        elif c == "#" or line.startswith("//", i):
            comment = line[i:]
            if "'" in comment or '"' in comment:
                raise FclError("%s: quotes are not allowed in comments "
                               "(fhiclcpp-simple cannot parse them): %s" % (where, comment.strip()))
            return line[:i]
        i += 1
    return line


def _read_lines(path, chain=()):
    """Return (text, origin) lines with includes expanded."""
    path = os.path.abspath(path)
    if path in chain:
        raise FclError("include loop: %s" % " -> ".join(chain + (path,)))
    out = []
    with open(path) as f:
        for lineno, raw in enumerate(f, 1):
            where = "%s:%d" % (path, lineno)
            m = re.match(r'#include\s+"([^"]+)"\s*$', raw.strip())
            if raw.startswith("#include"):
                if not m:
                    raise FclError("%s: malformed include: %s" % (where, raw.strip()))
                inc = _find_include(m.group(1), os.path.dirname(path))
                out.extend(_read_lines(inc, chain + (path,)))
                continue
            out.append((_strip_comment(raw.rstrip("\n"), where), where))
    return out


def _tokenize(lines):
    tokens = []
    for text, where in lines:
        stripped = text.strip()
        if stripped in ("BEGIN_PROLOG", "END_PROLOG"):
            tokens.append(("prolog", stripped, where))
            continue
        pos = 0
        while pos < len(text):
            m = _TOKEN_RE.match(text, pos)
            if not m:
                raise FclError("%s: cannot parse near %r" % (where, text[pos:pos + 30]))
            kind = m.lastgroup
            if kind != "ws":
                tokens.append((kind, m.group(kind), where))
            pos = m.end()
    return tokens


class _Parser:
    def __init__(self, tokens):
        self.tokens = tokens
        self.i = 0
        self.prolog = {}
        self.doc = {}

    def peek(self):
        return self.tokens[self.i] if self.i < len(self.tokens) else (None, None, "end of file")

    def take(self, kind=None, value=None):
        tok = self.peek()
        if tok[0] is None:
            raise FclError("unexpected end of file, expected %s" % (value or kind))
        if (kind and tok[0] != kind) or (value and tok[1] != value):
            raise FclError("%s: expected %s, got %r" % (tok[2], value or kind, tok[1]))
        self.i += 1
        return tok

    # -- references -----------------------------------------------------
    def lookup(self, dotted, where):
        for source in (self.doc, self.prolog):  # document takes precedence
            node = source
            try:
                for part in re.findall(r"[^.\[\]]+|\[\d+\]", dotted):
                    node = node[int(part[1:-1])] if part.startswith("[") else node[part]
                return copy.deepcopy(node)
            except (KeyError, IndexError, TypeError):
                continue
        raise FclError("%s: reference %r not found" % (where, dotted))

    # -- values ---------------------------------------------------------
    def value(self):
        kind, text, where = self.peek()
        if kind is None:
            raise FclError("unexpected end of file (unclosed '[' or '{'?)")
        if kind == "punct" and text == "{":
            return self.table()
        if kind == "punct" and text == "[":
            return self.sequence()
        self.i += 1
        if kind == "string":
            return bytes(text[1:-1], "utf-8").decode("unicode_escape")
        if kind == "number":
            return float(text) if re.search(r"[.eE]", text) else int(text)
        if kind == "nil":
            return None
        if kind == "name" and text in ("true", "false"):
            return text == "true"
        if kind == "name" and "." not in text:
            return text  # unquoted string, as in FHiCL (and fhicl-dump output)
        if kind == "ref" and text.startswith("@local::"):
            return self.lookup(text[len("@local::"):], where)
        raise FclError("%s: unsupported value %r" % (where, text))

    def sequence(self):
        self.take("punct", "[")
        out = []
        while not (self.peek()[0] == "punct" and self.peek()[1] == "]"):
            out.append(self.value())
            if self.peek()[0] == "punct" and self.peek()[1] == ",":
                self.take()
            elif not (self.peek()[0] == "punct" and self.peek()[1] == "]"):
                raise FclError("%s: expected ',' or ']'" % self.peek()[2])
        self.take("punct", "]")
        return out

    def table(self):
        self.take("punct", "{")
        out = {}
        self.assignments(out, closing="}")
        self.take("punct", "}")
        return out

    def assignments(self, target, closing=None):
        while True:
            kind, text, where = self.peek()
            if kind is None or (closing and kind == "punct" and text == closing):
                return
            if kind == "prolog":
                if closing:
                    raise FclError("%s: %s inside a table" % (where, text))
                self.take()
                target = self.prolog if text == "BEGIN_PROLOG" else self.doc
                continue
            if kind == "ref" and text.startswith("@table::"):
                self.take()
                spliced = self.lookup(text[len("@table::"):], where)
                if not isinstance(spliced, dict):
                    raise FclError("%s: @table:: needs a table" % where)
                target.update(spliced)
                continue
            key = self.take("name")[1]
            self.take("punct", ":")
            _set_dotted(target, key, self.value(), where)


def _set_dotted(target, key, value, where):
    parts = key.split(".")
    for part in parts[:-1]:
        node = target.setdefault(part, {})
        if not isinstance(node, dict):
            raise FclError("%s: %r is not a table" % (where, part))
        target = node
    target[parts[-1]] = value


def load(path):
    """Parse a FHiCL file and return the document as nested dicts/lists."""
    parser = _Parser(_tokenize(_read_lines(path)))
    parser.assignments(parser.doc)
    return parser.doc


class Config:
    """Read-only view with defaults and logging, mirroring geoeff::Config (C++)."""

    def __init__(self, path=None):
        self.path = path
        self.doc = load(path) if path else {}
        print("[GeoEff cfg] " + ("loaded %s" % path if path else "no --fcl given, using built-in defaults"))

    def has(self, key):
        node = self.doc
        for part in key.split("."):
            if not isinstance(node, dict) or part not in node:
                return False
            node = node[part]
        return True

    def get(self, key, default):
        if self.has(key):
            node = self.doc
            for part in key.split("."):
                node = node[part]
            value, note = node, ""
        else:
            value, note = default, "  (default)"
        print("[GeoEff cfg] %s = %s%s" % (key, json.dumps(value), note))
        return value


def _main(argv):
    import argparse
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("fcl")
    ap.add_argument("--get", metavar="KEY", help="print one (dotted) key; sequences one item per line")
    args = ap.parse_args(argv)
    try:
        doc = load(args.fcl)
        if args.get is None:
            print(json.dumps(doc, indent=2))
            return 0
        node = doc
        for part in args.get.split("."):
            node = node[part]
    except FclError as e:
        print("geoeff_fcl: %s" % e, file=sys.stderr)
        return 1
    except (KeyError, TypeError):
        print("geoeff_fcl: key %r not found in %s" % (args.get, args.fcl), file=sys.stderr)
        return 1
    if isinstance(node, list):
        for item in node:
            print(item if not isinstance(item, (dict, list)) else json.dumps(item))
    else:
        print(node if not isinstance(node, (dict, list)) else json.dumps(node))
    return 0


if __name__ == "__main__":
    sys.exit(_main(sys.argv[1:]))
