#!/usr/bin/env python3
"""Checks a game exported for the Switch, the PS4 or the PS5 against the game
it was made from.

    verify-console-export.py switch <game.nro> <Resources folder> [runtime.nro]
    verify-console-export.py ps4 <folder> <Resources folder> [runtime folder]
    verify-console-export.py ps5 <folder> <Resources folder> [runtime folder]
    verify-console-export.py xbox-series <folder> <Resources folder> [runtime folder]

It reads what the export wrote the way the machine's own software does,
without any of the engine's code:

  switch  the NRO header, and that the program ends where the asset section
          starts; the asset section; the NACP, and that its name, author and
          version are the game's; the icon, which has to be a 256x256 JPEG;
          and the RomFS, finding Data.hatch the two ways libnx can -- through
          the root directory's list of files and through the file hash table.
  ps4     every file a package needs; PARAM.SFO, its values and that they are
          sorted; the content ID and the title ID; and pkg.gp4, which has to
          list exactly the files that are there.
  ps5     eboot.elf, the icon, and homebrew.js, whose title has to be the
          game's and which has to start eboot.elf.

Then, for all three, every entry in Data.hatch is unpacked and compared byte
for byte with the file in the Resources folder that has the same name, so
nothing is missing, nothing is extra and nothing changed on the way. Given the
runtime the export was made from, it also checks the engine was copied across
untouched.

It knows the formats from the files themselves, which is the point: if this
and the exporter disagree, one of them has the format wrong.
"""

import json
import os
import re
import struct
import sys
import xml.etree.ElementTree as ElementTree
import zlib

ROMFS_NONE = 0xFFFFFFFF
NACP_SIZE = 0x4000


def fail(message):
    print("FAIL: " + message)
    sys.exit(1)


def read(path):
    with open(path, "rb") as f:
        return f.read()


# ---- the game ----

def game_info(resources):
    """What GameConfig.xml says, the way the engine reads it."""
    info = {"title": "Hatch Game Engine", "developer": "", "version": "1.0",
            "description": "", "identifier": None}

    config = os.path.join(resources, "GameConfig.xml")
    if not os.path.exists(config):
        return info

    root = ElementTree.parse(config).getroot()

    def text(tag):
        node = root.find(tag)
        return node.text.strip() if node is not None and node.text else ""

    info["title"] = text("gameTitle") or text("name") or info["title"]
    info["developer"] = text("developer")
    info["description"] = text("description")
    info["identifier"] = text("gameIdentifier") or None

    version = root.find("version")
    if version is not None and version.text and version.text.strip() and len(version) == 0:
        info["version"] = version.text.strip()

    return info


def cut_utf8(text, limit):
    """Text cut, between characters, to fit in limit bytes."""
    data = text.encode("utf-8")
    if len(data) <= limit:
        return text
    data = data[:limit]
    while data and (data[-1] & 0xC0) == 0x80:
        data = data[:-1]
    # A lead byte left without what follows it goes too.
    if data and data[-1] >= 0xC0:
        data = data[:-1]
    return data.decode("utf-8")


def read_hatch(data):
    if data[:5] != b"HATCH":
        fail("Data.hatch does not start with HATCH")

    count = struct.unpack_from("<H", data, 8)[0]
    entries = {}
    for i in range(count):
        name_hash, offset, size, flags, stored = struct.unpack_from("<IQQIQ", data, 10 + i * 32)
        if flags != 0:
            fail("entry %08x is encrypted, which an export never does" % name_hash)

        body = data[offset:offset + stored]
        if len(body) != stored:
            fail("entry %08x runs past the end of Data.hatch" % name_hash)

        if stored != size:
            body = zlib.decompress(body)
            if len(body) != size:
                fail("entry %08x unpacks to %d bytes, not %d" % (name_hash, len(body), size))

        if name_hash in entries:
            fail("entry %08x is in Data.hatch twice" % name_hash)
        entries[name_hash] = body

    return entries


