"""Makes the tables for runner.c: table.py ORIGINAL_EXE DLL OUT. Prototypes come from annotations/functions.tsv, the pairs of
original and replacement from the hook records in the DLL, how many bytes a function pops and its basic blocks from the code."""
import bisect, collections, glob, os, re, struct, subprocess, sys
import capstone, pefile
from capstone.x86 import *
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
exe_path, dll_path, out = sys.argv[1:4]
exe, dll = pefile.PE(exe_path), pefile.PE(dll_path)
TEXT, TEXT_END, CRT = 0x401000, 0x5BEF99, 0x59DC00
text = exe.get_data(TEXT - 0x400000, TEXT_END - TEXT)
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = True
md.skipdata = False


def split(a):
    r, d, cur = [], 0, ""
    for c in a:
        d += (c == "(") - (c == ")")
        if c == "," and d == 0:
            r.append(cur)
            cur = ""
        else:
            cur += c
    return [x.strip() for x in r + [cur] if x.strip() not in ("", "void")]


def kind(t):
    """p pointer, s string, i 32 bits, h 16, b 8, f float, d double, q 64 bits, . the rest of a variable list"""
    if t == "...":
        return "."
    if re.match(r"(const\s+)?char\s*(const\s*)?\*\s*(const\s*)?\w*$", t):
        return "s"
    if re.search(r"[*\[(]|Fn\b|\bLP\w+", t):
        return "p"
    w = re.sub(r"\b(const|struct|unsigned|signed|volatile)\b", "", t).split()
    w = w[0] if w else "int"
    return {"f32": "f", "float": "f", "double": "d", "f64": "d", "u8": "b", "s8": "b", "char": "b", "bool": "b", "BYTE": "b",
            "u16": "h", "s16": "h", "short": "h", "WORD": "h", "s64": "q", "u64": "q", "void": "v"}.get(w, "i")


protos = {}
for l in open(ROOT + "/annotations/functions.tsv"):
    p = l.rstrip("\n").split("\t")
    if l[0] == "#" or len(p) < 3:
        continue
    m = re.match(r"(.*?)\b(\w+)\s*\((.*)\)\s*$", p[2])
    conv = next((c for c in ("fastcall", "thiscall", "stdcall") if "__" + c in (m[1] if m else "") or "[__%s]" % c in "".join(p[3:])), "cdecl")
    ret = re.sub(r"__\w+", "", m[1]).strip() if m else "s32"
    protos[int(p[0], 16)] = (p[1], kind(ret + " x" if "*" not in ret else ret), conv, [kind(a) for a in split(m[3])] if m else None)

hooks = {}
for l in subprocess.check_output(["i686-w64-mingw32-nm", dll_path], text=True).split("\n"):
    p = l.split()
    if len(p) == 3 and re.match(r"_re_hook_\d+", p[2]):
        o, r, n, _ = struct.unpack("<4I", dll.get_data(int(p[0], 16) - dll.OPTIONAL_HEADER.ImageBase, 16))
        hooks[o] = (r, dll.get_string_at_rva(n - dll.OPTIONAL_HEADER.ImageBase).decode())


def dwarf_types():
    """address of a replacement -> kind of its result and arguments, from the debug information: the types the code really has"""
    from elftools.dwarf.dwarfinfo import DWARFInfo, DebugSectionDescriptor, DwarfConfig
    import inspect, io
    sec = {}
    for x in dll.sections:
        n = x.Name.rstrip(b"\0").decode()
        if n[0] == "/":
            o = dll.FILE_HEADER.PointerToSymbolTable + dll.FILE_HEADER.NumberOfSymbols * 18 + int(n[1:])
            n = dll.__data__[o:dll.__data__.find(b"\0", o)].decode()
        d = x.get_data()[:x.Misc_VirtualSize]
        sec[n] = DebugSectionDescriptor(io.BytesIO(d), n, x.PointerToRawData, len(d), 0)
    arg = {}
    for k in inspect.signature(DWARFInfo.__init__).parameters:
        if k.endswith("_sec"):
            arg[k] = sec.get("." + k[:-4])
    di = DWARFInfo(config=DwarfConfig(little_endian=True, machine_arch="x86", default_address_size=4), **arg)
    res = {}
    for cu in di.iter_CUs():
        memo = {}

        def k(d):
            if "DW_AT_type" not in d.attributes:
                return "v"
            t = d.get_DIE_from_attribute("DW_AT_type")
            if t.offset in memo:
                return memo[t.offset]
            tag = t.tag
            if tag in ("DW_TAG_typedef", "DW_TAG_const_type", "DW_TAG_volatile_type"):
                x = k(t)
            elif tag == "DW_TAG_pointer_type":
                x = "p"
                u = t
                while "DW_AT_type" in u.attributes:
                    u = u.get_DIE_from_attribute("DW_AT_type")
                    if u.tag == "DW_TAG_pointer_type":
                        break
                    if u.tag == "DW_TAG_base_type" and u.attributes["DW_AT_name"].value == b"char":
                        x = "s"
            elif tag in ("DW_TAG_base_type", "DW_TAG_enumeration_type"):
                n = t.attributes["DW_AT_byte_size"].value
                fl = tag == "DW_TAG_base_type" and t.attributes["DW_AT_encoding"].value == 4
                x = {4: "f", 8: "d"}.get(n, "?") if fl else {1: "b", 2: "h", 4: "i", 8: "q"}.get(n, "?")
            else:
                n = t.attributes["DW_AT_byte_size"].value if "DW_AT_byte_size" in t.attributes else 0
                x = "i" if n == 4 else "?"
            memo[t.offset] = x
            return x
        for d in cu.get_top_DIE().iter_children():
            if d.tag == "DW_TAG_subprogram" and "DW_AT_low_pc" in d.attributes:
                ks = [k(c) if c.tag == "DW_TAG_formal_parameter" else "." for c in d.iter_children() if c.tag in ("DW_TAG_formal_parameter", "DW_TAG_unspecified_parameters")]
                res[d.attributes["DW_AT_low_pc"].value] = (k(d), ks)
    return res


