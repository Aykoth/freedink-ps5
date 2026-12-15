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
    def test_publication_rollback(self):
        ftp=FakeFTP()
        dest="/data/freedink/font"
        second="/data/freedink/config"
        ftp.files.update({dest:b"old",dest+".tmp":b"new",second+".tmp":b"config"})
        original=ftp.rename
        def fail(a,b):
            if a==second+".tmp": raise OSError("publication failure")
            original(a,b)
        with patch.object(ftp,"rename",side_effect=fail):
            with self.assertRaises(OSError):
                d.publish(ftp,[(dest+".tmp",dest,False),(second+".tmp",second,False)],"test")
        self.assertEqual(ftp.files[dest],b"old")
        self.assertNotIn(second,ftp.files)
        self.assertNotIn(dest+".rollback-test",ftp.files)
    def test_publication_success(self):
        ftp=FakeFTP()
        dest="/data/freedink/font"
        ftp.files.update({dest:b"old",dest+".tmp":b"new"})
        d.publish(ftp,[(dest+".tmp",dest,False)],"test")
        self.assertEqual(ftp.files[dest],b"new")
        self.assertNotIn(dest+".rollback-test",ftp.files)
    def test_external_blocked(self):
        with self.assertRaisesRegex(ValueError,"External"): d.deploy(".","fixture",storage="/mnt/ext1")

if __name__=="__main__": unittest.main()
