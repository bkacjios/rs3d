#!/usr/bin/env python3
"""Make the standalone build's data object from an original ROGUE SQUADRON.EXE.

    tools/make_image.py ORIGINAL.exe SRC_DIR OUT.S [elf|elf64|macho64|pe64]

OUT.S defines `re_image` (src/re/hook.h): the original .rdata, .data and the zeroed variables behind it, in one piece,
as long as they are not C variables yet (RE_VAR_DEF, RE_VAR_DATA: nothing may use those here). Every pointer in it (found through the original's relocation table) is
written as a symbol, so the linker can put it anywhere:

    to data        re_image + offset
    to a function  re_fn_0xADDR, our function (RE_HOOK, RE_LIB)
    to the original C library's internals  0xC0000000 + address: nothing uses them; following one is an access violation

The import slots are zero: the source calls those functions by name (RE_IMPORT). The resources (icon, dialog, version)
go into .rsrc. With "elf" the object is for the native Linux build: plain symbol names, and instead of the
resources only the icon, as `re_icon` (32x32 RGBA). "elf64" is the same for RE_64: each pointer is the distance
from re_image, in 32 bits (RE_IMAGE_PTR). "pe64" is that for 64-bit Windows and "macho64" for a Mac, where C names have an underscore in front. The bytes are in OUT.bin next to OUT.S; both hold copyrighted game data: do not publish them.
With "none" for ORIGINAL.exe the program holds nothing of the original, and no original is needed to build it: the data is zeros, but
for the pointers. It reads the rest from the player's EXE when it starts (src/sdl/find_game.c). Where the pointers are comes from
image_layout.txt, which has addresses only. "layout" in place of elf... writes that file (OUT.S) from an original.
Requires: python3 -m pip install pefile (not with "none").
"""
import glob
import os
import re
import struct
import sys
import zlib

import own_icon

try:
    import pefile

    import exe_icon
except ImportError:
    pefile = None

TIMESTAMP = 0x3777F753   # v1.0 CD, update 1.2, GOG and Steam
BASE, START, END = 0x400000, 0x5BF000, 0x7E0274


LAYOUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "image_layout.txt")


class Layout:
    """The original's data without its bytes: where the pointers and the import slots are."""

    def __init__(self, pe=None):
        self.pointers, self.imports = [], []        # (address, what it points to); addresses
        if not pe:
            with open(LAYOUT) as f:
                for line in f:
                    word = line.split("#")[0].split()
                    if word and word[0] == "end":
                        self.end = int(word[1], 16)
                    elif word and word[0] == "crc":
                        self.crc = int(word[1], 16)
                    elif word and word[0] == "import":
                        self.imports.append(int(word[1], 16))
                    elif word:
                        self.pointers.append((int(word[0], 16), int(word[1], 16)))
            return
        image = bytearray(pe.get_memory_mapped_image())
        data = next(s for s in pe.sections if s.Name.rstrip(b"\0") == b".data")
        self.end = BASE + data.VirtualAddress + data.SizeOfRawData
        for block in pe.DIRECTORY_ENTRY_BASERELOC:
            for e in block.entries:
                at = BASE + e.rva
                if e.type != pefile.RELOCATION_TYPE["IMAGE_REL_BASED_HIGHLOW"] or at < START:
                    continue
                if not START <= at < self.end:
                    sys.exit("relocation at %#x outside the data" % at)
                self.pointers.append((at, struct.unpack_from("<I", image, e.rva)[0]))
        for dll in pe.DIRECTORY_ENTRY_IMPORT:       # the source calls these by name (RE_IMPORT)
            self.imports += [i.address for i in dll.imports]
        for at in [at for at, _ in self.pointers] + self.imports:
            image[at - BASE:at - BASE + 4] = bytes(4)
        self.crc = zlib.crc32(image[START - BASE:self.end - BASE])

    def write(self, out):
        with open(out, "w") as f:
            f.write("# The original's data (.rdata, .data): addresses only, made by make_image.py ORIGINAL.exe - image_layout.txt layout\n"
                    "# end: behind the last byte the file has; crc: CRC-32 of the data with zeros for everything listed here;\n"
                    "# import: an import slot; all others: address of a pointer, what it points to\n")
            f.write("end %06X\ncrc %08X\n" % (self.end, self.crc))
            f.writelines("import %06X\n" % a for a in self.imports)
            f.writelines("%06X %06X\n" % p for p in self.pointers)