def compare_with_resources(hatch, resources):
    entries = read_hatch(hatch)
    print("Data.hatch: %d bytes, %d entries" % (len(hatch), len(entries)))

    checked = 0
    for directory, _, files in os.walk(resources):
        for filename in files:
            if filename.startswith("."):
                continue

            path = os.path.join(directory, filename)
            name = os.path.relpath(path, resources).replace(os.sep, "/")
            name_hash = zlib.crc32(name.encode("utf-8"))

            if name_hash not in entries:
                fail("%s is not in Data.hatch" % name)
            if entries.pop(name_hash) != read(path):
                fail("%s is not the same in Data.hatch" % name)

            checked += 1

    if entries:
        fail("Data.hatch has %d entries no file in the Resources folder matches" % len(entries))

    print("OK: %d file(s) match the Resources folder byte for byte" % checked)


def png_size(data, what):
    if data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR":
        fail("%s is not a PNG" % what)

    # Every chunk's CRC has to hold, or a strict decoder gives up.
    offset = 8
    while offset < len(data):
        length = struct.unpack_from(">I", data, offset)[0]
        chunk = data[offset + 4:offset + 8 + length]
        crc = struct.unpack_from(">I", data, offset + 8 + length)[0]
        if zlib.crc32(chunk) != crc:
            fail("%s has a %s chunk with the wrong CRC" % (what, chunk[:4].decode("latin-1")))
        if chunk[:4] == b"IEND":
            break
        offset += 12 + length

    return struct.unpack_from(">II", data, 16)


# ---- Switch ----

def jpeg_size(data, what):
    if data[:2] != b"\xff\xd8" or data[-2:] != b"\xff\xd9":
        fail("%s is not a JPEG" % what)

    offset = 2
    while offset + 4 <= len(data):
        if data[offset] != 0xFF:
            fail("%s has a broken marker at %#x" % (what, offset))
        marker = data[offset + 1]
        length = struct.unpack_from(">H", data, offset + 2)[0]
        if marker in (0xC0, 0xC1, 0xC2):
            height, width = struct.unpack_from(">HH", data, offset + 5)
            return width, height
        offset += 2 + length

    fail("%s has no frame header" % what)


def switch_romfs_hash(parent, name):
    value = parent ^ 123456789
    for byte in name:
        value = ((value >> 5) | (value << 27)) & 0xFFFFFFFF
        value ^= byte
    return value


def find_in_switch_romfs(romfs, wanted):
    (header_size, dir_hash_off, dir_hash_size, dir_off, dir_size, file_hash_off,
     file_hash_size, file_off, file_size, data_off) = struct.unpack_from("<10Q", romfs, 0)

    if header_size != 0x50:
        fail("RomFS header is %#x bytes, not 0x50" % header_size)
    for name, offset, size in (("directory hash table", dir_hash_off, dir_hash_size),
                               ("directory table", dir_off, dir_size),
                               ("file hash table", file_hash_off, file_hash_size),
                               ("file table", file_off, file_size)):
        if offset + size > len(romfs):
            fail("the RomFS %s runs past its end" % name)

    name = wanted.encode("utf-8")

    def file_entry(offset):
        parent, sibling, data_offset, data_size, next_hash, name_len = struct.unpack_from(
            "<IIQQII", romfs, file_off + offset)
        entry_name = romfs[file_off + offset + 0x20:file_off + offset + 0x20 + name_len]
        return parent, sibling, data_offset, data_size, next_hash, entry_name

    # Through the root directory: its first file, then each one's sibling.
    _, _, _, child_file, _, root_name_len = struct.unpack_from("<6I", romfs, dir_off)
    if root_name_len != 0:
        fail("the root directory has a name")

    root_buckets = dir_hash_size // 4
    root_hash = switch_romfs_hash(0, b"") % root_buckets
    if struct.unpack_from("<I", romfs, dir_hash_off + 4 * root_hash)[0] != 0:
        fail("the root directory cannot be found through the RomFS hash table")

    by_listing = None
    offset = child_file
    while offset != ROMFS_NONE:
        _, sibling, data_offset, data_size, _, entry_name = file_entry(offset)
        if entry_name == name:
            by_listing = (data_offset, data_size)
            break
        offset = sibling

    # Through the hash table, which is how libnx opens a file by path.
    buckets = file_hash_size // 4
    offset = struct.unpack_from("<I", romfs, file_hash_off + 4 * (switch_romfs_hash(0, name) % buckets))[0]
    by_hash = None
    while offset != ROMFS_NONE:
        parent, _, data_offset, data_size, next_hash, entry_name = file_entry(offset)
        if parent == 0 and entry_name == name:
            by_hash = (data_offset, data_size)
            break
        offset = next_hash

    if by_listing is None:
        fail("%s is not in the RomFS root's list of files" % wanted)
    if by_hash is None:
        fail("%s cannot be found through the RomFS hash table" % wanted)
    if by_listing != by_hash:
        fail("the two ways of finding %s disagree" % wanted)

    data_offset, data_size = by_hash
    start = data_off + data_offset
    if start + data_size > len(romfs):
        fail("%s runs past the end of the RomFS" % wanted)

    return romfs[start:start + data_size]


