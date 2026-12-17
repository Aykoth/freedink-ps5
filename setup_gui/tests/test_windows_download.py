"""Network-free tests for the online Windows installer."""
import hashlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from setup_gui.release import windows_download as worker


class Response(io.BytesIO):
    status = 200

    def geturl(self):
        return worker.URL


class OnlineInstallerTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.home = Path(tmp.name)
        self.payload = b"valid fixture"
        for key, value in (("SIZE", len(self.payload)),
                           ("SHA", hashlib.sha256(self.payload).hexdigest())):
            self.enterContext(patch.object(worker, key, value))
        self.get = self.enterContext(patch.object(worker, "urlopen"))
        self.checked = self.enterContext(patch.object(worker, "checked"))
        self.stream = self.enterContext(patch.object(worker, "stream"))
        self.enterContext(patch.object(worker, "report"))

    def test_valid_download_and_cache(self):
        self.get.return_value = Response(self.payload)
        path = worker.acquire(self.home)
        self.assertEqual(path.read_bytes(), self.payload)
        self.assertEqual(worker.acquire(self.home), path)
        self.get.assert_called_once_with(worker.URL, timeout=60)

    def test_invalid_transfers_cannot_trigger_import(self):
        self.checked.return_value = ""
        for payload in (self.payload[:-1], self.payload + b"x", b"X" + self.payload[1:]):
            with self.subTest(size=len(payload)):
                self.get.return_value = Response(payload)
                with self.assertRaises(ValueError):
                    worker.ensure_builder(self.home)
                self.stream.assert_not_called()
                self.assertFalse(list(self.home.rglob("*.part")))
                self.assertFalse(list(self.home.rglob(worker.FILE)))

    def test_reject_insecure_redirect(self):
        reply = Response(self.payload)
        reply.geturl = lambda: "http://example.org/data"
        self.get.return_value = reply
        with self.assertRaises(ValueError):
            worker.acquire(self.home)
        self.assertFalse(list(self.home.iterdir()))

    def test_cached_corruption_stops_before_import(self):
        folder = self.home / "freedink-rc3-online"
        folder.mkdir()
        (folder / worker.FILE).write_bytes(b"!" + self.payload[1:])
        self.checked.return_value = ""
        with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
            worker.ensure_builder(self.home)
        self.stream.assert_not_called()
        self.get.assert_not_called()

    def test_never_overwrite_other_builder(self):
        self.checked.side_effect = [worker.DISTRO, "someone-else"]
        with self.assertRaisesRegex(RuntimeError, "Unrecognized"):
            worker.ensure_builder(self.home)
        self.get.assert_not_called()
        self.stream.assert_not_called()

    def test_refuse_occupied_directory(self):
        self.checked.return_value = ""
        folder = self.home / "freedink-rc3-online/builder"
        folder.mkdir(parents=True)
        (folder / "existing").touch()
        with self.assertRaisesRegex(RuntimeError, "overwritten"):
            worker.ensure_builder(self.home)
        self.assertTrue((folder / "existing").exists())
        self.stream.assert_not_called()
        self.get.assert_not_called()

    def test_existing_install_needs_no_network(self):
        self.checked.side_effect = [worker.DISTRO.lower(), worker.READY]
        worker.ensure_builder(self.home)
        self.get.assert_not_called()
        self.stream.assert_not_called()

    def test_legacy_builder_receives_icu(self):
        self.checked.side_effect = [worker.DISTRO, worker.LEGACY_READY, "", ""]
        with patch.object(worker, "set_marker") as marker:
            worker.ensure_builder(self.home)
            marker.assert_called_once_with(worker.READY)
        self.assertIn("libicu78", self.stream.call_args.args)
        self.get.assert_not_called()

    def test_incomplete_install_retries_without_reimport(self):
        self.checked.side_effect = [worker.DISTRO, worker.PENDING]
        self.stream.side_effect = RuntimeError("network offline")
        with patch.object(worker, "set_marker") as marker:
            with self.assertRaisesRegex(RuntimeError, "network offline"):
                worker.ensure_builder(self.home)
            marker.assert_not_called()
        self.assertEqual(self.stream.call_args.args[-1], "update")
        self.get.assert_not_called()

    def test_fresh_install_verifies_then_marks_ready(self):
        self.get.return_value = Response(self.payload)
        self.checked.side_effect = ["", worker.PENDING, "", ""]
        with patch.object(worker, "set_marker") as marker:
            worker.ensure_builder(self.home)
            self.assertEqual([x.args[0] for x in marker.call_args_list],
                             [worker.PENDING, worker.READY])
        first, update, install = self.stream.call_args_list
        self.assertEqual(first.args[:2], ("--import", worker.DISTRO))
        self.assertEqual(first.args[3].read_bytes(), self.payload)
        self.assertEqual(update.args[-1], "update")
        self.assertIn("install", install.args)
        self.assertNotIn("--allow-unauthenticated", install.args)


if __name__ == "__main__":
    unittest.main()
