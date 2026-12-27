import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import ca_bundle as ca

class CaBundleTests(unittest.TestCase):
    def test_prepare_verify_refresh(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            target = ca.prepare(root)
            self.assertEqual(ca.verify(target), ca.verify(ca.RESOURCE))
            self.assertEqual(ca.prepare(root), target)
            target.write_bytes(b"damaged")
            with self.assertRaises(ValueError):
                ca.prepare(root)
            self.assertEqual(target.read_bytes(), b"damaged")
            ca.prepare(root, refresh=True)
            self.assertEqual(ca.verify(target), ca.verify(ca.RESOURCE))

    def test_link_is_never_replaced(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            outside = root / "outside"
            outside.write_bytes(b"private")
            try:
                (root / ca.NAME).symlink_to(outside)
            except OSError:
                self.skipTest("Windows allows links only to administrators")
            for refresh in (False, True):
                with self.assertRaises(ValueError):
                    ca.prepare(root, refresh=refresh)
            self.assertEqual(outside.read_bytes(), b"private")
