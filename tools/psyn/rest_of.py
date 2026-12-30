"""rest_of.py <Platform.h> <class> <file with the test's class>: empty versions of the pure virtual functions that the test's class lacks"""
import re, sys
t = open(sys.argv[1], errors="replace").read().replace("\r", ""); have = open(sys.argv[3]).read()
b = t[re.search(r"^class " + sys.argv[2] + r"\b[^;]*?\{", t, re.M).start():]; b = b[:b.index("\n};")]
b = re.sub(r"//[^\n]*", "", b)
for m in re.finditer(r"virtual\s+([^;{}]*?)\s*=\s*0\s*;", b, re.S):
    d = re.sub(r"\s+", " ", m.group(1)); name = re.search(r"([\w~]+) ?\(", d).group(1)
    if re.search(r"\b" + name + r"\(", have) and name not in ("getMidi",): continue
    d = re.sub(r"\s*=\s*[^,()]+(?=[,)])", "", d)
    print(d + (" override { }" if d.startswith("void ") else " override { return {}; }"))
