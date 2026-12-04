# make_rootfs.py  rootfs/ -> yado/y_rootfs.h: the files YADO writes into its flash on first power-up (and on `factory`)
import os
D = os.path.dirname(os.path.abspath(__file__)); R = os.path.join(D, "..", "rootfs")
dirs, files = [], []
for root, ds, fs in os.walk(R):
    rel = "/" + os.path.relpath(root, R).replace("\\", "/") if root != R else ""
    for d in sorted(ds): dirs.append(rel + "/" + d)
    for f in sorted(fs): files.append((rel + "/" + f, open(os.path.join(root, f), "rb").read()))
dirs.sort(key=lambda d: d.count("/"))
def cstr(b):
    out = []
    for ch in b:
        c = chr(ch)
        if c == "\\": out.append("\\\\")
        elif c == '"': out.append('\\"')
        elif c == "\n": out.append("\\n\"\n  \"")
        elif 32 <= ch < 127: out.append(c)
        else: out.append("\\%03o" % ch)
    return '"' + "".join(out) + '"'
o = ["// y_rootfs.h  made by tools/make_rootfs.py from rootfs/: the factory files. Edit rootfs/, not this.",
     "#ifndef Y_ROOTFS_H", "#define Y_ROOTFS_H",
     "static const char *const ROOT_DIRS[] = {" + ", ".join('"%s"' % d for d in dirs) + "};",
     "typedef struct { const char *path; const char *data; uint32_t len; } RootFile;",
     "static const RootFile ROOT_FILES[] = {"]
for p, b in files: o.append('  {"%s", %s, %d},' % (p, cstr(b), len(b)))
o += ["};",
      "static int rootfs_install(int force) {   // first power-up (no /etc/yado), or `factory`: the system's files back as they came",
      "  int wrote = 0; for (unsigned i = 0; i < sizeof ROOT_DIRS / sizeof ROOT_DIRS[0]; i++) if (!fs_isdir(ROOT_DIRS[i])) fs_mkdir(ROOT_DIRS[i]);",
      "  for (unsigned i = 0; i < sizeof ROOT_FILES / sizeof ROOT_FILES[0]; i++) { const char *p = ROOT_FILES[i].path; int sys = strncmp(p, \"/home\", 5) != 0;",
      "    if (fs_find(p) < 0 || (force && sys)) { fs_put(p, (const uint8_t *)ROOT_FILES[i].data, ROOT_FILES[i].len); wrote++; } }",
      "  return wrote; }", "#endif", ""]
open(os.path.join(D, "..", "yado", "y_rootfs.h"), "w").write("\n".join(o))
print(len(dirs), "folders,", len(files), "files,", sum(len(b) for _, b in files), "bytes")
