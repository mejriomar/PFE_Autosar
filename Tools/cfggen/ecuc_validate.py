#!/usr/bin/env python3
"""Check an ARXML configuration against the official ECUC parameter definitions.

    python ecuc_validate.py config.arxml AUTOSAR_CP_MOD_ECUConfigurationParameters.arxml

Checks, for every value under /AUTOSAR/EcucDefs: the definition exists and has the right
DEST, the value sits under the right parent, enumeration literals, integer/float ranges,
booleans, and the lower/upper multiplicities of every parameter, reference and container
(a parameter with a default value may be omitted). Vendor definitions (/Sujet1/...) are
not checked. This is a definition check, NOT an XSD validation.
Exit code: 0 = no finding, 1 = findings, 2 = I/O error.
"""
import sys
import xml.etree.ElementTree as ET

NS = "{http://autosar.org/schema/r4.0}"
OFFICIAL = "/AUTOSAR/EcucDefs/"
CONTAINER_TAGS = ("ECUC-PARAM-CONF-CONTAINER-DEF", "ECUC-CHOICE-CONTAINER-DEF")
VALUE_DEST = {"ECUC-INTEGER-PARAM-DEF": "int", "ECUC-BOOLEAN-PARAM-DEF": "bool",
              "ECUC-FLOAT-PARAM-DEF": "float", "ECUC-ENUMERATION-PARAM-DEF": "enum",
              "ECUC-FUNCTION-NAME-DEF": "text", "ECUC-STRING-PARAM-DEF": "text",
              "ECUC-REFERENCE-DEF": "ref"}


def _t(e, tag):
    x = e.find(NS + tag)
    return x.text.strip() if x is not None and x.text else None


def _local(tag):
    return tag.rsplit("}", 1)[-1]


class Def:
    def __init__(self, e, path, parent):
        self.tag, self.path, self.parent = _local(e.tag), path, parent
        self.lo = int(_t(e, "LOWER-MULTIPLICITY") or 1)
        self.up = None if _t(e, "UPPER-MULTIPLICITY-INFINITE") == "true" else int(_t(e, "UPPER-MULTIPLICITY") or 1)
        self.min, self.max, self.default = _t(e, "MIN"), _t(e, "MAX"), _t(e, "DEFAULT-VALUE")
        self.lits = {_t(x, "SHORT-NAME") for x in e.iter(NS + "ECUC-ENUMERATION-LITERAL-DEF")}
        self.children = {}


def load_defs(path, modules):
    root = ET.parse(path).getroot()
    table = {}

    def walk(e, d):
        for ch in e:
            tag = _local(ch.tag)
            if tag in ("CONTAINERS", "SUB-CONTAINERS", "PARAMETERS", "REFERENCES", "CHOICES"):
                walk(ch, d)
            elif tag.startswith("ECUC-") and tag.endswith("-DEF") and _t(ch, "SHORT-NAME"):
                if "LITERAL" in tag:
                    continue
                nm = _t(ch, "SHORT-NAME")
                c = Def(ch, f"{d.path}/{nm}", d)
                d.children[nm] = c
                table[c.path] = c
                if tag in CONTAINER_TAGS:
                    walk(ch, c)

    for m in root.iter(NS + "ECUC-MODULE-DEF"):
        nm = _t(m, "SHORT-NAME")
        if nm in modules:
            d = Def(m, OFFICIAL + nm, None)
            table[d.path] = d
            walk(m, d)
    return table


def _num(text):
    return float("inf") if text == "INF" else float(text)


