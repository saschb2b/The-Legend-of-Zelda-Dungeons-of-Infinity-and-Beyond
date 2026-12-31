"""Xbox release downloads can be checked without Windows or a console."""
import io
import struct
import unittest
from zipfile import ZipFile

from tools import xbox


def package(files):
    stream = io.BytesIO()
    with ZipFile(stream, 'w') as archive:
        for name, data in files.items():
            archive.writestr(name, data)
    return stream.getvalue()


def download(version='3.1.2.65535', architecture='x64', container=True, network='internetClient', **changes):
    program = bytearray(256)
    program[:2] = b'MZ'
    struct.pack_into('<I', program, 0x3c, 128)
    program[128:134] = b'PE\0\0\x64\x86'
    if container:
        struct.pack_into('<H', program, 128 + 24 + 70, 0x1000)
    dependency = 'Name="Microsoft.VCLibs.140.00" Publisher="CN=Microsoft"'
    signed = {'AppxSignature.p7x': b'signature'}
    runtime = package({**signed, 'AppxManifest.xml': f'<Package><Identity {dependency} ProcessorArchitecture="{architecture}"/></Package>'})
    manifest = f'''<Package xmlns="http://schemas.microsoft.com/appx/manifest/foundation/windows10">
        <Identity Name="DungeonsOfInfinityAndBeyond" Publisher="{xbox.PUBLISHER}" Version="{version}" ProcessorArchitecture="x64"/>
        <Dependencies><PackageDependency {dependency}/></Dependencies>
        <Applications><Application Executable="beyond.exe"/></Applications>
        <Capabilities><Capability Name="{network}"/></Capabilities>
    </Package>'''
    files = {**signed, 'beyond.exe': bytes(program), 'AppxManifest.xml': manifest, 'AppxBlockMap.xml': 'map', 'LICENSE.txt': 'terms',
             **dict.fromkeys(xbox.LIBRARIES, b'library'), **changes}
    return io.BytesIO(package({xbox.APP: package(files), xbox.RUNTIME: runtime, 'README.txt': 'How to install'}))


class XboxTests(unittest.TestCase):
    def test_upgrades(self):
        names = ['0.0.0', '3.1.0', '3.1.1-beta.1', '3.1.1-beta.32767', '3.1.1-rc.1', '3.1.1-rc.32767', '3.1.1', '3.1.2-beta.1', '3.2.0']
        versions = [tuple(map(int, xbox.package_version(name).split('.'))) for name in names]
        self.assertEqual(versions, sorted(set(versions)))
        for bad in ['3.1.0-test.2', '3.1.0-beta.0', '3.1.0-rc.32768', '3.65536.0']:
            with self.assertRaises(ValueError):
                xbox.package_version(bad)

    def test_a_console_download_is_the_tagged_app_and_its_own_dependency(self):
        xbox.check(download(), '3.1.2')
        for change in ({'version': '3.0.1.65535'}, {'architecture': 'arm64'}, {'container': False}, {'network': ''}, {'network': 'internetClientServer'},
                       {'AppxSignature.p7x': b''},
                       {'datos/juego/zeldadoi.port': 'private'}, {'key.pfx': 'private'}, {'opengl32.dll': b''}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                xbox.check(download(**change), '3.1.2')
        with self.assertRaises(ValueError):
            xbox.check(io.BytesIO(b'broken'), '3.1.2')


if __name__ == '__main__':
    unittest.main()
