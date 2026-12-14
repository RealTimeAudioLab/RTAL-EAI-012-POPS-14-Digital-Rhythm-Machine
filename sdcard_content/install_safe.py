#!/usr/bin/env python3
"""Copy only missing factory files, never overwrite a user file or recovery file."""
from pathlib import Path
import argparse, shutil
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('sd_root', type=Path, help='Root of mounted SD card, e.g. E:/')
p.add_argument('--apply', action='store_true', help='Actually copy; default is dry run')
a=p.parse_args(); root=a.sd_root.resolve()
if not root.is_dir(): p.error('SD root must exist and be a directory')
src=Path(__file__).resolve().parent
if root==src.resolve(): p.error('Choose the SD root, not the extracted package')
if (root/'RTAL_MINIPOPS').exists(): p.error('Old RTAL_MINIPOPS directory exists: back up and manually rename/reconcile it first')
copied=skipped=0
for f in sorted((src/'RTAL_POPS14').glob('*/*.rtal')):
    dest=root/f.relative_to(src)
    if any(dest.with_suffix(ext).exists() for ext in ('.rtal','.bak','.tmp')):
        print('SKIP existing/recovery:',dest); skipped+=1; continue
    print('COPY' if a.apply else 'WOULD COPY',dest)
    if a.apply:
        dest.parent.mkdir(parents=True,exist_ok=True)
        try:
            with dest.open('xb') as out:
                with f.open('rb') as inp: shutil.copyfileobj(inp,out)
        except FileExistsError:
            skipped+=1; continue
    copied+=1
print(f'{"Copied" if a.apply else "Planned"}: {copied}; skipped: {skipped}')