def verify_switch(path, resources, runtime_path):
    exported = read(path)
    if len(exported) < 0x80 or exported[0x10:0x14] != b"NRO0":
        fail("not an NRO file")

    end = struct.unpack_from("<I", exported, 0x18)[0]
    if end > len(exported) or exported[end:end + 4] != b"ASET":
        fail("there is no asset section where the program ends (%#x)" % end)

    version, icon_off, icon_size, nacp_off, nacp_size, romfs_off, romfs_size = struct.unpack_from(
        "<IQQQQQQ", exported, end + 4)
    if version != 0:
        fail("the asset section is version %d, not 0" % version)
    assets = exported[end:]
    for name, offset, size in (("icon", icon_off, icon_size), ("NACP", nacp_off, nacp_size),
                               ("RomFS", romfs_off, romfs_size)):
        if size and offset + size > len(assets):
            fail("the %s runs past the end of the file" % name)
    if romfs_size == 0:
        fail("there is no RomFS")
    if end + romfs_off + romfs_size != len(exported):
        fail("the file does not end where the RomFS does")

    if runtime_path:
        runtime = read(runtime_path)
        runtime_end = struct.unpack_from("<I", runtime, 0x18)[0]
        if runtime_end != end or exported[:end] != runtime[:runtime_end]:
            fail("the program is not the runtime's")
        print("program: %d bytes, the same as the runtime's" % end)

    platform = "the Switch (libnx)"
    mod0 = struct.unpack_from("<I", exported, 4)[0]
    if exported[mod0:mod0 + 4] == b"MOD0":
        offset = mod0 + 0x1C
        for _ in range(8):
            magic = exported[offset:offset + 4]
            if magic == b"OUN0":
                which = struct.unpack_from("<I", exported, offset + 4)[0]
                platform = {1: "the Switch (libounce)", 2: "the Switch 2 (libounce)"}.get(which, "machine %d" % which)
                break
            if magic[:3] != b"LNY":
                break
            offset += 0xC
    print("runtime: built for %s" % platform)

    # The NACP: the game's name and author in every language, and its version.
    if nacp_size != NACP_SIZE:
        fail("the NACP is %#x bytes, not %#x" % (nacp_size, NACP_SIZE))
    nacp = assets[nacp_off:nacp_off + nacp_size]

    info = game_info(resources)
    want_name = cut_utf8(info["title"], 0x1FF)
    want_author = cut_utf8(info["developer"] or "Unknown", 0xFF)
    for language in range(16):
        entry = nacp[language * 0x300:(language + 1) * 0x300]
        name = entry[:0x200].split(b"\0")[0].decode("utf-8")
        author = entry[0x200:0x300].split(b"\0")[0].decode("utf-8")
        if (name, author) != (want_name, want_author):
            fail("language %d says %r by %r, but GameConfig.xml says %r by %r"
                 % (language, name, author, want_name, want_author))
    display_version = nacp[0x3060:0x3070].split(b"\0")[0].decode("utf-8")
    if display_version != cut_utf8(info["version"], 0xF):
        fail("the NACP's version is %r, not %r" % (display_version, info["version"]))
    if nacp[0x3215] != 0:
        fail("the NACP says its names are compressed")
    print("NACP: %r by %r, version %r" % (want_name, want_author, display_version))

    # The Homebrew Menu only shows an icon that is a 256x256 JPEG.
    if icon_size:
        icon = assets[icon_off:icon_off + icon_size]
        size = jpeg_size(icon, "the icon")
        if size != (256, 256):
            fail("the icon is %dx%d, not 256x256" % size)
        print("icon: a %dx%d JPEG, %d bytes" % (size[0], size[1], icon_size))

    hatch = find_in_switch_romfs(assets[romfs_off:romfs_off + romfs_size], "Data.hatch")
    compare_with_resources(hatch, resources)


