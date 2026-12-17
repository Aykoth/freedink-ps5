import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch, Mock
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import storage
import backend
import workflow
import resources

class StorageTests(unittest.TestCase):
    def test_allowlist(self):
        self.assertEqual(len(storage.STORAGES),10)
        for target in storage.STORAGES:
            self.assertEqual(storage.data_root(target),target+"/freedink")
        for target in ("/mnt/usb8","/mnt/usb01","/mnt/ext0","/mnt/usb0/../ext1","/data/","",None):
            with self.assertRaises(ValueError):
                storage.validate(target)

    def test_forged_marker_cannot_override_executable(self):
        with tempfile.TemporaryDirectory() as tmp:
            verification=Path(tmp)/".verification"
            verification.mkdir()
            (verification/"storage.txt").write_text("/mnt/ext1\n")
            (verification/"eboot.elf").write_bytes(b"FreeDink data root: /data/freedink\n")
            with self.assertRaisesRegex(ValueError,"Executable storage"):
                storage.verify_build(tmp,"/mnt/ext1")

    def test_legacy_internal_and_missing_marker_for_new_binary(self):
        with tempfile.TemporaryDirectory() as tmp:
            verification=Path(tmp)/".verification"
            verification.mkdir()
            ref=verification/"eboot.elf"
            ref.write_bytes(b"legacy internal")
            storage.verify_build(tmp,"/data")
            ref.write_bytes(b"FreeDink data root: /mnt/usb0/freedink\n")
            with self.assertRaisesRegex(ValueError,"marker missing"):
                storage.verify_build(tmp,"/data")

    def test_workflow_propagates_selection(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            source=root/"assets"
            source.mkdir()
            with patch.object(workflow,"package",side_effect=lambda a,p,*_:p.mkdir(parents=True)),patch.object(workflow,"prepare") as prepare,patch.object(workflow,"convert"),patch.object(workflow,"provision_llvm",return_value={}),patch.object(workflow,"provision_sdk"),patch.object(workflow,"provision_native"),patch.object(workflow,"build") as build:
                workflow.run(source,root/"icon",root/"background",root/"output",storage="/mnt/usb7")
                self.assertEqual(prepare.call_args.kwargs["storage"],"/mnt/usb7")
                self.assertEqual(build.call_args.kwargs["storage"],"/mnt/usb7")

    def test_backend_propagates_selection(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            calls=[]
            def run(command,*,env,check):
                calls.append(env["FREEDINK_STORAGE"])
                if command[1].endswith("package.sh"):
                    (Path(env["FREEDINK_DIST_DIR"])/"PPSA89215").mkdir(parents=True)
            with patch.object(backend,"preflight"),patch.object(backend.subprocess,"run",side_effect=run):
                backend.build(root,root,root,root/"output",1,storage="/mnt/ext1")
            self.assertEqual(calls,["/mnt/ext1","/mnt/ext1"])

    def test_midi_config_remapped(self):
        template=(resources.ROOT/"setup_gui/resources/timidity.cfg").read_text()
        for target in storage.STORAGES:
            config=resources.remap_midi_config(template,target)
            for line in config.splitlines():
                parts=line.split()
                if len(parts)==2 and parts[0].isdigit():
                    self.assertTrue(parts[1].startswith(target+"/freedink/timidity/"))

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
