# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 SpeedUP PPC 1200 project
"""The ELF loader of ppc.library (src/elfload.c), run on the host.

What it writes is compared with what the PowerPC cross linker makes of the same object at the same
addresses - an independent implementation of the same relocation rules. Needs a host C compiler and the
binutils of a PowerPC ELF tool chain (default /opt/ppc-amigaos/bin, or PPC_BIN)."""
import os
import shutil
import struct
import subprocess

import pytest

HERE = os.path.dirname(os.path.abspath(__file__))
PPC = os.environ.get("PPC_BIN", "/opt/ppc-amigaos/bin")
TOOL = lambda name: os.path.join(PPC, "ppc-amigaos-" + name)
CC = shutil.which("gcc") or shutil.which("cc")
pytestmark = pytest.mark.skipif(not (CC and os.path.exists(TOOL("gcc"))), reason="no host cc or no PowerPC ELF gcc")

BASE = 0x4020F000                      # low half of the addresses is above 0x8000: ADDR16_HA must round up
CFLAGS = ["-O1", "-mcpu=750", "-ffreestanding", "-fno-pic", "-msdata=none", "-fno-asynchronous-unwind-tables",
          "-fno-builtin", "-fno-merge-constants", "-fno-toplevel-reorder", "-Wall"]

C_OBJECT = r"""
extern int ext(int);
static int twice(int v);
static int cleared[16];
static int table[4] = { 11, 22, 33, 44 };
static int (*const indirect)(int) = twice;
static int *volatile pointer = &table[2];
const char text[] = "some text";
int main(void) { cleared[3] = ext(table[1]); return indirect(*pointer) + text[2]; }
static int twice(int v) { return v * 2; }
"""

# every relocation kind the loader knows, written out
ASM_OBJECT = r"""
        .text
        .globl  _start
_start: lis     3,data1@h               # ADDR16_HI
        ori     3,3,data1@l             # ADDR16_LO
        lis     4,data1+0x100@ha        # ADDR16_HA
        bl      ext                     # REL24 to a symbol from outside
        bl      other                   # REL24 into another section
        .long   data1+8                 # ADDR32
        .long   ext-.                   # REL32
        .short  small                   # ADDR16
        .short  0
        .reloc  .,R_PPC_NONE,ext        # NONE
        blr
        .section ".text.more","ax"
other:  blr
        .data
data1:  .long   _start
        .long   other
        .long   0x12345678
"""


@pytest.fixture(scope="module")
def loader(tmp_path_factory):
    exe = tmp_path_factory.mktemp("loader") / "host_elfload"
    subprocess.run([CC, "-Wall", "-Wextra", "-Werror", "-O1", "-o", str(exe), os.path.join(HERE, "host_elfload.c"),
                    os.path.join(HERE, "..", "src", "elfload.c")], check=True)
    return str(exe)


def compile_object(tmp_path, name, source, *flags):
    src = tmp_path / name
    src.write_text(source)
    obj = tmp_path / (name + ".o")
    subprocess.run([TOOL("gcc"), *CFLAGS, *flags, "-c", str(src), "-o", str(obj)], check=True)
    return obj


def load(loader, obj, base=BASE, **symbols):
    image = str(obj) + ".img"
    done = subprocess.run([loader, str(obj), "%x" % base, image, *["%s=%x" % kv for kv in symbols.items()]],
                          capture_output=True, text=True)
    info = {"rc": done.returncode, "placed": {}, "kinds": {}, "define": {}}
    for line in done.stdout.splitlines():
        word = line.split()
        if word[0] == "placed":
            info["placed"][word[2]] = (int(word[3], 16), int(word[4], 16))
            info["kinds"][word[2]] = word[1]
        elif word[0] == "define":
            info["define"][word[1]] = int(word[2], 16)
        elif word[0] == "entry":
            info["entry"] = int(word[1], 16)
        elif word[0] == "result":
            info["fail_info"] = int(word[3])
            info["fail_name"] = word[5] if len(word) > 5 else ""
    info["image"] = open(image, "rb").read() if done.returncode == 0 else b""
    return info


