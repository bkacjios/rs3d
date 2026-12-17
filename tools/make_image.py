#!/usr/bin/env python3
"""Make the standalone build's data object from an original ROGUE SQUADRON.EXE.

    tools/make_image.py ORIGINAL.exe SRC_DIR OUT.S [elf]

OUT.S defines `re_image` (src/re/hook.h): the original .rdata, .data and the zeroed variables behind it, in one piece,
as long as they are not C variables yet. Every pointer in it (found through the original's relocation table) is
written as a symbol, so the linker can put it anywhere:

    to data        re_image + offset
    to a function  re_fn_0xADDR, our function (RE_HOOK, RE_LIB)
    to the original C library's internals  0xC0000000 + address: nothing uses them; following one is an access violation

The import slots that the source reads by address hold the imported functions. The resources (icon, dialog, version)
go into .rsrc. With "elf" the object is for the native Linux build: plain symbol names, and instead of the
resources only the icon, as `re_icon` (32x32 RGBA). The bytes are in OUT.bin next to OUT.S; both hold copyrighted game data: do not publish them.
Requires: python3 -m pip install pefile.
"""
import glob
import os
import re
import struct
import sys

import pefile

import exe_icon

TIMESTAMP = 0x3777F753   # v1.0 CD, update 1.2, GOG and Steam
BASE, START, END = 0x400000, 0x5BF000, 0x7E0274
# import slots read by address: the symbol of each function (cmake/iforce2.def names those of IFORCE2.dll)
IMPORTS = {
    "StringFromGUID2": "_StringFromGUID2@12", "timeKillEvent": "_timeKillEvent@4", "timeSetEvent": "_timeSetEvent@20",
    "timeGetTime": "_timeGetTime@0", "timeEndPeriod": "_timeEndPeriod@4", "timeBeginPeriod": "_timeBeginPeriod@4",
    "_IFCreateEffects@12": "__IFCreateEffects@12", "_IFReleaseEffects@8": "__IFReleaseEffects@8",
    "_IFReleaseProject@4": "__IFReleaseProject@4", "_IFLoadProjectFile@8": "__IFLoadProjectFile@8",
}


def main():
    elf = sys.argv[4:] == ["elf"]
    if len(sys.argv) != (5 if elf else 4):
        sys.exit(__doc__)
    original, src, out = sys.argv[1:4]
    if not os.path.exists(original):
        sys.exit("%s not found: give the path of your ROGUE SQUADRON.EXE (-DRE_ORIGINAL_EXE=...)" % original)
    pe = pefile.PE(original)
    if pe.FILE_HEADER.TimeDateStamp != TIMESTAMP or pe.OPTIONAL_HEADER.ImageBase != BASE:
        sys.exit("%s is not the supported ROGUE SQUADRON.EXE (1.2, timestamp %#x)" % (original, TIMESTAMP))
    functions = set()
    for f in glob.glob(os.path.join(src, "**", "*.[ch]"), recursive=True):
        with open(f, encoding="utf-8", errors="replace") as h:
            functions.update(int(a, 16) for a in re.findall(r"\bRE_(?:HOOK|LIB)\(0x([0-9A-F]{8}),", re.sub(r"//.*", "", h.read())))

    image = bytearray(pe.get_memory_mapped_image())
    sec = {s.Name.rstrip(b"\0").decode(): s for s in pe.sections}
    res = sec[".rsrc"]
    raw_end = BASE + sec[".data"].VirtualAddress + sec[".data"].SizeOfRawData
    words = {}                                  # address of a 32 bit word -> what the assembler writes there
    count = {"data": 0, "function": 0, "C library": 0}
    for block in pe.DIRECTORY_ENTRY_BASERELOC:
        for e in block.entries:
            at = BASE + e.rva
            if e.type != pefile.RELOCATION_TYPE["IMAGE_REL_BASED_HIGHLOW"] or at < START:
                continue
            if not START <= at < raw_end:
                sys.exit("relocation at %#x outside the data" % at)
            to = struct.unpack_from("<I", image, e.rva)[0]
            if START <= to <= END:
                words[at] = "re_image+%#x" % (to - START)
                count["data"] += 1
            elif to in functions:
                words[at] = "re_fn_0x%08X" % to
                count["function"] += 1
            elif BASE + 0x1000 <= to < START:
                words[at] = "%#x" % (0xC0000000 + to)
                count["C library"] += 1
            else:
                sys.exit("pointer at %#x to %#x: not data, not code" % (at, to))
    used = set()
    for dll in pe.DIRECTORY_ENTRY_IMPORT:
        for i in dll.imports:
            name = (i.name or b"").decode()
            symbol = IMPORTS.get(name, "0")
            words[i.address] = symbol[1:].split("@")[0] if elf and name in IMPORTS else symbol
            used.add(name)
    if set(IMPORTS) - used:
        sys.exit("no import of %s" % ", ".join(sorted(set(IMPORTS) - used)))

    rwords = {}                                 # .rsrc: the resources' addresses are relative to the image base

    def walk(d):
        for e in d.entries:
            if hasattr(e, "directory"):
                walk(e.directory)
            else:
                s = e.data.struct
                rwords[pe.get_rva_from_offset(s.get_file_offset())] = s.OffsetToData - res.VirtualAddress
    walk(pe.DIRECTORY_ENTRY_RESOURCE)

    binary = os.path.splitext(out)[0] + ".bin"
    body = image[START - BASE:raw_end - BASE]
    rbody = image[res.VirtualAddress:res.VirtualAddress + res.Misc_VirtualSize]
    with open(binary, "wb") as f:
        f.write(body + rbody)
        if elf:
            w, h, icon = exe_icon.rgba(pe)
            if (w, h) != (32, 32):
                sys.exit("the icon is %dx%d" % (w, h))
            f.write(icon)
    lines = ["# Made by tools/make_image.py from an original EXE: copyrighted game data, do not publish.",
             '.section .data.reimage, "aw", @progbits' if elf else '.section .reimage, "dw"', ".balign 4096", ".globl re_image", "re_image:"]

    def emit(start, size, patches, skip):
        pos = 0
        for at in sorted(patches):
            if at - start > pos:
                lines.append('.incbin "%s", %d, %d' % (binary, skip + pos, at - start - pos))
            elif at - start < pos:
                sys.exit("overlapping pointers at %#x" % at)
            lines.append(patches[at])
            pos = at - start + 4
        if pos < size:
            lines.append('.incbin "%s", %d, %d' % (binary, skip + pos, size - pos))
    emit(START, len(body), {a: ".long " + w for a, w in words.items()}, 0)
    lines.append(".skip %d" % (END - raw_end))
    if elf:
        lines += ['.section .rodata.reicon, "a", @progbits', ".balign 4", ".globl re_icon", "re_icon:",
                  '.incbin "%s", %d, %d' % (binary, len(body) + len(rbody), len(icon))]
        lines.append('.section .note.GNU-stack, "", @progbits')
    else:
        lines += ['.section .rsrc, "dw"', ".balign 4", "re_rsrc:"]
        emit(res.VirtualAddress, len(rbody), {a: ".rva re_rsrc+%#x" % o for a, o in rwords.items()}, len(body))
    with open(out, "w") as f:
        f.write("\n".join(lines) + "\n")
    print("%s: %d bytes of original data, %s" % (out, END - START, ", ".join("%d %s pointers" % (n, k) for k, n in count.items())))


main()