# ---- PS4 ----

def read_sfo(data):
    if data[:4] != b"\0PSF":
        fail("PARAM.SFO does not start with \\0PSF")

    version, key_table, data_table, count = struct.unpack_from("<IIII", data, 4)
    values = {}
    names = []
    for i in range(count):
        key_offset, kind, length, max_length, data_offset = struct.unpack_from("<HHIII", data, 0x14 + 0x10 * i)
        name_start = key_table + key_offset
        name = data[name_start:data.index(b"\0", name_start)].decode("ascii")
        if length > max_length:
            fail("PARAM.SFO's %s is longer than its slot" % name)

        body = data[data_table + data_offset:data_table + data_offset + length]
        if kind == 0x0404:
            if length != 4:
                fail("PARAM.SFO's %s is a number of %d bytes" % (name, length))
            value = struct.unpack("<I", body)[0]
        elif kind == 0x0204:
            if not body.endswith(b"\0"):
                fail("PARAM.SFO's %s is not terminated" % name)
            value = body[:-1].decode("utf-8")
        else:
            fail("PARAM.SFO's %s has the type %#x" % (name, kind))

        names.append(name)
        values[name] = value

    if names != sorted(names):
        fail("PARAM.SFO's values are not sorted by name, so the PS4 would not find them all")

    return values


def verify_ps4(folder, resources, runtime):
    required = ["eboot.bin", "sce_module/libc.prx", "sce_module/libSceFios2.prx",
                "sce_sys/about/right.sprx", "sce_sys/param.sfo", "sce_sys/icon0.png",
                "Data.hatch", "pkg.gp4"]
    for name in required:
        if not os.path.isfile(os.path.join(folder, name)):
            fail("%s is missing" % name)

    if read(os.path.join(folder, "eboot.bin"))[:4] != b"\x4f\x15\x3d\x1d":
        fail("eboot.bin is not a SELF")

    if runtime:
        for name in ["eboot.bin", "sce_module/libc.prx", "sce_module/libSceFios2.prx",
                     "sce_sys/about/right.sprx"]:
            if read(os.path.join(folder, name)) != read(os.path.join(runtime, name)):
                fail("%s is not the runtime's" % name)
        print("runtime: eboot.bin and the modules are the runtime's")

    size = png_size(read(os.path.join(folder, "sce_sys/icon0.png")), "icon0.png")
    if size != (512, 512):
        fail("icon0.png is %dx%d, not 512x512" % size)

    sfo = read_sfo(read(os.path.join(folder, "sce_sys/param.sfo")))
    info = game_info(resources)

    title_id = sfo.get("TITLE_ID", "")
    if not re.fullmatch(r"[A-Z]{4}[0-9]{5}", title_id):
        fail("the title ID %r is not four capital letters and five digits" % title_id)
    content_id = sfo.get("CONTENT_ID", "")
    if not re.fullmatch(r"[A-Z]{2}[0-9]{4}-" + title_id + r"_00-[A-Z0-9]{16}", content_id):
        fail("the content ID %r does not hold the title ID %r" % (content_id, title_id))

    # A title ID the export made itself comes from the game's identifier.
    if info["identifier"]:
        expected = "HTCH%05d" % (zlib.crc32(info["identifier"].encode("utf-8")) % 100000)
        label = re.sub(r"[^A-Z0-9]", "", info["identifier"].upper())[:16].ljust(16, "0")
        if title_id.startswith("HTCH") and title_id != expected:
            fail("the title ID is %r, but the game's identifier makes %r" % (title_id, expected))
        if not content_id.endswith("-" + label):
            fail("the content ID %r does not end with the game's label %r" % (content_id, label))

    expected = {
        "APP_TYPE": 1,
        "ATTRIBUTE": 0,
        "CATEGORY": "gd",
        "DOWNLOAD_DATA_SIZE": 0,
        "SYSTEM_VER": 0,
        "TITLE": cut_utf8(info["title"], 127),
    }
    for name, value in expected.items():
        if sfo.get(name) != value:
            fail("PARAM.SFO's %s is %r, not %r" % (name, sfo.get(name), value))
    for name in ("APP_VER", "VERSION"):
        if not re.fullmatch(r"[0-9]{2}\.[0-9]{2}", sfo.get(name, "")):
            fail("PARAM.SFO's %s, %r, is not a version like 01.00" % (name, sfo.get(name)))
    print("PARAM.SFO: %r, %s, %s, version %s" % (sfo["TITLE"], title_id, content_id, sfo["APP_VER"]))

    # pkg.gp4 lists every file there is, and nothing else, and every folder
    # they are in.
    gp4 = ElementTree.parse(os.path.join(folder, "pkg.gp4")).getroot()
    package = gp4.find("volume/package")
    if package is None or package.get("content_id") != content_id:
        fail("pkg.gp4's content ID is not PARAM.SFO's")

    listed = set()
    for entry in gp4.findall("files/file"):
        target, origin = entry.get("targ_path"), entry.get("orig_path")
        if target != origin:
            fail("pkg.gp4 puts %s at %s" % (origin, target))
        if not os.path.isfile(os.path.join(folder, origin)):
            fail("pkg.gp4 lists %s, which is not there" % origin)
        listed.add(target)

    present = set()
    for directory, _, files in os.walk(folder):
        for filename in files:
            name = os.path.relpath(os.path.join(directory, filename), folder).replace(os.sep, "/")
            if name != "pkg.gp4":
                present.add(name)
    if listed != present:
        fail("pkg.gp4 lists %s; the folder has %s" % (sorted(listed), sorted(present)))

    folders = set()

    def walk(node, prefix):
        for child in node.findall("dir"):
            name = prefix + child.get("targ_name")
            folders.add(name)
            walk(child, name + "/")
    walk(gp4.find("rootdir"), "")
    needed = {name.rsplit("/", 1)[0] for name in listed if "/" in name}
    needed |= {"/".join(name.split("/")[:i]) for name in needed for i in range(1, name.count("/") + 1)}
    if needed != folders:
        fail("pkg.gp4's folders are %s, not %s" % (sorted(folders), sorted(needed)))
    print("pkg.gp4: %d files in %d folders" % (len(listed), len(folders)))

    compare_with_resources(read(os.path.join(folder, "Data.hatch")), resources)


