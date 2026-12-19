#!/usr/bin/env python3
"""Writes gwenesis's 68000 opcode tables packed (patch 51): m68ki_tables_packed.h in <M68K dir>.

Musashi's tables give each of the 65536 opcodes a handler (a 4-byte pointer) and a cycle count (a byte): 245 KB plus
61 KB in flash, read at every instruction through the cache flash code and PSRAM data share. There are only ~1700
distinct (handler, cycles) pairs, so this writes them once (m68ki_ops) and gives each opcode a 16-bit index into
them (m68ki_op_index): 128 KB plus ~14 KB. Built from the _full tables: gwenesis's own stop at 0xEFC0 (line F and
the end of line E missing; an opcode there read past the table) and match them below that, which is checked here.
Every opcode's pair is checked against the source tables before the file is written.
"""
import os
import re
import sys


def table(path):
    src = open(path).read()
    body = re.sub(r"/\*.*?\*/", "", src[src.index("{") + 1:src.rindex("}")], flags=re.S)
    return [t.strip() for t in body.split(",") if t.strip()]


def cycles(path):
    values = []
    for t in table(path):  # entries like "8*7": Musashi's cycles times gwenesis's MUL
        m = re.fullmatch(r"(\d+)\s*\*\s*(\d+)", t)
        values.append(int(m[1]) * int(m[2]) if m else int(t))
    assert all(0 <= v <= 255 for v in values), path + ": a count doesn't fit a byte"
    return values


d = sys.argv[1]
handlers = table(os.path.join(d, "m68ki_instruction_jump_table_full.h"))
counts = cycles(os.path.join(d, "m68ki_cycles_full.h"))
assert len(handlers) == len(counts) == 0x10000, "the _full tables aren't 65536 entries"
short_h = table(os.path.join(d, "m68ki_instruction_jump_table.h"))
short_c = cycles(os.path.join(d, "m68ki_cycles.h"))
assert handlers[:len(short_h)] == short_h and counts[:len(short_c)] == short_c, "the _full tables differ from gwenesis's"
assert all(re.fullmatch(r"m68k_op_\w+", h) for h in handlers), "a handler isn't a plain name"

ops, index = {}, []
for pair in zip(handlers, counts):
    index.append(ops.setdefault(pair, len(ops)))
ops = list(ops)
assert len(ops) < 0x10000
assert [ops[i] for i in index] == list(zip(handlers, counts))

out = ["/* Written by Retro-ByteBoi's tools/m68k_tables.py from m68ki_instruction_jump_table_full.h and",
       "   m68ki_cycles_full.h: each opcode's (handler, cycles) as a 16-bit index into the distinct pairs. */", ""]
out += ["static void %s(void);" % h for h in dict.fromkeys(handlers)]
out += ["", "typedef struct { void (*handler)(void); unsigned char cycles; } m68ki_op_t;", "",
        "static const m68ki_op_t m68ki_ops[%d] =" % len(ops), "{"]
out += ["  {%s, %d}," % op for op in ops]
out += ["};", "", "static const unsigned short m68ki_op_index[0x10000] =", "{"]
out += ["  " + ",".join(str(i) for i in index[r:r + 16]) + "," for r in range(0, 0x10000, 16)]
out += ["};", ""]
with open(os.path.join(d, "m68ki_tables_packed.h"), "w", newline="") as f:
    f.write("\r\n".join(out))  # CRLF, as the M68K sources