def validate(arxml_path, defs_path):
    root = ET.parse(arxml_path).getroot()
    mods = list(root.iter(NS + "ECUC-MODULE-CONFIGURATION-VALUES"))
    names = {_t(m, "DEFINITION-REF").rsplit("/", 1)[-1] for m in mods}
    table = load_defs(defs_path, names)
    out = []

    def err(where, msg):
        out.append(f"{where}: {msg}")

    def check_value(where, d, e):
        dest = e.find(NS + "DEFINITION-REF").get("DEST")
        if dest != d.tag:
            err(where, f"DEST {dest} but the definition is {d.tag}")
        v = e.find(NS + "VALUE")
        text = (v.text or "").strip() if v is not None else ""
        kind = VALUE_DEST.get(d.tag)
        try:
            if kind == "int":
                n = int(text, 0)
                if (d.min and n < int(d.min)) or (d.max and n > int(d.max)):
                    err(where, f"{n} outside [{d.min}, {d.max}]")
            elif kind == "float":
                n = float(text)
                if (d.min and n < _num(d.min)) or (d.max and n > _num(d.max)):
                    err(where, f"{n} outside [{d.min}, {d.max}]")
            elif kind == "bool" and text not in ("true", "false", "0", "1"):
                err(where, f"'{text}' is not a boolean")
            elif kind == "enum" and text not in d.lits:
                err(where, f"'{text}' is not one of {sorted(d.lits)}")
        except ValueError:
            err(where, f"'{text}' is not a valid {kind}")

    def check_container(where, d, node):
        counts = {}
        for sect, valtag in (("PARAMETER-VALUES", None), ("REFERENCE-VALUES", None)):
            s = node.find(NS + sect)
            for e in (s if s is not None else []):
                ref = _t(e, "DEFINITION-REF")
                if not ref.startswith(OFFICIAL):
                    continue                      # vendor parameter
                c = table.get(ref)
                w = f"{where}/{ref.rsplit('/', 1)[-1]}"
                if c is None or c.parent is not d:
                    err(w, f"not a parameter of {d.path}")
                    continue
                counts[c.path] = counts.get(c.path, 0) + 1
                if sect == "PARAMETER-VALUES":
                    check_value(w, c, e)
        s = node.find(NS + "SUB-CONTAINERS")
        for sub in (s if s is not None else []):
            ref = _t(sub, "DEFINITION-REF")
            if not ref.startswith(OFFICIAL):
                continue
            c = table.get(ref)
            w = f"{where}/{_t(sub, 'SHORT-NAME')}"
            if c is None or c.parent is not d:
                err(w, f"not a sub-container of {d.path}")
                continue
            counts[c.path] = counts.get(c.path, 0) + 1
            if sub.find(NS + "DEFINITION-REF").get("DEST") != c.tag:
                err(w, "DEST does not match the container definition")
            check_container(w, c, sub)
        check_counts(where, d, counts)

    def check_counts(where, d, counts):
        if d.tag == "ECUC-CHOICE-CONTAINER-DEF":
            if sum(counts.values()) != 1:
                err(where, "a choice container needs exactly one choice")
            return
        for c in d.children.values():
            n = counts.get(c.path, 0)
            if n == 0 and c.default is not None:
                continue
            if n < c.lo or (c.up is not None and n > c.up):
                err(where, f"{c.path.rsplit('/', 1)[-1]}: {n} found, multiplicity "
                           f"{c.lo}..{'*' if c.up is None else c.up}")

    for m in mods:
        ref = _t(m, "DEFINITION-REF")
        d = table.get(ref)
        mname = _t(m, "SHORT-NAME")
        if d is None:
            err(mname, f"unknown module definition {ref}")
            continue
        counts = {}
        cont = m.find(NS + "CONTAINERS")
        for c in (cont if cont is not None else []):
            cref = _t(c, "DEFINITION-REF")
            cd = table.get(cref)
            w = f"{mname}/{_t(c, 'SHORT-NAME')}"
            if cd is None or cd.parent is not d:
                err(w, f"not a container of {d.path}")
                continue
            counts[cd.path] = counts.get(cd.path, 0) + 1
            check_container(w, cd, c)
        check_counts(mname, d, counts)
    return out


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if len(argv) != 2:
        print(__doc__)
        return 2
    try:
        findings = validate(argv[0], argv[1])
    except (OSError, ET.ParseError) as exc:
        print(f"ERROR[IO] {exc}", file=sys.stderr)
        return 2
    for f in findings:
        print("FINDING", f)
    print(f"ecuc_validate: {len(findings)} finding(s)")
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
