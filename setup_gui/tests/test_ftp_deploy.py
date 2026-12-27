import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import ftp_deploy as d
from assets import package
from asset_identity import NAME, from_payload, encode

class FakeFTP:
    def __init__(self, fail=False):
        self.files={"/data/freedink/dink/save1.dat":b"save",
                    "/data/freedink/dink/map.dat":b"original"}
        self.fail=fail
        self.dirs=set()
    def __enter__(self): return self
    def __exit__(self,*args): pass
    def connect(self,*args,**kwargs): pass
    def login(self): pass
    self_mode=True
    def sendcmd(self,cmd):
        assert cmd=="SELF"
        self.self_mode=not self.self_mode
        return "226 SELF transfer mode "+("enabled" if self.self_mode else "disabled")
    def cwd(self,path): pass
    def mkd(self,path): self.dirs.add(path)
    def retrlines(self,cmd,callback):
        parent=cmd[5:]
        entries={}
        for path in self.files:
            if not path.startswith(parent.rstrip("/")+"/"):
                continue
            name, sep, _ = path[len(parent.rstrip("/"))+1:].partition("/")
            entries[name]="d" if sep else "-"
        for path in self.dirs:
            if path.startswith(parent.rstrip("/")+"/"):
                name=path[len(parent.rstrip("/"))+1:].split("/",1)[0]
                entries[name]="d"
        for name, kind in entries.items():
            callback(kind+"rw-r--r-- 1 user group 4 Jan 1 00:00 "+name)
    def storbinary(self,cmd,stream):
        self.files[cmd[5:]]=stream.read()
        if self.fail: raise OSError("simulated interrupted transfer")
    def retrbinary(self,cmd,callback): callback(self.files[cmd[5:]])
    def rename(self,a,b): self.files[b]=self.files.pop(a)
    def delete(self,p): del self.files[p]

def build_fixture(root, tag=b"original", compress=False):
    root=Path(root)
    source=root/"source"
    for name,data in {
        "map.dat":tag, "dink.dat":b"dink", "dink.ini":b"ini", "hard.dat":b"hard",
        "graphics/dir.ff":b"graphics", "tiles/ts01.bmp":b"tile",
        "graphics/inter/save/dir.ff":b"save-machine artwork",
        "graphics/inter/save/save1.dat":b"protected",
        "save/local.dat":b"protected", "saves/save2.dat":b"protected",
        "dmods/custom/story/main.d":b"protected",
        "dmod-saves/installed/custom/metadata.cfg":b"protected",
        "story/main.d":b"script", "new.dat":b"new",
        "sound/a.wav":b"wav", "sound/a.mid":b"mid",
        "save1.dat":b"local save",
    }.items():
        p=source/name
        p.parent.mkdir(parents=True,exist_ok=True)
        p.write_bytes(data)
    output=root/"output"
    package(source, output/"freedink",compress)
    result=[]
    for p in (output/"freedink").rglob("*"):
        if p.is_file():
            rel=p.relative_to(output).as_posix()
            result.append((p,rel,rel.startswith("freedink/dink/")))
    result.sort(key=lambda x:(x[1]!="freedink/"+NAME,x[1]))
    return output,result

