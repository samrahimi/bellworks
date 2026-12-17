"""Prepare one isolated set of Workshop sources for both lab builds and checks."""
from pathlib import Path
from shutil import copyfile
from subprocess import run

root = Path(__file__).resolve().parent
lab = root/'.tools/shared'
(lab/'workshop').mkdir(parents=True, exist_ok=True)
for pattern in ('*.h', 'workshop/*.h', 'workshop/*.mm', 'workshop/*_check.cpp'):
    for src in root.parent.glob(pattern):
        copyfile(src, lab/src.relative_to(root.parent))

# Never patch the main app. Zero fuzz makes unexpected changes to shared
# editor code fail here instead of silently accepting a partial match.
run(['patch', '-p1', '-f', '-F0', '-i', str(root/'workshop.patch')], cwd=lab, check=True)
