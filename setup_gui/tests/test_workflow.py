"""The ready-made application and the folder Setup makes. Generated files only."""
import hashlib
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import app_bundle
import ftp_deploy
import workflow

GAME = {"map.dat": b"m", "dink.dat": b"d", "dink.ini": b"i", "hard.dat": b"h", "graphics/a.ff": b"g",
        "tiles/t.bmp": b"t", "story/main.c": b"s", "sound/a.wav": b"w", "sound/a.mid": b"n", "save1.dat": b"private"}

def write(root, files):
    for name, data in files.items():
        p = root / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)

class WorkflowTests(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.root = Path(t.name)
        self.app = self.root / "app"
        files = {app_bundle.TITLE + "/" + n: b"x" for n in app_bundle.REQUIRED}
        files |= {app_bundle.TITLE + "/sce_sys/param.json": b'{"titleId": "PPSA89215"}', app_bundle.TITLE + "/assets/licences/a.txt": b"l", app_bundle.IMAGE: b"image"}
        write(self.app, files)
        (self.app / "SHA256SUMS").write_text("".join(f"{hashlib.sha256(d).hexdigest()}  {n}\n" for n, d in files.items()))
        write(self.root / "game", GAME)
        for p in (patch.dict("os.environ", FREEDINK_APP=str(self.app)), patch.object(workflow, "prepare")):
            p.start()
            self.addCleanup(p.stop)
        self.out = self.root / "out"

    def names(self):
        return {r for _, r, _ in ftp_deploy.plan(self.out)}

    def test_formats(self):
        workflow.run(self.root / "game", self.out)
        self.assertIn("homebrew/PPSA89215/assets/licences/a.txt", self.names())
        self.assertIn("freedink/freedink-assets.zip", self.names())
        workflow.run(self.root / "game", self.out, format="files")
        self.assertFalse([n for n in self.names() if not n.startswith("freedink/")])
        workflow.run(self.root / "game", self.out, format="ffpkg")
        self.assertIn("PPSA89215.ffpkg", self.names())
        self.assertFalse((self.out / "homebrew").exists())
        self.assertEqual(len(list(self.root.glob("out.previous-*"))), 2)

    def test_foreign_output_refused(self):
        write(self.out, {"photo.jpg": b"mine"})
        with self.assertRaises(FileExistsError):
            workflow.run(self.root / "game", self.out)
        self.assertEqual((self.out / "photo.jpg").read_bytes(), b"mine")

    def test_damaged_application(self):
        for change in (lambda: (self.app / "PPSA89215/eboot.bin").write_bytes(b"y"),
                       lambda: (self.app / "extra").write_bytes(b"y"),
                       lambda: (self.app / "extra").unlink() or (self.app / "PPSA89215/eboot.bin").unlink(),
                       lambda: (self.app / "SHA256SUMS").unlink()):
            change()
            with self.assertRaises(ValueError):
                workflow.run(self.root / "game", self.out)
            self.assertFalse(self.out.exists())

if __name__ == "__main__":
    unittest.main()