# ---- PS5 ----

def verify_ps5(folder, resources, runtime):
    for name in ["eboot.elf", "Data.hatch", "homebrew.js"]:
        if not os.path.isfile(os.path.join(folder, name)):
            fail("%s is missing" % name)

    elf = read(os.path.join(folder, "eboot.elf"))
    if elf[:4] != b"\x7fELF" or elf[4] != 2 or elf[5] != 1 or struct.unpack_from("<H", elf, 0x12)[0] != 0x3E:
        fail("eboot.elf is not a 64-bit x86-64 ELF")
    if runtime:
        program = os.path.join(runtime, "eboot.elf") if os.path.isdir(runtime) else runtime
        if elf != read(program):
            fail("eboot.elf is not the runtime's")
        print("runtime: eboot.elf is the runtime's, %d bytes" % len(elf))

    # The launcher does without an icon, so an export may too.
    icon = os.path.join(folder, "sce_sys/icon0.png")
    if os.path.isfile(icon):
        print("icon: a %dx%d PNG" % png_size(read(icon), "icon0.png"))
    else:
        print("icon: none")

    # homebrew.js is JavaScript, but the strings in it are written the way
    # JSON writes them, so they can be read back as JSON.
    script = read(os.path.join(folder, "homebrew.js")).decode("utf-8")
    match = re.search(r'mainText: ("(?:[^"\\]|\\.)*")', script)
    if not match:
        fail("homebrew.js has no mainText")
    title = json.loads(match.group(1))
    info = game_info(resources)
    if title != info["title"]:
        fail("homebrew.js calls the game %r, but GameConfig.xml says %r" % (title, info["title"]))
    if 'path: WORKDIR + "/eboot.elf"' not in script or "cwd: WORKDIR" not in script:
        fail("homebrew.js does not start eboot.elf in its own folder")
    print("homebrew.js: %r" % title)

    compare_with_resources(read(os.path.join(folder, "Data.hatch")), resources)