types = dwarf_types()
starts = sorted(set(protos) | set(hooks))


def u32(a):
    return struct.unpack_from("<I", text, a - TEXT)[0]


def walk(f):
    """blocks and popped bytes of the function at f"""
    end = starts[bisect.bisect_right(starts, f)] if f != starts[-1] else TEXT_END
    seen, leaders, todo, pops = set(), {f}, [f], None
    while todo:
        a = todo.pop()
        while f <= a < end and a not in seen:
            seen.add(a)
            i = next(md.disasm(text[a - TEXT:a - TEXT + 16], a), None)
            if i is None:
                break
            n = a + i.size
            if i.mnemonic.startswith("ret"):
                pops = i.operands[0].imm if i.operands else 0
                break
            if i.mnemonic[0] == "j" or i.mnemonic.startswith("loop"):
                o = i.operands[0]
                if o.type == X86_OP_IMM:
                    if f <= o.imm < end:
                        leaders.add(o.imm)
                        todo.append(o.imm)
                elif o.type == X86_OP_MEM and o.mem.scale == 4 and TEXT <= o.mem.disp < TEXT_END:
                    t = o.mem.disp
                    while t + 4 <= TEXT_END and f <= u32(t) < end and t not in seen:
                        leaders.add(u32(t))
                        todo.append(u32(t))
                        t += 4
                if i.mnemonic == "jmp":
                    break
                leaders.add(n)
            a = n
    return sorted(leaders & seen), pops


def locate(conv, args):
    """where each argument is: c ecx, d edx, or its offset on the stack; and the size of the stack part"""
    r, off, regs = [], 0, {"fastcall": ["c", "d"], "thiscall": ["c"]}.get(conv, [])[:]
    for k in args:
        if k == ".":
            break
        if regs and k in "psihb":
            r.append(k + regs.pop(0))
        else:
            r.append(k + str(off))
            off += 8 if k in "dq" else 4
    return r, off


pops_of = {}
for lib in glob.glob("/usr/i686-w64-mingw32/lib/lib*.a"):
    if os.path.basename(lib)[3:-2] in ("kernel32", "user32", "gdi32", "advapi32", "winmm", "ddraw", "dinput", "dsound", "ole32", "oleaut32", "shell32", "comdlg32", "comctl32", "version", "dplayx", "avifil32", "msacm32", "msvfw32", "wsock32", "dxguid", "uuid"):
        for m in re.finditer(r"T _(\w+)@(\d+)$", subprocess.run(["i686-w64-mingw32-nm", lib], capture_output=True, text=True).stdout, re.M):
            pops_of.setdefault(m[1], int(m[2]))
imports = collections.OrderedDict()
slots = []
for pe in (exe, dll):
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            n = i.name.decode() if i.name else "%s_%d" % (d.dll.decode().split(".")[0], i.ordinal)
            imports.setdefault(n, len(imports))
            slots.append((i.address, n))
bad = 0
with open(out, "w") as o:
    for a in starts:
        if not TEXT <= a < TEXT_END or (a >= CRT and a not in hooks and a != 0x59DCF0):
            continue
        name, ret, conv, args = protos.get(a, (hooks.get(a, (0, "?"))[1], "i", "cdecl", None))
        r, name = hooks.get(a, (0, name))
        blocks, pops = walk(a)
        if r in types and "?" not in types[r][1]:
            ret, args = types[r]
        loc, size = locate(conv, args or [])
        known = args is not None and (pops is None or (size == pops if conv != "cdecl" else pops == 0))
        bad += not known
        if not known:
            loc, size = [], pops or 0
        print("F %x %x %s %s %d %d %s" % (a, r, name, ret, pops if pops is not None else (0 if conv == "cdecl" else size), known, ",".join(loc) or "-"), file=o)
        if r:
            print("B " + " ".join("%x" % b for b in blocks), file=o)
    pops_of.update(DSOUND_1=12, DSOUND_2=8)      # DirectSoundCreate, DirectSoundEnumerateA
    pops_of.update({n: int(n.split("@")[1]) for n in imports if "@" in n})
    crt = set()                                  # the C library's variables: random values there only break the library
    for i in md.disasm(text[CRT - TEXT:0x5B8000 - TEXT], CRT):
        for q in i.operands:
            v = q.mem.disp if q.type == X86_OP_MEM else q.imm if q.type == X86_OP_IMM else 0
            if 0x645C00 <= v < 0x7E0273:
                crt.add(v & ~3)
    for v in sorted(crt):
        print("C %x" % v, file=o)
    for n in imports:
        print("I %s %d" % (n, pops_of.get(n, -1)), file=o)
    for a, n in slots:
        print("S %x %d" % (a, imports[n]), file=o)
print("%d functions, %d replaced, %d with a prototype that does not fit the code, %d imports" % (len(starts), len(hooks), bad, len(imports)))