class DeployTests(unittest.TestCase):
    def test_ffpkg_storage_and_retry(self):
        for target in ("/data", "/mnt/ext1", "/mnt/usb0", "/mnt/usb7"):
            with self.subTest(target=target), tempfile.TemporaryDirectory() as tmp:
                output, _ = build_fixture(tmp)
                for name in d.APP_FILES:
                    p = output / d.APP / name
                    p.parent.mkdir(parents=True, exist_ok=True)
                    p.write_bytes(b"application")
                (output / "PPSA89215.ffpkg").write_bytes(b"fixture image")
                plan = d.plan(output)
                self.assertEqual(plan[-1][1], "PPSA89215.ffpkg")
                self.assertFalse(any(r.startswith(d.APP + "/") for _, r, _ in plan))
                ftp = FakeFTP(True)
                if target != "/data":  # saves alone on an earlier drive do not matter
                    del ftp.files["/data/freedink/dink/map.dat"]
                ftp.files[target + "/freedink/dink/save1.dat"] = b"external save"
                ftp.files[target + "/freedink/dink/map.dat"] = b"original"
                old = dict(ftp.files)
                with patch.object(d, "FTP", return_value=ftp):
                    with self.assertRaises(OSError):
                        d.deploy(output, "fixture", storage=target)
                    self.assertEqual(ftp.files, old)
                    ftp.fail = False
                    d.deploy(output, "fixture", storage=target)
                    d.deploy(output, "fixture", storage=target)
                self.assertEqual(ftp.files[target + "/PPSA89215.ffpkg"], b"fixture image")
                self.assertEqual(ftp.files[target + "/freedink/dink/new.dat"], b"new")
                self.assertFalse(any(p.startswith(target + "/homebrew/") for p in ftp.files))
                for path, data in old.items():
                    self.assertEqual(ftp.files[path], data)

    def test_preserve_and_retry(self):
        with tempfile.TemporaryDirectory() as tmp:
            output,plan=build_fixture(tmp)
            ftp=FakeFTP(True)
            original=dict(ftp.files)
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan):
                with self.assertRaises(OSError): d.deploy(output,"fixture")
                self.assertEqual(ftp.files,original)
                ftp.fail=False
                d.deploy(output,"fixture")
                self.assertEqual(ftp.files["/data/freedink/dink/new.dat"],b"new")
                for path,data in original.items(): self.assertEqual(ftp.files[path],data)
    def test_reject_protected_path(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"freedink/dink/save1.dat"
            p.parent.mkdir(parents=True);p.write_bytes(b"save")
            with self.assertRaisesRegex(ValueError,"Protected"): d.plan(tmp)
    def test_reject_dmod_save_root(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"freedink/dmod-saves/installed/custom/metadata.cfg"
            p.parent.mkdir(parents=True);p.write_bytes(b"private")
            with self.assertRaisesRegex(ValueError,"Protected"): d.plan(tmp)
    def test_save_machine_in_both_payload_modes(self):
        from asset_identity import build
        for compressed in (False, True):
            with self.subTest(compressed=compressed), tempfile.TemporaryDirectory() as tmp:
                output, plan = build_fixture(tmp, compress=compressed)
                records = from_payload(output/"freedink")["files"]
                self.assertIn("graphics/inter/save/dir.ff", records)
                self.assertNotIn("graphics/inter/save/save1.dat", records)
                self.assertNotIn("save/local.dat", records)
                self.assertNotIn("saves/save2.dat", records)
                self.assertNotIn("dmods/custom/story/main.d", records)
                self.assertNotIn("dmod-saves/installed/custom/metadata.cfg", records)
                for name in d.APP_FILES:
                    p = output/d.APP/name
                    p.parent.mkdir(parents=True, exist_ok=True)
                    p.write_bytes(b"fixture")
                actual_plan = d.plan(output)
                if not compressed:
                    self.assertIn("freedink/dink/graphics/inter/save/dir.ff",
                                  [rel for _,rel,_ in actual_plan])
        for invalid in ("save/local.dat", "saves/save2.dat", "graphics/inter/save/save1.dat",
                        "graphics/inter/save/saves/local.dat", "dmods/mod/story/main.d",
                        "dmod-saves/installed/custom/metadata.cfg"):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                build([(invalid, 0, "0"*64)])

    def test_legacy_save_machine_asset_validated_not_skipped(self):
        with tempfile.TemporaryDirectory() as tmp:
            output, plan = build_fixture(tmp, compress=True)
            ftp = FakeFTP()
            target = "/data/freedink/dink/graphics/inter/save/dir.ff"
            ftp.files[target] = b"save-machine artwork"
            d.guard_campaign(ftp, output, plan, "/data")
            ftp.files[target] = b"wrong image"
            with self.assertRaisesRegex(ValueError, "different campaign file"):
                d.guard_campaign(ftp, output, plan, "/data")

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
            output,plan=build_fixture(tmp,compress=True)
            ftp=FakeFTP()
            ftp.files["/data/freedink/freedink-assets.installed.zip"]=(output/"freedink/freedink-assets.zip").read_bytes()
            for name in ("dink.dat","dink.ini","hard.dat","map.dat"):
                ftp.files["/data/freedink/dink/"+name]=(Path(tmp)/"source"/name).read_bytes()
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan),patch.object(ftp,"storbinary",wraps=ftp.storbinary) as upload:
                d.deploy(output,"fixture")
                self.assertEqual(upload.call_count,1) # only identity marker
                self.assertIn(NAME,upload.call_args.args[0])
                upload.reset_mock()
                d.deploy(output,"fixture")
                self.assertEqual(upload.call_count,0)
                del ftp.files["/data/freedink/dink/hard.dat"]
                d.deploy(output,"fixture")
                self.assertEqual(upload.call_count,1)
                self.assertIn("freedink-assets.zip",upload.call_args.args[0])
    def test_legacy_mismatch_blocks_all_uploads(self):
        with tempfile.TemporaryDirectory() as tmp:
            output,plan=build_fixture(tmp,b"other edition",compress=True)
            ftp=FakeFTP()
            original=dict(ftp.files)
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan),patch.object(ftp,"storbinary",wraps=ftp.storbinary) as upload:
                with self.assertRaisesRegex(ValueError,"different campaign file"):
                    d.deploy(output,"fixture")
                self.assertEqual(upload.call_count,0)
                self.assertEqual(ftp.files,original)
    def test_managed_identity_mismatch(self):
        with tempfile.TemporaryDirectory() as tmp:
            output,plan=build_fixture(Path(tmp)/"first",compress=True)
            other,otherplan=build_fixture(Path(tmp)/"second",b"changed",compress=True)
            ftp=FakeFTP()
            ftp.files={}
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan):
                d.deploy(output,"fixture")
            before=dict(ftp.files)
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=otherplan),patch.object(ftp,"storbinary",wraps=ftp.storbinary) as upload:
                with self.assertRaisesRegex(ValueError,"different campaign identity"):
                    d.deploy(other,"fixture")
                self.assertEqual(upload.call_count,0)
                self.assertEqual(ftp.files,before)
    def test_continue_state_of_the_pc_game(self):
        import json, zipfile
        with tempfile.TemporaryDirectory() as tmp:
            output,plan=build_fixture(tmp,compress=True)
            (Path(tmp)/"source/continue_state.dat").write_bytes(b"private")
            package(Path(tmp)/"source", Path(tmp)/"again/freedink", True)
            self.assertEqual((Path(tmp)/"again/freedink"/NAME).read_bytes(),(output/"freedink"/NAME).read_bytes())
            # A console prepared by 0.8.0, which packed that file.
            marker=json.loads((output/"freedink"/NAME).read_bytes())
            marker["files"]["continue_state.dat"]={"size":7,"sha256":"0"*64}
            old=Path(tmp)/"old.zip"
            old.write_bytes((output/"freedink/freedink-assets.zip").read_bytes())
            with zipfile.ZipFile(old,"a") as z: z.writestr("continue_state.dat",b"private")
            for files in ({"/data/freedink/"+NAME:encode(marker)},{"/data/freedink/freedink-assets.installed.zip":old.read_bytes()}):
                ftp=FakeFTP()
                ftp.files=dict(files)
                with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan):
                    d.deploy(output,"fixture")
                self.assertEqual(ftp.files["/data/freedink/"+NAME],(output/"freedink"/NAME).read_bytes())
    def test_legacy_archive_mismatch(self):
        with tempfile.TemporaryDirectory() as tmp:
            output,plan=build_fixture(Path(tmp)/"first",compress=True)
            other,_=build_fixture(Path(tmp)/"second",b"changed",compress=True)
            ftp=FakeFTP()
            ftp.files={"/data/freedink/freedink-assets.installed.zip":(other/"freedink/freedink-assets.zip").read_bytes()}
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan),patch.object(ftp,"storbinary",wraps=ftp.storbinary) as upload:
                with self.assertRaisesRegex(ValueError,"different asset archive"):
                    d.deploy(output,"fixture")
                self.assertEqual(upload.call_count,0)
    def test_identity_independent_of_compression(self):
        with tempfile.TemporaryDirectory() as tmp:
            first,_=build_fixture(Path(tmp)/"first",compress=True)
            second,_=build_fixture(Path(tmp)/"second",compress=False)
            self.assertEqual(encode(from_payload(first/"freedink")),encode(from_payload(second/"freedink")))
    def test_tampered_local_archive(self):
        with tempfile.TemporaryDirectory() as tmp:
            output,plan=build_fixture(tmp)
            (output/"freedink/dink/map.dat").write_bytes(b"tampered")
            ftp=FakeFTP()
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan),patch.object(ftp,"storbinary",wraps=ftp.storbinary) as upload:
                with self.assertRaisesRegex(ValueError,"Local campaign identity"):
                    d.deploy(output,"fixture")
                self.assertEqual(upload.call_count,0)
    def test_interrupted_publish_retries_same_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            output,plan=build_fixture(tmp)
            ftp=FakeFTP()
            ftp.files={"/data/freedink/dink/save1.dat":b"save"}
            original_rename=ftp.rename
            def fail_after_marker(src,dst):
                if not dst.endswith(NAME):
                    raise OSError("simulated interruption after identity publication")
                original_rename(src,dst)
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan):
                with patch.object(ftp,"rename",side_effect=fail_after_marker):
                    with self.assertRaises(OSError):
                        d.deploy(output,"fixture")
                self.assertIn("/data/freedink/"+NAME,ftp.files)
                self.assertNotIn("/data/freedink/dink/map.dat",ftp.files)
                self.assertEqual(ftp.files["/data/freedink/dink/save1.dat"],b"save")
                d.deploy(output,"fixture")
                self.assertEqual(ftp.files["/data/freedink/dink/map.dat"],b"original")
                self.assertEqual(ftp.files["/data/freedink/dink/save1.dat"],b"save")
    def test_unrecognized_legacy_campaign_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            output,plan=build_fixture(tmp,compress=True)
            ftp=FakeFTP()
            ftp.files["/data/freedink/dink/story/foreign.d"]=b"foreign"
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan),patch.object(ftp,"storbinary",wraps=ftp.storbinary) as upload:
                with self.assertRaisesRegex(ValueError,"unrecognized campaign entry"):
                    d.deploy(output,"fixture")
                self.assertEqual(upload.call_count,0)
    def test_zip_without_identity_requires_rebuild(self):
        with tempfile.TemporaryDirectory() as tmp:
            output,plan=build_fixture(tmp,compress=True)
            plan=[item for item in plan if not item[1].endswith(NAME)]
            ftp=FakeFTP()
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan),patch.object(ftp,"storbinary",wraps=ftp.storbinary) as upload:
                with self.assertRaisesRegex(ValueError,"no campaign identity"):
                    d.deploy(output,"fixture")
                self.assertEqual(upload.call_count,0)
    def test_external_deployment_preserves_internal_and_external_saves(self):
        for target in ("/mnt/ext1", "/mnt/usb0", "/mnt/usb7"):
            with self.subTest(target=target), tempfile.TemporaryDirectory() as tmp:
                output,plan=build_fixture(tmp)
                ftp=FakeFTP()
                del ftp.files["/data/freedink/dink/map.dat"]
                ftp.files[target+"/freedink/dink/save1.dat"]=b"external save"
                ftp.files[target+"/freedink/dink/map.dat"]=b"original"
                old=dict(ftp.files)
                with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan):
                    d.deploy(output,"fixture",storage=target)
                self.assertEqual(ftp.files[target+"/freedink/dink/new.dat"],b"new")
                for path,data in old.items():
                    self.assertEqual(ftp.files[path],data)
                self.assertNotIn("/data/freedink/dink/new.dat",ftp.files)
                self.assertTrue(all(p.startswith(target+"/") for p in ftp.dirs))

    def test_raw_transfer_ends_disabled(self):
        for start in (True, False):
            ftp=FakeFTP(); ftp.self_mode=start
            d.raw_transfer(ftp)
            self.assertFalse(ftp.self_mode)
        other=Mock(); other.sendcmd.side_effect=d.error_perm("502 unknown command")
        d.raw_transfer(other)

    def test_refuses_drive_hidden_by_an_earlier_one(self):
        with tempfile.TemporaryDirectory() as tmp:
            output,plan=build_fixture(tmp)
            for name in ("dink/map.dat","freedink-assets.zip"):
                ftp=FakeFTP(); ftp.files={"/data/freedink/"+name:b"x"}; ftp.dirs={"/mnt/ext1"}
                with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan),self.assertRaisesRegex(ValueError,"already exist on /data"):
                    d.deploy(output,"fixture",storage="/mnt/ext1")
                self.assertEqual(len(ftp.files),1)

    def test_application_with_licences_and_files_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            output,_=build_fixture(tmp)
            self.assertFalse(any(r.startswith(d.APP) for _,r,_ in d.plan(output)))
            for name in [*d.APP_FILES,"assets/licences/a.txt"]:
                p=output/d.APP/name; p.parent.mkdir(parents=True,exist_ok=True); p.write_bytes(b"x")
            self.assertIn(d.APP+"/assets/licences/a.txt",[r for _,r,_ in d.plan(output)])
            (output/d.APP/"sce_sys/param.json").unlink()
            with self.assertRaisesRegex(ValueError,"Incomplete"): d.plan(output)

    def test_unmounted_usb_cannot_write(self):
        with tempfile.TemporaryDirectory() as tmp:
            output, plan=build_fixture(tmp)
            ftp=FakeFTP()
            def listing(cmd, callback):
                if cmd=="LIST /mnt":
                    callback("dr-xr-xr-x 2 user group 0 Jan 1 00:00 usb0")
                else:
                    raise AssertionError(cmd)
            with patch.object(d,"FTP",return_value=ftp),patch.object(d,"plan",return_value=plan),patch.object(ftp,"retrlines",side_effect=listing),patch.object(ftp,"storbinary") as upload:
                with self.assertRaisesRegex(ValueError,"read-only or not mounted"):
                    d.deploy(output,"fixture",storage="/mnt/usb0")
                upload.assert_not_called()
                self.assertFalse(ftp.dirs)


if __name__=="__main__": unittest.main()