def linked_sections(tmp_path, obj, info, **symbols):
    """The same object linked by the cross linker with every section at the address our loader chose."""
    script = tmp_path / (obj.name + ".ld")
    lines = ["  %s 0x%x : { *(%s) }" % (name, addr, name) for name, (addr, _) in info["placed"].items()
             if info["kinds"][name] == "s"]
    script.write_text("SECTIONS {\n" + "\n".join(lines) + "\n  /DISCARD/ : { *(.comment) }\n}\n")
    out = tmp_path / (obj.name + ".lnk")
    subprocess.run([TOOL("ld"), "-T", str(script), "-o", str(out), str(obj),
                    *["--defsym=%s=0x%x" % kv for kv in symbols.items()]], check=True, capture_output=True)
    result = {}
    for name, (addr, size) in info["placed"].items():
        if info["kinds"][name] != "s":
            continue
        raw = tmp_path / "section.bin"
        subprocess.run([TOOL("objcopy"), "-O", "binary", "-j", name, str(out), str(raw)], check=True)
        result[name] = raw.read_bytes()
    return result


def assert_same_as_linker(tmp_path, obj, info, **symbols):
    linked = linked_sections(tmp_path, obj, info, **symbols)
    checked = 0
    for name, (addr, size) in info["placed"].items():
        if info["kinds"][name] != "s" or not linked[name]:
            continue                                            # cleared sections have no bytes in the file
        ours = info["image"][addr - BASE:addr - BASE + size]
        assert ours == linked[name], "section %s differs from the linker's" % name
        checked += 1
    return checked


def test_c_object_matches_the_linker(loader, tmp_path):
    obj = compile_object(tmp_path, "c_object.c", C_OBJECT)
    info = load(loader, obj, ext=BASE + 0x100000)
    assert info["rc"] == 0
    assert info["entry"] == BASE and info["define"]["main"] == BASE     # first function, no word in front
    assert {".text", ".data", ".rodata", ".bss"} <= set(info["placed"])
    assert assert_same_as_linker(tmp_path, obj, info, ext=BASE + 0x100000) >= 3
    bss = info["placed"][".bss"]
    assert info["image"][bss[0] - BASE:bss[0] - BASE + bss[1]] == bytes(bss[1])


def test_every_relocation_kind_matches_the_linker(loader, tmp_path):
    obj = compile_object(tmp_path, "asm_object.S", ASM_OBJECT)
    kinds = subprocess.run([TOOL("readelf"), "-r", str(obj)], capture_output=True, text=True).stdout
    for kind in ("R_PPC_NONE", "R_PPC_ADDR32", "R_PPC_ADDR16 ", "R_PPC_ADDR16_LO", "R_PPC_ADDR16_HI", "R_PPC_ADDR16_HA",
                 "R_PPC_REL24", "R_PPC_REL32"):
        assert kind in kinds, kind
    symbols = {"ext": BASE + 0x200000, "small": 0x1234}
    info = load(loader, obj, **symbols)
    assert info["rc"] == 0
    assert assert_same_as_linker(tmp_path, obj, info, **symbols) == 3
    data = info["placed"][".data"][0]
    high_adjusted = struct.unpack(">H", info["image"][10:12])[0]         # the ADDR16_HA field
    assert (data + 0x100) & 0x8000 and high_adjusted == ((data + 0x100) >> 16) + 1


