"""Build Windows COFF resources using the artwork of our current Windows cursor."""
from io import BytesIO
from pathlib import Path
from struct import pack, unpack_from, pack_into
from xml.etree import ElementTree
import sys

import numpy as np
from PIL import Image, ImageFilter

HERE = Path(__file__).resolve().parent
OUTPUT = HERE / "app" / "resource_windows_amd64.syso"
CHECK = HERE / "resource-check"
SIZES = (16, 20, 24, 32, 40, 48, 64, 96, 128, 256)
MANIFEST = (HERE / "windows" / "BlueGlide.manifest").read_bytes()


def align(data, size=4):
    return data + b"\x00" * (-len(data) % size)


def version_resource():
    def u(s):
        return (s + "\x00").encode("utf-16le")

    def block(name, value=b"", children=(), text=False):
        header = pack("<HHH", 0, len(value) // (2 if text else 1), int(text))
        data = align(header + u(name)) + value
        for child in children:
            data = align(data) + child
        return pack("<H", len(data)) + data[2:]

    properties = {
        "FileDescription": "BlueGlide",
        "FileVersion": "1.3.0.0",
        "ProductName": "BlueGlide",
        "InternalName": "BlueGlide",
        "OriginalFilename": "BlueGlide.exe",
        "ProductVersion": "1.3.0.0",
    }
    strings = [block(k, u(v), text=True) for k, v in properties.items()]
    table = block("080404B0", children=strings, text=True)
    stringinfo = block("StringFileInfo", children=[table], text=True)
    varinfo = block("VarFileInfo", children=[block("Translation", pack("<HH", 0x804, 1200))], text=True)
    fixed = pack("<13I", 0xFEEF04BD, 0x00010000, (1 << 16) + 3, 0, (1 << 16) + 3, 0,
                 0x3F, 0, 0x00040004, 1, 0, 0, 0)
    return block("VS_VERSION_INFO", fixed, [stringinfo, varinfo])


def original():
    data = (HERE / "artwork" / "Original.cur").read_bytes()
    count, = unpack_from("<H", data, 4)
    entries = [unpack_from("<BBBBHHII", data, 6 + 16 * i) for i in range(count)]
    n, h, _, _, _, _, _, start = max(entries)
    assert n == h == 128
    return Image.frombytes("RGBA", (n, n), data[start + 40:start + 40 + n*n*4], "raw", "BGRA", 0, -1)


def build_tile(src):
    n = 768
    y, x = (np.indices((n, n), dtype=np.float32) + .5) / n
    # Rounded tile with soft directional light in its upper-left corner.
    def distance(a, b, w=.466, h=.466, r=.221):
        dx = abs(x - a) - w + r
        dy = abs(y - b) - h + r
        return np.hypot(np.maximum(dx, 0), np.maximum(dy, 0)) + np.minimum(np.maximum(dx, dy), 0) - r
    d = distance(.50, .49)
    l = np.clip(x*.39 + y*.72 - .06, 0, 1)
    stops = [.0, .31, .67, .98]
    palette = [(111, 222, 255), (42, 171, 255), (32, 113, 240), (23, 66, 176)]
    rgb = np.stack([np.interp(l, stops, [p[ch] for p in palette]) for ch in range(3)], axis=-1)
    rgb += (np.clip((d+.011)/.003, 0, 1) * (1 - 2*y))[:, :, None]*56
    rgb = np.clip(rgb, 0, 255).astype("uint8")
    alpha = np.uint8(255 * np.clip(.5 - n*d, 0, 1))
    bg = Image.fromarray(np.dstack((rgb, alpha)))
    cast = Image.new("RGBA", bg.size, (11,45,111,0))
    shadow = Image.new("L", bg.size)
    shadow.paste(bg.getchannel("A"), (0, int(n*.014)))
    cast.putalpha(shadow.filter(ImageFilter.GaussianBlur(n*.011)).point(lambda p: p*.36))
    cast.alpha_composite(bg)
    cur = src.resize((n,n), Image.Resampling.LANCZOS)
    px, py = round(n*.029), round(n*.051)
    # Keep the exact navy arrow readable at 16 px by reinforcing the icy rim.
    body = cur.getchannel("A").point(lambda p:max(0,min(255,(p-130)*3)))
    edge = body.filter(ImageFilter.MaxFilter(15)).filter(ImageFilter.GaussianBlur(2))
    shade = Image.new("RGBA", (n,n), (3,27,84,0))
    shade.putalpha(edge.filter(ImageFilter.GaussianBlur(n*.03)).point(lambda p:p*.47))
    cast.alpha_composite(shade, (px + 1, py+round(n*.027)))
    outline = Image.new("RGBA", cur.size, (241,252,255,0))
    outline.putalpha(edge)
    cast.alpha_composite(outline,(px,py))
    cast.alpha_composite(cur,(px,py))
    return cast


def icon_bytes(im):
    n = im.width
    if n >= 128:
        out = BytesIO()
        im.save(out, "PNG", optimize=True)
        return out.getvalue()
    raw = im.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    color = raw.tobytes("raw", "BGRA")
    bits = np.zeros((n, ((n+31)//32)*4), np.uint8)
    bits[:, :(n+7)//8] = np.packbits(np.asarray(raw.getchannel("A")) == 0, axis=1)
    return pack("<IiiHHIIiiII",40,n,n*2,1,32,0,len(color),0,0,0,0) + color + bits.tobytes()


def build_resources(extra):
    tile = build_tile(original())
    by_id = {}
    group = pack("<HHH", 0, 1, len(SIZES))
    for index, n in enumerate(SIZES, start=1):
        frame = tile.resize((n,n), Image.Resampling.LANCZOS)
        raw = icon_bytes(frame)
        by_id[index] = {0: raw}
        group += pack("<BBBBHHIH", n%256, n%256, 0, 0, 1, 32, len(raw), index)
    CHECK.mkdir(exist_ok=True)
    proof = Image.new("RGB", (454, 280), "#F2F6FC")
    for n, x, y in [(256,12,12),(96,280,12),(48,393,30),(32,286,146),(24,340,146),(20,386,146),(16,423,146)]:
        im = tile.resize((n,n), Image.Resampling.LANCZOS)
        proof.paste(im,(x,y),im)
    proof.save(CHECK / "icon.png")
    ElementTree.fromstring(MANIFEST)
    resources = {3:by_id, 14:{1:{0:group}}, 16:{1:{0x804:version_resource()}}, 24:{1:{0:MANIFEST}}}
    if extra:
        resources[10] = {i:{0:raw} for i,raw in extra.items()}
    return resources


def rsrc_section(rows):
    section = bytearray()
    leaves = []
    relocs = []
    def store_directory(mapping):
        offset = len(section)
        section.extend(pack("<IIHHHH",0,0,0,0,0,len(mapping)))
        section.extend(bytes(8*len(mapping)))
        for i, (ident, obj) in enumerate(sorted(mapping.items())):
            entry = offset + 16 + i*8
            if isinstance(obj,dict):
                pack_into("<II",section,entry,ident,store_directory(obj)|0x80000000)
            else:
                pack_into("<I", section,entry,ident)
                leaves.append((entry+4, obj))
        return offset
    store_directory(rows)
    for entry, data in leaves:
        pos = len(section)
        pack_into("<I",section,entry,pos)
        relocs.append(pos)
        section.extend(pack("<IIII",0,len(data),0,0))
    for pos, (_,data) in zip(relocs,leaves):
        pack_into("<I",section,pos,len(section))
        section.extend(align(data,8))
    return bytes(section), relocs


def coff(section, relocs):
    # IMAGE_REL_AMD64_ADDR32NB resolves each payload address to its PE RVA.
    data_start = 60
    reloc_start = data_start+len(section)
    sym_start = reloc_start + len(relocs)*10
    header = pack("<HHIIIHH",0x8664,1,0,sym_start,2,0,0)
    table = pack("<8sIIIIIIHHI",b".rsrc",0,0,len(section),data_start,reloc_start,0,len(relocs),0,0x40300040)
    reloc = b"".join(pack("<IIH",addr,0,3) for addr in relocs)
    symbol = pack("<8sIhHBB",b".rsrc",0,1,0,3,1)
    aux = pack("<IHHIhB3x",len(section),len(relocs),0,0,0,0)
    strings = pack("<I",4)
    return header+table+section+reloc+symbol+aux+strings


if __name__ == "__main__":
    paths = [arg.split("=",1) for arg in sys.argv[1:]]
    extras = {int(k):Path(v).read_bytes() for k,v in paths}
    assert len(paths)==len(extras) and all(0<i<=65535 for i in extras)
    result = coff(*rsrc_section(build_resources(extras)))
    OUTPUT.parent.mkdir(exist_ok=True)
    OUTPUT.write_bytes(result)
    print(f"{OUTPUT.name} ({len(result)} bytes) generated with {len(SIZES)} icon sizes, manifest, version info, and {len(extras)} RCDATA resources.")
