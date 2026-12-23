"""Derive build inputs from the exact signed HD.9.2 release."""
import json
import shutil
import sys
import zipfile
from pathlib import Path
from check import ROOT, DIST, APK_SHA, digest, require

apk = Path(sys.argv[1])
require(digest(apk) == APK_SHA, 'HD.9.2 APK SHA-256')
inventory = json.loads((DIST / 'Tsukihime-HD-resources.json').read_text())
folder = ROOT / 'inputs'
folder.mkdir(exist_ok=True)
target = folder / 'arc1.nsa'
with zipfile.ZipFile(apk) as z, z.open('assets/game/arc1.nsa') as src, target.open('wb') as dst:
    shutil.copyfileobj(src, dst, 1024 * 1024)
sha = digest(target)
require(sha == next(e['sha256'] for e in inventory['payload'] if e['file'] == target.name), target)
(folder / 'artwork.json').write_text(json.dumps({
    'source_apk_sha256': APK_SHA,
    'overlay_sha256': sha,
    'artwork': inventory['hd_arc_nsa_members'],
    'scale': inventory['hd_scale'],
    'counts': inventory['hd_counts'],
}), encoding='utf8')
print('Prepared', len(inventory['hd_arc_nsa_members']), 'images')
