#!/usr/bin/env python3
"""Prepares the Doxygen XML for moxygen.

Moxygen only knows the standard member sections of a class (public-func,
public-attrib, ...). Members that are collected in a named group with
@name ... @{ ... @} end up in a "user-defined" section, which it skips. This
script copies the XML directory and

  - moves the members of every user-defined section into the matching standard
    section,
  - drops members without a doc comment in the header (constructors, wiring
    pointers, internal helpers), so that the reference only shows what the
    headers document,
  - drops base and derived class references, so that moxygen adds neither a
    "List of all members" nor "Inherited from" tables to the class pages,
  - lists the overloads of a function together, even if the header separates
    them (moxygen takes the order of the members from index.xml, so the index
    is reordered, too),
  - drops unnamed nested structs and unions from the index,
  - lists the members of a section in the order of the header (Doxygen puts
    the members of a member group first),
  - corrects the locations of the members declared in PeddleInterface.h. The
    file is inlined into Peddle.h by inline_interface.py, which shifts the
    line numbers.

Usage: prepare_xml.py <input-xml-dir> <output-xml-dir>
"""
import re, shutil, sys
import xml.etree.ElementTree as ET
from pathlib import Path

SUFFIX = {"function": "func", "variable": "attrib", "typedef": "type",
          "enum": "type", "friend": "friend"}

def section_kind(member):
    kind = SUFFIX.get(member.get("kind"), "func")
    prot = member.get("prot", "public")
    if kind == "friend":
        return "friend"
    static = "static-" if member.get("static") == "yes" and kind in ("func", "attrib") else ""
    return f"{prot}-{static}{kind}"

def documented(member):
    for tag in ("briefdescription", "detaileddescription"):
        node = member.find(tag)
        if node is not None and "".join(node.itertext()).strip():
            return True
    return False

def drop_undocumented(compound):
    for section in compound.findall("sectiondef"):
        for member in section.findall("memberdef"):
            if member.get("kind") in ("function", "variable", "typedef", "friend") \
                    and not documented(member):
                section.remove(member)
        if not section.findall("memberdef"):
            compound.remove(section)

def group_by_name(parent, tag):
    """Sorts the children with the given tag by the first occurrence of their name."""
    children = parent.findall(tag)
    order = {}
    for child in children:
        order.setdefault(child.findtext("name"), len(order))
    children.sort(key=lambda c: order[c.findtext("name")])  # stable
    for child in parent.findall(tag):
        parent.remove(child)
    parent.extend(children)

HEADERS = Path(__file__).parent / "../Peddle"

def interface_location():
    """Returns the line of the include directive in Peddle.h and the length of PeddleInterface.h."""
    lines = (HEADERS / "Peddle.h").read_text().split("\n")
    include = next(i + 1 for i, l in enumerate(lines) if '#include "PeddleInterface.h"' in l)
    length = len((HEADERS / "PeddleInterface.h").read_text().split("\n"))
    return include, length

def fix_location(member, include, length):
    location = member.find("location")
    if location is None or not location.get("file", "").endswith("Peddle.h"):
        return
    for attr, file in (("line", "file"), ("bodystart", "bodyfile")):
        if location.get(attr) is None:
            continue
        line = int(location.get(attr))
        if include <= line < include + length:
            location.set(attr, str(line - include + 1))
            location.set(file, location.get(file).replace("Peddle.h", "PeddleInterface.h"))
        elif line >= include + length:
            location.set(attr, str(line - length + 1))

def header_order(section, include):
    def key(member):
        location = member.find("location")
        if location is None:
            return 0
        line = int(location.get("line", 0))
        # Doxygen reports some members of the inlined file with their original location
        return include + line if location.get("file", "").endswith("PeddleInterface.h") else line
    members = section.findall("memberdef")
    members.sort(key=key)
    for member in section.findall("memberdef"):
        section.remove(member)
    section.extend(members)

def flatten(path):
    tree = ET.parse(path)
    for compound in tree.getroot().iter("compounddef"):
        for tag in ("basecompoundref", "derivedcompoundref"):
            for ref in compound.findall(tag):
                compound.remove(ref)
        drop_undocumented(compound)
        sections = list(compound.findall("sectiondef"))
        targets = {s.get("kind"): s for s in sections if s.get("kind") != "user-defined"}
        for section in [s for s in sections if s.get("kind") == "user-defined"]:
            for member in section.findall("memberdef"):
                kind = section_kind(member)
                if kind not in targets:
                    new = ET.Element("sectiondef", kind=kind)
                    compound.insert(list(compound).index(section), new)
                    targets[kind] = new
                targets[kind].append(member)
            compound.remove(section)
        include, length = interface_location()
        for section in compound.findall("sectiondef"):
            header_order(section, include)
            for member in section.findall("memberdef"):
                fix_location(member, include, length)
            group_by_name(section, "memberdef")
    tree.write(path, encoding="utf-8", xml_declaration=True)

def order_like_compound(dst, compound):
    """Sorts the members of an index entry like the members of the compound file."""
    path = Path(dst) / f"{compound.get('refid')}.xml"
    if not path.exists():
        return
    position = {m.get("id"): i for i, m in enumerate(ET.parse(path).getroot().iter("memberdef"))}
    members = compound.findall("member")
    members.sort(key=lambda m: position.get(m.get("refid"), len(position)))
    for member in compound.findall("member"):
        compound.remove(member)
    compound.extend(members)

def tidy_index(dst):
    path = Path(dst) / "index.xml"
    tree = ET.parse(path)
    root = tree.getroot()
    for compound in root.findall("compound"):
        if "[" in (compound.findtext("name") or ""):
            root.remove(compound)
        else:
            order_like_compound(dst, compound)
            group_by_name(compound, "member")
    tree.write(path, encoding="utf-8", xml_declaration=True)

def main(src, dst):
    shutil.rmtree(dst, ignore_errors=True)
    shutil.copytree(src, dst)
    for path in Path(dst).glob("*.xml"):
        if path.name.startswith(("class", "struct", "union")):
            flatten(path)
    tidy_index(dst)

if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
