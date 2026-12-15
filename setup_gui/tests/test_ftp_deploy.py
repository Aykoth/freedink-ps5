import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import ftp_deploy as d

class FakeFTP:
    def __init__(self, fail=False):
        self.files={"/data/freedink/dink/save1.dat":b"save",
                    "/data/freedink/dink/map.dat":b"original"}
        self.fail=fail
    def __enter__(self): return self
    def __exit__(self,*args): pass
    def connect(self,*args,**kwargs): pass
    def login(self): pass
    def cwd(self,path): pass
    def retrlines(self,cmd,callback):
        parent=cmd[5:]
        for path in self.files:
            if str(Path(path).parent)==parent:
                callback("-rw-r--r-- 1 user group 4 Jan 1 00:00 "+Path(path).name)
    def storbinary(self,cmd,stream):
        self.files[cmd[5:]]=stream.read()
        if self.fail: raise OSError("simulated interrupted transfer")
    def retrbinary(self,cmd,callback): callback(self.files[cmd[5:]])
    def rename(self,a,b): self.files[b]=self.files.pop(a)
    def delete(self,p): del self.files[p]

class DeployTests(unittest.TestCase):
    def test_preserve_and_retry(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"asset";p.write_bytes(b"new")
            plan=[(p,"freedink/dink/map.dat",True),(p,"freedink/dink/new.dat",True)]
            ftp=FakeFTP(True)
            original=dict(ftp.files)
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan):
                with self.assertRaises(OSError): d.deploy(tmp,"fixture")
                self.assertEqual(ftp.files,original)
                ftp.fail=False
                d.deploy(tmp,"fixture")
                self.assertEqual(ftp.files["/data/freedink/dink/new.dat"],b"new")
                for path,data in original.items(): self.assertEqual(ftp.files[path],data)
    def test_reject_protected_path(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"freedink/dink/save1.dat"
            p.parent.mkdir(parents=True);p.write_bytes(b"save")
            with self.assertRaisesRegex(ValueError,"Protected"): d.plan(tmp)
    def test_ambiguous_destination(self):
        ftp=FakeFTP()
        ftp.files["/data/freedink/dink/Map.dat"]=b"duplicate"
        with self.assertRaisesRegex(ValueError,"Ambiguous"):
            d.existing(ftp,"/data/freedink/dink/map.dat")
    def test_malformed_listing(self):
        ftp=FakeFTP()
        with patch.object(ftp,"retrlines",side_effect=lambda cmd,cb:cb("invalid listing")):
            with self.assertRaisesRegex(ValueError,"Unrecognized"):
                d.existing(ftp,"/data/freedink/dink/map.dat")
    def test_eboot_last(self):
        with tempfile.TemporaryDirectory() as tmp:
            for name in d.APP_FILES:
                p=Path(tmp)/d.APP/name
                p.parent.mkdir(parents=True,exist_ok=True)
                p.write_bytes(b"fixture")
            self.assertEqual(d.plan(tmp)[-1][1],d.APP+"/eboot.bin")
    def test_incremental_retry(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"asset";p.write_bytes(b"new")
            plan=[(p,"freedink/font",False),(p,"freedink/config",False)]
            ftp=FakeFTP()
            ftp.files["/data/freedink/font"]=b"new"
            ftp.files["/data/freedink/config"]=b"old"
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan),patch.object(ftp,"storbinary",wraps=ftp.storbinary) as upload:
                d.deploy(tmp,"fixture")
                self.assertEqual(upload.call_count,1)
                self.assertIn("/data/freedink/config.upload-",upload.call_args.args[0])
                upload.reset_mock()
                d.deploy(tmp,"fixture")
                self.assertEqual(upload.call_count,0)
    def test_installed_archive(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"archive";p.write_bytes(b"archive")
            ftp=FakeFTP()
            ftp.files["/data/freedink/freedink-assets.installed.zip"]=b"archive"
            for name in ("dink.dat","dink.ini","hard.dat","map.dat"):
                ftp.files["/data/freedink/dink/"+name]=b"asset"
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=[(p,"freedink/freedink-assets.zip",False)]),patch.object(ftp,"storbinary",wraps=ftp.storbinary) as upload:
                d.deploy(tmp,"fixture")
                self.assertEqual(upload.call_count,0)
                del ftp.files["/data/freedink/dink/hard.dat"]
                d.deploy(tmp,"fixture")
                self.assertEqual(upload.call_count,1)
    def test_external_blocked(self):
        with self.assertRaisesRegex(ValueError,"External"): d.deploy(".","fixture",storage="/mnt/ext1")

if __name__=="__main__": unittest.main()
