"""Convert locally supplied artwork to native PS5 formats."""
import argparse
from pathlib import Path
import shutil
import struct
import tempfile
from PIL import Image, ImageOps
from bc7_dds import encode_rgba_to_bc7_dds

def prepare_image(path, size):
    with Image.open(path) as im:
        if im.format not in {"PNG", "JPEG", "WEBP"}:
            raise ValueError("Artwork must be PNG, JPEG or WebP")
        im = ImageOps.exif_transpose(im).convert("RGBA")
        return ImageOps.fit(im, size, method=Image.Resampling.LANCZOS)

def convert(icon, background, output):
    output = Path(output).resolve()
    if output.exists():
        raise FileExistsError(output)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".artwork-", dir=output.parent) as tmp:
        stage = Path(tmp) / "artwork"
        stage.mkdir()
        prepare_image(icon, (512, 512)).save(stage / "icon0.png", optimize=True)
        bg = prepare_image(background, (3840, 2160))
        dds = stage / "pic0.dds"
        encode_rgba_to_bc7_dds(bg.tobytes(), 3840, 2160, dds)
        data = dds.read_bytes()
        if (len(data) != 8294548 or data[:4] != b"DDS "
                or data[84:88] != b"DX10"
                or struct.unpack_from("<II", data, 12) != (2160, 3840)
                or struct.unpack_from("<I", data, 128)[0] != 98):
            raise RuntimeError("Invalid BC7 DDS output")
        with Image.open(dds) as decoded:
            decoded.load()
            if decoded.size != (3840, 2160):
                raise RuntimeError("DDS decode failed")
        shutil.copyfile(dds, stage / "pic1.dds")
        if output.exists():
            raise FileExistsError(output)
        stage.rename(output)
    print("Artwork validated: 512x512 PNG and two 3840x2160 BC7 DDS files", flush=True)
    return output

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    for name in ("icon", "background", "output"):
        p.add_argument(name)
    convert(**vars(p.parse_args()))
