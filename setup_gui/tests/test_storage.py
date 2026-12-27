import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch, Mock
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import storage
import resources

class StorageTests(unittest.TestCase):
    def test_allowlist(self):
        self.assertEqual(len(storage.STORAGES),10)
        for target in storage.STORAGES:
            self.assertEqual(storage.data_root(target),target+"/freedink")
        for target in ("/mnt/usb8","/mnt/usb01","/mnt/ext0","/mnt/usb0/../ext1","/data/","",None):
            with self.assertRaises(ValueError):
                storage.validate(target)

    def test_midi_config_works_on_every_drive(self):
        template=(resources.ROOT/"setup_gui/resources/timidity.cfg").read_text()
        for line in resources.remap_midi_config(template).splitlines():
            parts=line.split()
            if len(parts)==2 and parts[0].isdigit():
                self.assertTrue(parts[1].startswith(("Tone_","Drum_")),parts[1])

    def test_external_directory_alias_rejected(self):
        import ftp_deploy
        ftp=Mock()
        def listing(cmd,callback):
            callback("lrwxrwxrwx 1 user group 0 Jan 1 00:00 homebrew -> /data/homebrew")
        ftp.retrlines.side_effect=listing
        with self.assertRaisesRegex(ValueError,"Invalid external deployment directory"):
            ftp_deploy.ensure_dir(ftp,"/mnt/usb0/homebrew/PPSA89215","/mnt/usb0")
        ftp.mkd.assert_not_called()
        ftp.cwd.assert_called_once_with("/mnt/usb0")

if __name__=="__main__": unittest.main()
