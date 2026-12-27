"""Local D-Mod import tests using generated assets only."""
import bz2
import io
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import dmod_import as dm

CORE = {"dink.dat": b"data", "map.dat": b"map", "Dink.ini": b"ini",
        "story/start.c": b"void main(void) {}", "dmod.diz": b"Test Adventure\n",
        "graphics/inter/save/dir.ff": b"sprites", "saves/save1.dat": b"private",
        "save2.dat": b"private", "dmod-saves/old": b"private",
        "debug.txt": b"private"}


class ImportTests(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.root = Path(t.name)
        self.data = self.root / "data"
        self.data.mkdir()

    def package(self, entries=CORE, prefix="demo/"):
        p = self.root / "test.dmod"
        with tarfile.open(p, "w:bz2") as tar:
            for name, value in entries.items():
                info = tarfile.TarInfo(prefix + name)
                if isinstance(value, bytes):
                    info.size = len(value)
                    tar.addfile(info, io.BytesIO(value))
                else:
                    info.type = value[0]
                    info.linkname = "/does-not-exist"
                    tar.addfile(info)
        return p

    def test_install_wrapped_and_flat(self):
        for prefix, ident in (("demo/", "demo"), ("", "flat")):
            info = dm.import_mod(self.package(prefix=prefix), self.data, ident)
            self.assertEqual(info.title, "Test Adventure")
            self.assertEqual(info.engine, "unknown")
            self.assertEqual(info.files, 6)
            self.assertTrue((info.path / "graphics/inter/save/dir.ff").exists())
            self.assertFalse((info.path / "saves").exists())
            self.assertFalse((info.path / "save2.dat").exists())
            self.assertFalse((info.path / "dmod-saves").exists())
            self.assertEqual(dm.verify(self.data, ident), info)
        self.assertEqual([m.id for m in dm.discover(self.data)], ["demo", "flat"])

    def test_folder_and_no_overwrite(self):
        source = self.root / "An Adventure"
        for name, payload in CORE.items():
            p = source / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(payload)
        info = dm.import_mod(source, self.data, engine="classic")
        self.assertEqual(info.id, "an-adventure")
        with self.assertRaises(FileExistsError):
            dm.import_mod(source, self.data)
        self.assertEqual(dm.verify(self.data, info.id), info)
        (info.path / "map.dat").write_bytes(b"bad")
        with self.assertRaisesRegex(ValueError, "Modified"):
            dm.verify(self.data, info.id)

    def test_reject_unsafe_archive(self):
        for name, value in [
            ("../escape", b"x"), ("/absolute", b"x"), ("/", (tarfile.DIRTYPE,)),
            ("bad\\name", b"x"), ("C:/bad", b"x"), ("CON", b"x"),
            ("file. ", b"x"), ("story/link", (tarfile.SYMTYPE,)),
            ("story/hard", (tarfile.LNKTYPE,)), ("device", (tarfile.CHRTYPE,)),
            ("MAP.DAT", b"collision"), ("story", b"collision"),
            ("a\x1fb", b"control")]:
            with self.subTest(name=name):
                with self.assertRaises((ValueError, OSError)):
                    dm.import_mod(self.package({**CORE, name: value}, prefix=""), self.data)
                self.assertEqual(dm.discover(self.data), [])
                self.assertFalse((self.root / "escape").exists())

    def test_old_archives_without_filler(self):
        """Old tools stop right after the last file's data; anything shorter is refused."""
        entries = {**CORE, "zlast.txt": b"z" * 700}
        raw = bz2.decompress(self.package(entries).read_bytes())
        end = raw.index(b"z" * 700) + 700
        p = self.root / "old.dmod"
        for cut, good in ((end, True), (end + 5, True), (end - 1, False), (end - 188, False), (end - 700, False)):
            with self.subTest(cut=cut - end):
                p.write_bytes(bz2.compress(raw[:cut]))
                if good:
                    info = dm.import_mod(p, self.data, f"old-{cut}")
                    self.assertEqual((info.path / "zlast.txt").read_bytes(), b"z" * 700)
                else:
                    with self.assertRaises(ValueError):
                        dm.import_mod(p, self.data, "short")
        whole = bz2.compress(raw)
        for damaged in (whole[:-1], whole[:-20], whole[:-6] + b"abcdef"):
            p.write_bytes(damaged)
            with self.assertRaises(ValueError):
                dm.import_mod(p, self.data, "damaged")

    def test_backslash_folder_entry(self):
        info = dm.import_mod(self.package({**CORE, "story/\\": (tarfile.DIRTYPE,)}), self.data, "slash")
        self.assertEqual(info.files, 6)
        with self.assertRaises(ValueError):
            dm.import_mod(self.package({**CORE, "../\\": (tarfile.DIRTYPE,)}), self.data, "escape")

    def test_limits_and_partial(self):
        for limit in ("MAX_ENTRIES", "MAX_FILE", "MAX_TOTAL"):
            with self.subTest(limit=limit), patch.object(dm, limit, 1):
                with self.assertRaises(ValueError):
                    dm.import_mod(self.package(), self.data)
        with self.assertRaises(ValueError):
            dm.import_mod(self.package({"map.dat": b"x"}), self.data)
        self.assertEqual(dm.discover(self.data), [])

    def test_partial_install_not_discovered(self):
        p = self.data / "dmods" / "unfinished"
        p.mkdir(parents=True)
        (p / "map.dat").write_bytes(b"x")
        self.assertEqual(dm.discover(self.data), [])

    def test_reserved_id(self):
        for ident in ("dink", "CON", "../other", "CON.txt", ""):
            with self.subTest(ident=ident), self.assertRaises(ValueError):
                dm.import_mod(self.package(), self.data, ident)


if __name__ == "__main__":
    unittest.main()
