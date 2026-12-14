"""Regenerate a LÖVE embedded-Lua header (foo.lua.h) from foo.lua, keeping its wrapper."""
import re, sys
src = sys.argv[1]; hdr = src + ".h"
h = open(hdr).read()
m = re.search(r"const unsigned char \w+\[\] = \n\{\n", h)
start = m.end(); end = h.index("}; // [")
data = open(src, "rb").read()
body = "\n".join("\t" + ", ".join("0x%02x" % b for b in data[i:i+18]) + "," for i in range(0, len(data), 18))
open(hdr, "w", newline="\n").write(h[:start] + "\n" + body + "\n" + h[end:])
print(hdr, len(data))
