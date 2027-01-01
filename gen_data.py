#!/usr/bin/env python3
"""Turn TSV files into a .inc (a byte array that any C++ compiler accepts).
gen_data.py lexicon.tsv+moti.tsv walon_data.inc kWalonData   (files after the first lose their header line)"""
import os, sys
src = sys.argv[1] if len(sys.argv) > 1 else "lexicon.tsv"
dst = sys.argv[2] if len(sys.argv) > 2 else "walon_data.inc"
name = sys.argv[3] if len(sys.argv) > 3 else "kWalonData"
data = b""
for n, p in enumerate(src.split("+")):
    if n and not os.path.exists(p):
        continue
    d = open(p, "rb").read()
    if n:
        d = d.partition(b"\n")[2]
        if data and not data.endswith(b"\n"):
            data += b"\n"
    data += d
with open(dst, "w") as f:
    f.write("// Generated from %s by gen_data.py. Do not edit.\n" % src)
    f.write("static const unsigned char %s[] = {\n" % name)
    for i in range(0, len(data), 24):
        f.write(",".join(str(b) for b in data[i:i + 24]) + ",\n")
    f.write("0};\nstatic const size_t %sLen = %d;\n" % (name, len(data)))
print(dst, len(data), "bytes")
