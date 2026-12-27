#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
if [[ -z ${DMOD_ARCHIVE_CFLAGS+x} ]]; then
    DMOD_ARCHIVE_CFLAGS=$(pkg-config --cflags libarchive)
fi
if [[ -z ${DMOD_ARCHIVE_LIBS+x} ]]; then
    DMOD_ARCHIVE_LIBS=$(pkg-config --libs libarchive)
fi
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror $DMOD_ARCHIVE_CFLAGS \
    platform/ps5/tests/test_dmod_archive.cpp platform/ps5/online/dmod_archive.cpp platform/ps5/online/dmod_store.cpp \
    $DMOD_ARCHIVE_LIBS -lcrypto -o "$out/test"
python3 - "$out" <<'PY'
import io,sys,tarfile,zipfile
from pathlib import Path
root=Path(sys.argv[1])
core={name:b'x' for name in ('dink.dat','dink.ini','map.dat','story/main.c','graphics/inter/save/dir.ff','saves/save1.dat','debug.txt')}
def create(filename,entries,prefix='',compression='w:bz2'):
    with tarfile.open(root/filename,compression) as t:
        for name,val in entries.items():
            info=tarfile.TarInfo(prefix+name)
            if isinstance(val,tuple):
                info.type=val[0]
                info.linkname='/outside'
                t.addfile(info)
            else:
                info.size=len(val)
                t.addfile(info,io.BytesIO(val))
create('01-wrapped.dmod',core,'demo/')
create('02-flat.dmod',core)
for i,(name,val) in enumerate([
    ('../outside',b'x'),('/absolute',b'x'),('story/link',(tarfile.SYMTYPE,)),
    ('story/hardlink',(tarfile.LNKTYPE,)),('device',(tarfile.CHRTYPE,)),
    ('MAP.DAT',b'x'),('story',b'x'),('CON.txt',b'x'),
    ('bad\\name',b'x'),('bad\x1fname',b'x'),('a/../../outside',b'x')],10):
    create(f'{i}-bad.dmod',{**core,name:val})
create('29-bad.dmod',{**core,'story/\\x':b'x'})
create('30-two-roots.dmod',{'a/'+k:v for k,v in core.items()}|{'b/'+k:v for k,v in core.items()})
create('31-incomplete.dmod',{'map.dat':b'x'})
with zipfile.ZipFile(root/'01-valid.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
    for name,val in core.items(): z.writestr('zipdemo/'+name,val)
    z.writestr('zipdemo/DMOD.DIZ',b'ZIP Adventure v2.06\r\nDescription')
for filename,name in [('02-traversal.zip','../outside'),('03-duplicate.zip','MAP.DAT')]:
    with zipfile.ZipFile(root/filename,'w',compression=zipfile.ZIP_DEFLATED) as z:
        for rel,val in core.items(): z.writestr(rel,val)
        z.writestr(name,b'bad')
create('wrapped-inner.tar.bz2',{**core,'dmod.diz':b'Wrapped Adventure v1.0\n'},'wrapdemo/')
with zipfile.ZipFile(root/'04-wrapped.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
    z.write(root/'wrapped-inner.tar.bz2','wrapped.dmod')
with zipfile.ZipFile(root/'05-multiple.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
    z.write(root/'wrapped-inner.tar.bz2','first.dmod')
    z.write(root/'wrapped-inner.tar.bz2','second.dmod')
with zipfile.ZipFile(root/'06-nested.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
    z.write(root/'04-wrapped.zip','nested.dmod')
with zipfile.ZipFile(root/'07-wrapped-traversal.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
    z.write(root/'wrapped-inner.tar.bz2','../wrapped.dmod')
create('32-plain-tar.dmod',core,compression='w')
# Old packaging tools stop after the last file's data. Accepted when only filler is missing (00-), refused when data is (34- to 37-).
import bz2
def raw_tar(entries):
    b=io.BytesIO()
    with tarfile.open(fileobj=b,mode='w') as t:
        for name,val in entries.items():
            info=tarfile.TarInfo(name);info.size=len(val);t.addfile(info,io.BytesIO(val))
    return b.getvalue()
last=b'L'*700  # 512 + 188 bytes of data, 324 of filler
odd=tarfile.TarInfo('cut/story/\\');odd.type=tarfile.DIRTYPE
raw=odd.tobuf(tarfile.USTAR_FORMAT)+raw_tar({**{'cut/'+k:v for k,v in core.items()},'cut/last.bin':last})
end=raw.index(last)+len(last)
(root/'00-cut.dmod').write_bytes(bz2.compress(raw[:end]))
(root/'34-one-byte-missing.dmod').write_bytes(bz2.compress(raw[:end-1]))
(root/'35-block-missing.dmod').write_bytes(bz2.compress(raw[:end-188]))
whole=bz2.compress(raw[:end]);bad=bytearray(whole);bad[len(bad)//2]^=16
(root/'36-damaged.dmod').write_bytes(bytes(bad))
(root/'37-stream-cut.dmod').write_bytes(whole[:-6])
(root/'33-truncated.dmod').write_bytes((root/'01-wrapped.dmod').read_bytes()[:40])
PY
mkdir "$out/data"
mv "$out/00-cut.dmod" "$out/cut.good"
"$out/test" "$out/data" "$out"/*.dmod "$out"/*.zip
"$out/test" --padding "$out/data" "$out/cut.good"
python3 -B setup_gui/dmod_import.py verify cut --data-root "$out/data"
python3 -B setup_gui/dmod_import.py verify demo --data-root "$out/data"
python3 -B setup_gui/dmod_import.py verify wrapdemo --data-root "$out/data"
test -z "$(find "$out/data" -maxdepth 1 -name '.unwrap-*' -print)"