# ---- Xbox Series X|S (UWP) ----

def verify_xbox_series(folder, resources, runtime):
    for name in ["AppxManifest.xml", "Data.hatch"]:
        if not os.path.isfile(os.path.join(folder, name)):
            fail("%s is missing" % name)

    for forbidden in ["AppxBlockMap.xml", "AppxSignature.p7x", "[Content_Types].xml", "AppxMetadata"]:
        if os.path.exists(os.path.join(folder, forbidden)):
            fail("%s should not be in the exported folder" % forbidden)

    exes = [f for f in os.listdir(folder) if f.lower().endswith(".exe") and os.path.isfile(os.path.join(folder, f))]
    if not exes:
        fail("no .exe in exported folder")
    if runtime:
        for exe in exes:
            rt_exe = os.path.join(runtime, exe)
            if not os.path.isfile(rt_exe):
                fail("runtime has no %s" % exe)
            if read(os.path.join(folder, exe)) != read(rt_exe):
                fail("%s is not the runtime's" % exe)
            print("runtime: %s is the runtime's, %d bytes" % (exe, os.path.getsize(rt_exe)))

    expected_icons = {
        "Assets/Square150x150Logo.png": (150, 150),
        "Assets/Square44x44Logo.png": (44, 44),
        "Assets/StoreLogo.png": (50, 50),
        "Assets/Wide310x150Logo.png": (310, 150),
        "Assets/SplashScreen.png": (620, 300),
    }
    for rel, dims in expected_icons.items():
        path = os.path.join(folder, rel)
        if not os.path.isfile(path):
            fail("%s is missing" % rel)
        actual = png_size(read(path), rel)
        if actual != dims:
            fail("%s is %dx%d, expected %dx%d" % (rel, actual[0], actual[1], dims[0], dims[1]))
    print("icons: all 5 UWP assets present with expected dimensions")

    ns = {
        "m": "http://schemas.microsoft.com/appx/manifest/foundation/windows10",
        "uap": "http://schemas.microsoft.com/appx/manifest/uap/windows10",
    }
    manifest = ElementTree.fromstring(read(os.path.join(folder, "AppxManifest.xml")).decode("utf-8"))
    identity = manifest.find("m:Identity", ns)
    if identity is None or not (identity.get("Name") or "").startswith("Hatch."):
        fail("AppxManifest.xml Identity/@Name must start with 'Hatch.'")

    info = game_info(resources)
    expected_desc = info["description"] or info["title"]
    disp = manifest.findtext("m:Properties/m:DisplayName", default="", namespaces=ns)
    if disp != info["title"]:
        fail("AppxManifest.xml DisplayName is %r, expected %r" % (disp, info["title"]))
    pub_disp = manifest.findtext("m:Properties/m:PublisherDisplayName", default="", namespaces=ns)
    if pub_disp != info["developer"]:
        fail("AppxManifest.xml PublisherDisplayName is %r, expected %r" % (pub_disp, info["developer"]))
    vis = manifest.find("m:Applications/m:Application/uap:VisualElements", ns)
    if vis is None:
        fail("AppxManifest.xml is missing uap:VisualElements")
    if vis.get("DisplayName") != info["title"]:
        fail("uap:VisualElements DisplayName is %r, expected %r" % (vis.get("DisplayName"), info["title"]))
    if vis.get("Description") != expected_desc:
        fail("uap:VisualElements Description is %r, expected %r" % (vis.get("Description"), expected_desc))
    print("AppxManifest.xml: %s (%r)" % (identity.get("Name"), disp))

    compare_with_resources(read(os.path.join(folder, "Data.hatch")), resources)


def main():
    if len(sys.argv) < 4 or sys.argv[1] not in ("switch", "ps4", "ps5", "xbox-series"):
        print(__doc__)
        sys.exit(2)

    kind, path, resources = sys.argv[1:4]
    runtime = sys.argv[4] if len(sys.argv) > 4 else None

    if kind == "switch":
        verify_switch(path, resources, runtime)
    elif kind == "ps4":
        verify_ps4(path, resources, runtime)
    elif kind == "ps5":
        verify_ps5(path, resources, runtime)
    else:
        verify_xbox_series(path, resources, runtime)


if __name__ == "__main__":
    main()
