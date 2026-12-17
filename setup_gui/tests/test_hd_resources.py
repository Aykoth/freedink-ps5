"""Small generated fixtures. No campaign data or commercial artwork required."""
import hashlib
import io
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch
import wave
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import asset_identity
import assets
import ftp_deploy
import hd_resources as hd


def packed(tag):
    raw = tag + b"\0\0synthetic-payload"
    body = zlib.compress(raw)
    return struct.pack("<8sIIB15x", b"RTPACK", len(body), len(raw), 1) + body


def sound():
    f = io.BytesIO()
    with wave.open(f, "wb") as out:
        out.setparams((1, 2, 22050, 0, "NONE", ""))
        out.writeframes(b"\0" * 32)
    return f.getvalue()


def put(root, name, data):
    p = root / name
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_bytes(data)
    return p


class InstallationTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.install = self.root / "HD installation"
        self.game = self.install / "DiNk"
        for name in ("dink.dat", "dink.ini", "hard.dat", "map.dat", "tiles/x",
                     "story/a.d", "graphics/inter/save/dir.ff", "sound/a.ogg",
                     "saves/save1.dat", "save2.dat"):
            put(self.game, name, b"fixture")
        self.marker = put(self.game, hd.MARKER, b"recognized")
        self.enterContext(patch.object(asset_identity, "HD_TEXTBOX",
                                       hashlib.sha256(b"recognized").hexdigest()))
        self.font = put(self.install, "Interface/Font_Normal.rtfont", packed(b"RTFONT"))
        self.texture = put(self.install, "Interface/ipad/main_but_new.rttex", packed(b"RTTXTR"))
        self.audio = put(self.install, "audio/click.wav", sound())
        for name in ("Interface/ipad/update_media.bat", "Interface/game_ad.rttex",
                     "audio/unrelated.wav", "dmods/a/dink.ini", "saves/save1.dat",
                     "private.txt", "icon0.png", "game.exe"):
            put(self.install, name, b"excluded")
        self.output = self.root / "build"
        self.data = self.output / "freedink"

    def test_parent_selection_defaults_to_campaign_only(self):
        self.assertEqual(hd.campaign_path(self.install), self.game.resolve())
        assets.package(self.install, self.data)
        self.assertFalse((self.data / "hd").exists())
        identity = asset_identity.from_payload(self.data)
        self.assertEqual(identity, asset_identity.from_directory(self.game))
        self.assertIn("graphics/inter/save/dir.ff", identity["files"])
        self.assertNotIn("saves/save1.dat", identity["files"])

    def test_zip_and_directory_keep_identical_manifest(self):
        for compressed in (True, False):
            dest = self.root / str(compressed)
            assets.package(self.install, dest, compress=compressed, hd_interface=True)
            staged = {p.relative_to(dest / "hd").as_posix(): p.read_bytes()
                      for p in (dest / "hd").rglob("*") if p.is_file()}
            self.assertEqual(staged, {"interface/font_normal.rtfont": self.font.read_bytes(),
                                      "interface/ipad/main_but_new.rttex": self.texture.read_bytes(),
                                      "audio/click.wav": self.audio.read_bytes()})
            identity = asset_identity.from_directory(self.game)
            self.assertEqual(asset_identity.from_payload(dest), identity)
            self.assertEqual((dest / asset_identity.NAME).read_bytes(), asset_identity.encode(identity))

    def test_direct_campaign_never_looks_at_siblings(self):
        self.assertEqual(hd.discover(self.game, hd.campaign_path(self.game)), {})
        with self.assertRaisesRegex(ValueError, "full recognized HD installation"):
            assets.package(self.game, self.data, hd_interface=True)
        self.assertEqual(list(self.data.iterdir()), [])

    def test_classic_with_hd_siblings_stays_classic(self):
        self.marker.write_bytes(b"classic")
        self.assertFalse(hd.discover(self.install, self.game))
        with self.assertRaisesRegex(ValueError, "recognized HD campaign"):
            assets.package(self.install, self.data, hd_interface=True)
        assets.package(self.install, self.data)
        self.assertFalse((self.data / "hd").exists())

    def test_ambiguous_or_linked_installation_rejected(self):
        put(self.install, "dink.ini", b"ambiguous")
        with self.assertRaisesRegex(ValueError, "Ambiguous"):
            hd.campaign_path(self.install)
        (self.install / "dink.ini").unlink()
        self.audio.unlink()
        try:
            self.audio.symlink_to(self.font)
        except OSError as exc:
            self.skipTest(str(exc))
        with self.assertRaisesRegex(ValueError, "Linked"):
            hd.discover(self.install, self.game)

    def test_case_collision_rejected(self):
        other = self.install / "audio/CLICK.WAV"
        if other.exists():
            self.skipTest("Case-insensitive host")
        other.write_bytes(sound())
        with self.assertRaisesRegex(ValueError, "Ambiguous"):
            hd.discover(self.install, self.game)

    def test_invalid_container_stops_before_publication(self):
        for bad in [b"bad", packed(b"RTTXTR"), packed(b"RTFONT")[:-1],
                    packed(b"RTFONT") + b"extra", b"RTPACK" + b"\0" * 40]:
            with self.subTest(bad=bad[:10]):
                self.font.write_bytes(bad)
                with self.assertRaisesRegex(ValueError, "HD resource"):
                    assets.package(self.install, self.data, hd_interface=True)
                self.assertEqual(list(self.data.iterdir()), [])
        self.font.write_bytes(packed(b"RTFONT"))
        self.audio.write_bytes(sound()[:-1])
        with self.assertRaisesRegex(ValueError, "HD resource"):
            assets.package(self.install, self.data, hd_interface=True)

    def test_ftp_plan_uses_the_same_allowlist(self):
        assets.package(self.install, self.data, hd_interface=True)
        for name in ftp_deploy.APP_FILES:
            put(self.output / ftp_deploy.APP, name, b"stub")
        plan = ftp_deploy.plan(self.output)
        extra = [rel for _, rel, _ in plan if rel.startswith("freedink/hd/")]
        self.assertEqual(len(extra), 3)
        with patch.object(asset_identity, "HD_TEXTBOX", "wrong"):
            with self.assertRaisesRegex(ValueError, "recognized HD campaign"):
                ftp_deploy.guard_campaign(None, self.output, plan, "/data")
        put(self.data, "hd/audio/other.wav", sound())
        with self.assertRaisesRegex(ValueError, "Unsupported HD resource"):
            ftp_deploy.plan(self.output)

    def test_output_cannot_be_inside_installation(self):
        with self.assertRaisesRegex(ValueError, "separate directories"):
            assets.package(self.install, self.install / "output", hd_interface=True)
        self.assertFalse((self.install / "output").exists())


if __name__ == "__main__":
    unittest.main()
