"""Regression checks for stale evidence and deterministic release archives."""
import hashlib
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from package_release import verify_sources, write_archive


class ReleaseTests(unittest.TestCase):
    def test_stale_sources_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root/'game.c').write_bytes(b'original')
            sources = {'game.c': hashlib.sha256(b'original').hexdigest()}
            verify_sources(root, sources)
            (root/'game.c').write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError, 'Stale source'):
                verify_sources(root, sources)

    def test_archive_reproducible_and_hashed(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            entries = {'README.md': b'[Credits](CREDITS.md)', 'CREDITS.md': b'Credits', 'game.sfc': b'rom'}
            write_archive(root/'a.zip', entries)
            write_archive(root/'b.zip', dict(reversed(list(entries.items()))))
            self.assertEqual((root/'a.zip').read_bytes(), (root/'b.zip').read_bytes())
            with zipfile.ZipFile(root/'a.zip') as archive:
                self.assertEqual(archive.read('game.sfc'), b'rom')
                self.assertIn('SHA256.json', archive.namelist())

    def test_broken_links_and_development_binaries_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            target = Path(folder)/'release.zip'
            target.write_bytes(b'previous release')
            for entries in ({'README.md': b'[Missing](missing.md)'}, {'tool.exe': b'exe'}):
                with self.assertRaises(ValueError):
                    write_archive(target, entries)
                self.assertEqual(target.read_bytes(), b'previous release')


if __name__ == '__main__':
    unittest.main()
