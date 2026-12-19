"""Stage an isolated CPython runtime into a Windows release directory."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import shutil, sys

if sys.version_info[:2] != (3, 12) or sys.maxsize <= 2**32:
    raise SystemExit("Build with CPython 3.12 x64")
target = Path(sys.argv[1])
src = Path(sys.base_prefix)
dest = target / "runtime"
dest.mkdir(exist_ok=True, parents=True)
for file in ("python.exe", "python312.dll", "python3.dll", "vcruntime140.dll",
             "vcruntime140_1.dll", "LICENSE.txt"):
    shutil.copy2(src/file, dest/file)
for file in ("_bz2.pyd", "_lzma.pyd",
             "unicodedata.pyd", "_decimal.pyd", "select.pyd", "_socket.pyd"):
    shutil.copy2(src/"DLLs"/file, dest/file)
with ZipFile(dest/"python312.zip", "w", ZIP_DEFLATED) as z:
    lib = src/"Lib"
    for folder in ("", "encodings", "collections", "json", "re", "importlib",
                   "urllib", "logging", "concurrent", "concurrent/futures"):
        for file in sorted((lib/folder).glob("*.py")):
            if file.name not in ("sitecustomize.py", "usercustomize.py"):
                z.write(file, file.relative_to(lib).as_posix())
(dest/"python312._pth").write_text("python312.zip\n.\n", encoding="ascii")
shutil.copy2(Path(__file__).parent/"data/bag23/carry.py",target/"data/bag23/carry.py")