def main():
    macho = sys.argv[4:] == ["macho64"]
    elf = macho or sys.argv[4:] in (["elf"], ["elf64"])     # for src/linux
    c = "" if elf and not macho or sys.argv[4:] == ["pe64"] else "_"                     # in front of the names of C variables
    base = "-re_image" if sys.argv[4:] in (["elf64"], ["macho64"], ["pe64"]) else ""
    if len(sys.argv) != (5 if elf or sys.argv[4:] in (["pe64"], ["layout"]) else 4):
        sys.exit(__doc__)
    original, src, out = sys.argv[1:4]
    none = original == "none"
    if not none and not pefile:
        sys.exit("needs pefile: python3 -m pip install pefile")
    if not none and not os.path.exists(original):
        sys.exit("%s not found: give the path of your ROGUE SQUADRON.EXE (-DRE_ORIGINAL_EXE=...)" % original)
    pe = None if none else pefile.PE(original)
    if pe and (pe.FILE_HEADER.TimeDateStamp != TIMESTAMP or pe.OPTIONAL_HEADER.ImageBase != BASE):
        sys.exit("%s is not the supported ROGUE SQUADRON.EXE (1.2, timestamp %#x)" % (original, TIMESTAMP))
    layout = Layout(pe)
    if sys.argv[4:] == ["layout"]:
        layout.write(out)
        return
    functions = set()
    moved, uses = [], []                        # C variables of their own (RE_VAR_DEF); addresses the source reads here
    for f in glob.glob(os.path.join(src, "**", "*.[ch]"), recursive=True):
        with open(f, encoding="utf-8", errors="replace") as h:
            text = re.sub(r"//.*", "", h.read())
        functions.update(int(a, 16) for a in re.findall(r"\bRE_(?:HOOK|LIB)\(0x([0-9A-F]{8}),", text))
        moved += [(int(a, 16), int(a, 16) + int(n, 0), v) for a, n, v in
                  re.findall(r"^RE_VAR_(?:DEF|DATA)\(0x([0-9A-F]{8}), (\w+), .*, (\w+)(?:\);|,$)", text, re.M)]
        # any number that is such an address, however it is written, but for RE_VAR's own lines and RE_IMAGE
        rest = re.sub(r"^RE_VAR(?:_DEF|_DATA)?\([^\n]*|\bRE_IMAGE\(0x\w+|/\*.*?\*/", "", text, flags=re.M | re.S)
        uses += [(int(a, 16), f) for a in re.findall(r"\b0x0*([5-7][0-9A-Fa-f]{5})\b", rest)]
    for start, end, name in moved:
        for a, f in uses:
            if start <= a < end:
                sys.exit("%s uses %#x, which is part of the variable %s (RE_VAR_DEF)" % (f, a, name))

    raw_end = layout.end
    words = {}                                  # address of a 32 bit word -> what the assembler writes there
    count = {"data": 0, "function": 0, "C library": 0}
    for at, to in layout.pointers:
        if START <= to <= END:
            words[at] = "re_image+%#x%s" % (to - START, base)
            for start, end, name in moved:
                if start <= to < end:           # a table of the original's leads to a C variable
                    if any(a <= at < b for a, b, _ in moved):   # a link inside the variables' old places: dead data
                        break
                    if to != start:
                        sys.exit("pointer at %#x to %#x, inside the variable %s (RE_VAR_DEF)" % (at, to, name))
                    words[at] = c + name + base
            count["data"] += 1
        elif to in functions:
            words[at] = "re_fn_0x%08X%s" % (to, base)
            count["function"] += 1
        elif BASE + 0x1000 <= to < START:
            words[at] = "%#x" % (0xC0000000 + to)
            count["C library"] += 1
        else:
            sys.exit("pointer at %#x to %#x: not data, not code" % (at, to))
    for at in layout.imports:
        words[at] = "0"

    if none:
        lines = ["# Made by tools/make_image.py without an original EXE.",
                 ".section __DATA,__reimage" if macho else '.section .data.reimage, "aw", %progbits' if elf else '.section .reimage, "dw"',
                 ".balign 4096", ".globl re_image", "re_image:"]
        pos = START
        for at in sorted(words):
            lines += [".space %d" % (at - pos)] * (at > pos) + [".long " + words[at]]
            pos = at + 4
        lines += [".space %d" % (END - pos),
                  ".section __TEXT,__const" if macho else '.section .rodata.reimage, "a", %progbits' if elf else '.section .rdata, "dr"',
                  ".balign 4", ".globl re_image_words", "re_image_words:"]     # size, CRC-32, count, the places to leave alone
        lines += [".long %#x" % n for n in [raw_end - START, layout.crc, len(words)] + [at - START for at in sorted(words)]]
        if elf:
            lines += [".globl re_icon", "re_icon:", ".byte " + ",".join(map(str, own_icon.rgba(32)[2]))]
        if elf and not macho:
            lines.append('.section .note.GNU-stack, "", %progbits')
        with open(out, "w") as f:
            f.write("\n".join(lines) + "\n")
        print("%s: no original data, %s" % (out, ", ".join("%d %s pointers" % (n, k) for k, n in count.items())))
        return

    image = pe.get_memory_mapped_image()
    res = next(s for s in pe.sections if s.Name.rstrip(b"\0") == b".rsrc")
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
    lines = [("//" if macho else "#") + " Made by tools/make_image.py from an original EXE: copyrighted game data, do not publish.",
             ".section __DATA,__reimage" if macho else '.section .data.reimage, "aw", %progbits' if elf else '.section .reimage, "dw"',
             ".balign 4096", ".globl re_image", "re_image:"]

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
        lines += [".section __TEXT,__const" if macho else '.section .rodata.reicon, "a", %progbits', ".balign 4", ".globl re_icon", "re_icon:",
                  '.incbin "%s", %d, %d' % (binary, len(body) + len(rbody), len(icon))]
        if not macho:
            lines.append('.section .note.GNU-stack, "", %progbits')
    else:
        lines += ['.section .rsrc, "dw"', ".balign 4", "re_rsrc:"]
        emit(res.VirtualAddress, len(rbody), {a: ".rva re_rsrc+%#x" % o for a, o in rwords.items()}, len(body))
    with open(out, "w") as f:
        f.write("\n".join(lines) + "\n")
    print("%s: %d bytes of original data, %s" % (out, END - START, ", ".join("%d %s pointers" % (n, k) for k, n in count.items())))


main()