def to_rel(path):
    """The same object with relocation sections without addends (SHT_REL): the addend goes into the place."""
    data = bytearray(open(path, "rb").read())
    shoff, = struct.unpack(">I", data[32:36])
    shentsize, shnum = struct.unpack(">HH", data[46:50])
    sections = [list(struct.unpack(">10I", data[shoff + i * shentsize:shoff + i * shentsize + 40])) for i in range(shnum)]
    for index, sh in enumerate(sections):
        if sh[1] != 4:
            continue
        target = sections[sh[7]]
        for n in range(sh[5] // 12):
            offset, info, addend = struct.unpack(">IIi", data[sh[4] + n * 12:sh[4] + n * 12 + 12])
            at = target[4] + offset
            kind = info & 0xFF
            if kind in (1, 26):
                data[at:at + 4] = struct.pack(">I", addend & 0xFFFFFFFF)
            elif kind == 10:
                word, = struct.unpack(">I", data[at:at + 4])
                data[at:at + 4] = struct.pack(">I", (word & 0xFC000003) | (addend & 0x03FFFFFC))
            elif kind != 0:
                assert -0x8000 <= addend < 0x8000
                data[at:at + 2] = struct.pack(">H", addend & 0xFFFF)
            data[sh[4] + n * 8:sh[4] + n * 8 + 8] = struct.pack(">II", offset, info)
        sh[1], sh[5], sh[9] = 9, sh[5] // 12 * 8, 8
        data[shoff + index * shentsize:shoff + index * shentsize + 40] = struct.pack(">10I", *sh)
    out = str(path) + ".rel.o"
    open(out, "wb").write(data)
    return out


def test_relocations_without_addends_give_the_same_image(loader, tmp_path):
    symbols = {"ext": BASE + 0x200000, "small": 0x1234}
    for name, source in (("asm_object.S", ASM_OBJECT), ("c_object.c", C_OBJECT)):
        obj = compile_object(tmp_path, name, source)
        with_addends = load(loader, obj, **symbols)
        without = load(loader, to_rel(obj), **symbols)
        assert with_addends["rc"] == 0 and without["rc"] == 0
        assert with_addends["image"] == without["image"]


def test_far_call_goes_through_a_gate(loader, tmp_path):
    obj = compile_object(tmp_path, "c_object.c", C_OBJECT)
    far = 0x7F123454
    info = load(loader, obj, ext=far)
    assert info["rc"] == 0 and info["kinds"]["ext"] == "g"
    gate = info["placed"]["ext"][0]
    image = info["image"]
    assert image[gate - BASE:gate - BASE + 16] == struct.pack(">4I", 0x3D800000 | far >> 16, 0x618C0000 | far & 0xFFFF,
                                                               0x7D8903A6, 0x4E800420)
    text = info["placed"][".text"]
    calls = []
    for at in range(text[0], text[0] + text[1], 4):
        word, = struct.unpack(">I", image[at - BASE:at - BASE + 4])
        if word >> 26 == 18 and word & 1:                               # bl
            distance = word & 0x03FFFFFC
            calls.append((at + distance - (0x04000000 if distance & 0x02000000 else 0)) & 0xFFFFFFFF)
    assert gate in calls
    near = load(loader, obj, ext=BASE + 0x100000)                       # in reach: no gate used
    assert "ext" not in near["placed"]


def test_common_symbols_get_their_own_space(loader, tmp_path):
    obj = compile_object(tmp_path, "common.c", "int a; int b[8]; char c; int main(void) { a = 1; b[7] = 2; c = 3; return 0; }",
                         "-fcommon")
    info = load(loader, obj)
    assert info["rc"] == 0
    end = max(addr + size for name, (addr, size) in info["placed"].items() if info["kinds"][name] == "s")
    spans = sorted(info["placed"][name] for name in ("a", "b", "c"))
    assert [size for _, size in spans] and {info["placed"]["a"][1], info["placed"]["b"][1], info["placed"]["c"][1]} == {4, 32, 1}
    assert spans[0][0] >= end and all(addr % 4 == 0 for addr, _ in spans)
    assert all(spans[i][0] + spans[i][1] <= spans[i + 1][0] for i in range(2))
    assert spans[-1][0] + spans[-1][1] <= BASE + len(info["image"])


def test_entry_skips_a_word_that_is_not_an_instruction(loader, tmp_path):
    obj = compile_object(tmp_path, "word.S", "\t.text\n\t.long 0x4001\n\t.globl main\nmain:\tli 3,7\n\tblr\n")
    info = load(loader, obj)
    assert info["rc"] == 0 and info["entry"] == BASE + 4 == info["define"]["main"]


def test_failures_are_reported(loader, tmp_path):
    obj = compile_object(tmp_path, "c_object.c", C_OBJECT)
    info = load(loader, obj)                                            # nobody knows "ext"
    assert info["rc"] == 3 and info["fail_name"] == "ext"
    short = tmp_path / "short.o"
    short.write_bytes(obj.read_bytes()[:200])
    assert load(loader, short)["rc"] == 1
    not_elf = tmp_path / "text.o"
    not_elf.write_bytes(b"not an object file" * 10)
    assert load(loader, not_elf)["rc"] == 1
    branch = compile_object(tmp_path, "branch.S", "\t.text\n\tbeq ext\n\tblr\n")
    info = load(loader, branch, ext=BASE + 0x100)
    assert info["rc"] == 4 and info["fail_info"] == 11                  # REL14 is not among the kinds we take
    weak = compile_object(tmp_path, "weak.c", "extern int maybe(void) __attribute__((weak));\n"
                          "int main(void) { return maybe ? maybe() : 5; }")
    assert load(loader, weak)["rc"] == 0                                # a weak symbol nobody has stays 0
