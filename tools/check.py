"""Verify the release reference tree, links and optional release APK."""
from pathlib import Path
import hashlib
import json
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / 'release'
APK_SHA = (DIST / 'Tsukihime-HD-SHA256.txt').read_text().split()[0]


def require(ok, label):
    if not ok:
        raise SystemExit('Check failed: ' + str(label))


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


if __name__ == '__main__':
    hashes = json.loads((DIST / 'source-hashes.json').read_text('utf8'))
    version = re.search(r"versionName='([^']+)'", (DIST / 'Tsukihime-HD-badging.txt').read_text()).group(1)
    readme = (ROOT / 'README.md').read_text('utf8')
    require('releases/download/v'+version+'/Tsukihime-HD.apk' in readme, 'release link')
    require(APK_SHA in readme and APK_SHA in (DIST / 'NOTES.md').read_text('utf8'), 'release checksums')
    require(version in (ROOT / 'CHANGELOG.md').read_text('utf8'), 'changelog')
    if sys.argv[1:] == ["--docs"]: hashes = {}
    for path, expected in hashes.items():
        require(digest(ROOT / path) == expected, path)
    for folder in [ROOT, ROOT / 'docs', DIST]:
        for page in folder.glob('*.md'):
            for link in re.findall(r'\]\(([^)]+)\)', page.read_text('utf8')):
                if not link.startswith(('https://', '#')):
                    require((folder / link.split('#')[0]).exists(), link)
    print('Source hashes:', len(hashes), 'Local document links OK')
    if len(sys.argv) > 1 and sys.argv[1] != "--docs":
        apk = Path(sys.argv[1])
        require(digest(apk) == APK_SHA, apk)
        sys.path.insert(0, str(ROOT / 'project/tools'))
        from pack import verify_apk
        verify_apk(apk, DIST / 'Tsukihime-HD-resources.json')
