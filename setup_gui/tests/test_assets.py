import os, sys, tempfile, unittest, zipfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import assets

class AssetsTest(unittest.TestCase):
    def test_flatpak_dates(self):
        """Flatpak dates every file 1970, which ZIP cannot store."""
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "dink"
            for n in ("dink.dat", "dink.ini", "hard.dat", "map.dat", "graphics/a.bmp", "tiles/b.bmp", "story/main.c", "sound/a.wav", "sound/1.mid"):
                p = root / n; p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(n.encode()); os.utime(p, (1, 1))
            out = assets.package(root, Path(tmp) / "out")
            with zipfile.ZipFile(out) as z:
                self.assertEqual(len(z.namelist()), 9)
                self.assertEqual(z.read("story/main.c"), b"story/main.c")

if __name__ == "__main__":
    unittest.main()
