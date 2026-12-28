#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 SpeedUP PPC 1200 project
"""bin2c.py <input file> <output header> <array name>: a binary file as a C byte array."""
import sys

data = open(sys.argv[1], "rb").read()
with open(sys.argv[2], "w") as out:
    out.write("/* generated from %s - do not edit */\n" % sys.argv[1].split("/")[-1])
    out.write("static const unsigned char %s[%d] = {\n" % (sys.argv[3], len(data)))
    for i in range(0, len(data), 16):
        out.write(" " + "".join("%d," % b for b in data[i:i + 16]) + "\n")
    out.write("};\n")
