#!/usr/bin/env python3
"""Signs apps for a test. A phone takes none without a signature, and an update only with that of the version before.

  python3 tests/platforms/sign.py OUT APK...

OUT gets each of them under its name. The key is made here, stays in .build/ and is worth nothing. Needs Docker.
"""
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from platforms import build

KEY = build.ROOT / '.build/test.jks'
PASSWORD = 'android'


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    out, *apps = map(Path, sys.argv[1:])
    out.mkdir(parents=True, exist_ok=True)
    if not KEY.exists():
        build.in_container('android', KEY.parent, 'keytool', '-genkeypair', '-keystore', f'/out/{KEY.name}', '-storepass', PASSWORD,
                           '-alias', 'test', '-keyalg', 'RSA', '-validity', '10000', '-dname', 'CN=Test')
    for app in apps:
        shutil.copy(app, out / 'unsigned.apk')
        build.in_container('android', out.resolve(), '/opt/sdk/tools/apksigner', 'sign', '--ks', f'/source/.build/{KEY.name}',
                           '--ks-pass', f'pass:{PASSWORD}', '--v4-signing-enabled', 'false', '--out', f'/out/{app.name}', '/out/unsigned.apk')
        (out / 'unsigned.apk').unlink()
        print(out / app.name)


if __name__ == '__main__':
    main()
