#!/usr/bin/env python3
"""Extract the main icon from the reference Windows PE and build Linux assets."""

from __future__ import annotations

import struct
import sys
from pathlib import Path

from PIL import Image


class PE:
    def __init__(self, data: bytes):
        self.data = data
        self.sections: list[tuple[int, int, int, int]] = []
        self.resource_rva = 0
        self.resource_size = 0
        self._parse()

    def _u16(self, offset: int) -> int:
        return struct.unpack_from("<H", self.data, offset)[0]

    def _u32(self, offset: int) -> int:
        return struct.unpack_from("<I", self.data, offset)[0]

    def _parse(self) -> None:
        pe_offset = self._u32(0x3C)
        if self.data[pe_offset : pe_offset + 4] != b"PE\0\0":
            raise ValueError("not a PE file")
        coff = pe_offset + 4
        section_count = self._u16(coff + 2)
        optional_size = self._u16(coff + 16)
        optional = coff + 20
        magic = self._u16(optional)
        data_dir = optional + (112 if magic == 0x20B else 96)
        self.resource_rva = self._u32(data_dir + 2 * 8)
        self.resource_size = self._u32(data_dir + 2 * 8 + 4)

        section_table = optional + optional_size
        for index in range(section_count):
            base = section_table + index * 40
            virtual_size = self._u32(base + 8)
            virtual_address = self._u32(base + 12)
            raw_size = self._u32(base + 16)
            raw_pointer = self._u32(base + 20)
            self.sections.append((virtual_address, virtual_size, raw_pointer, raw_size))

    def offset(self, rva: int) -> int:
        for virtual_address, virtual_size, raw_pointer, raw_size in self.sections:
            if virtual_address <= rva < virtual_address + max(virtual_size, raw_size):
                return raw_pointer + (rva - virtual_address)
        raise ValueError(f"RVA {rva:#x} is not inside a section")

    def resource_directory(self, base: int, relative: int, depth: int = 0):
        """Yield (type, name, language, data_offset, data_size)."""
        if depth > 8:
            return
        directory = base + relative
        named = self._u16(directory + 12)
        ids = self._u16(directory + 14)
        for index in range(named + ids):
            entry = directory + 16 + index * 8
            name = self._u32(entry)
            child = self._u32(entry + 4)
            if child & 0x80000000:
                yield from self.resource_directory(base, child & 0x7FFFFFFF, depth + 1)
            else:
                data_entry = base + child
                data_rva = self._u32(data_entry)
                data_size = self._u32(data_entry + 4)
                yield name, data_rva, data_size


def build_ico(pe: PE, output: Path) -> dict[int, bytes]:
    base = pe.offset(pe.resource_rva)

    # Explicit two-level traversal: type -> id -> language.
    entries: dict[int, dict[int, tuple[int, int]]] = {}
    directory = base
    named = pe._u16(directory + 12)
    ids = pe._u16(directory + 14)
    for index in range(named + ids):
        type_entry = directory + 16 + index * 8
        type_id = pe._u32(type_entry)
        type_child = pe._u32(type_entry + 4)
        if not (type_child & 0x80000000):
            continue
        type_dir = base + (type_child & 0x7FFFFFFF)
        count_named = pe._u16(type_dir + 12)
        count_ids = pe._u16(type_dir + 14)
        for item in range(count_named + count_ids):
            id_entry = type_dir + 16 + item * 8
            resource_id = pe._u32(id_entry)
            resource_child = pe._u32(id_entry + 4)
            if resource_child & 0x80000000:
                language_dir = base + (resource_child & 0x7FFFFFFF)
                lang_named = pe._u16(language_dir + 12)
                lang_ids = pe._u16(language_dir + 14)
                for lang_index in range(lang_named + lang_ids):
                    lang_entry = language_dir + 16 + lang_index * 8
                    data_entry = base + pe._u32(lang_entry + 4)
                    data_rva = pe._u32(data_entry)
                    data_size = pe._u32(data_entry + 4)
                    entries.setdefault(type_id, {})[resource_id] = (data_rva, data_size)
                    break
            else:
                data_entry = base + resource_child
                data_rva = pe._u32(data_entry)
                data_size = pe._u32(data_entry + 4)
                entries.setdefault(type_id, {})[resource_id] = (data_rva, data_size)

    groups = entries.get(14, {})
    icons = entries.get(3, {})
    if not groups:
        raise ValueError("no RT_GROUP_ICON resource found")

    best_group = None
    best_score = -1
    best_entries = None
    for group_id, (rva, size) in groups.items():
        offset = pe.offset(rva)
        blob = pe.data[offset : offset + size]
        if len(blob) < 6:
            continue
        reserved, icon_type, count = struct.unpack_from("<HHH", blob, 0)
        if reserved != 0 or icon_type != 1 or count == 0:
            continue
        group_entries = []
        cursor = 6
        for _ in range(count):
            if cursor + 14 > len(blob):
                break
            width, height, colors, res, planes, bits, bytes_in_res, icon_id = struct.unpack_from(
                "<BBBBHHIH", blob, cursor
            )
            group_entries.append(
                (width, height, colors, res, planes, bits, bytes_in_res, icon_id)
            )
            cursor += 14
        score = max((entry[0] or 256) for entry in group_entries) * 1000 + len(group_entries)
        if score > best_score:
            best_score = score
            best_group = group_id
            best_entries = group_entries

    if not best_entries:
        raise ValueError("empty icon group")

    payloads: list[tuple[tuple[int, int, int, int, int, int, int, int], bytes]] = []
    for entry in best_entries:
        icon_id = entry[7]
        if icon_id not in icons:
            continue
        rva, size = icons[icon_id]
        offset = pe.offset(rva)
        payloads.append((entry, pe.data[offset : offset + size]))

    if not payloads:
        raise ValueError("icon group references no RT_ICON resources")

    header = struct.pack("<HHH", 0, 1, len(payloads))
    directory_entries = bytearray()
    image_data = bytearray()
    data_offset = 6 + 16 * len(payloads)
    for (width, height, colors, res, planes, bits, bytes_in_res, icon_id), payload in payloads:
        if len(payload) != bytes_in_res:
            bytes_in_res = len(payload)
        directory_entries += struct.pack(
            "<BBBBHHII", width, height, colors, res, planes, bits, bytes_in_res, data_offset
        )
        image_data += payload
        data_offset += len(payload)

    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(header + directory_entries + image_data)
    return {entry[0] or 256: payload for (entry, payload) in payloads}


def main() -> int:
    if len(sys.argv) != 3:
        print(f"usage: {sys.argv[0]} <everything.exe> <data-dir>", file=sys.stderr)
        return 2
    source = Path(sys.argv[1])
    data_dir = Path(sys.argv[2])
    pe = PE(source.read_bytes())
    ico_path = data_dir / "everything.ico"
    payloads = build_ico(pe, ico_path)

    icons_dir = data_dir / "icons"
    icons_dir.mkdir(parents=True, exist_ok=True)
    image = Image.open(ico_path)
    base = image.convert("RGBA")
    for size in (16, 24, 32, 48, 64, 128, 256):
        target = icons_dir / f"everything-{size}.png"
        resized = base.resize((size, size), Image.Resampling.LANCZOS)
        resized.save(target)
        print(f"wrote {target}")

    header_path = data_dir.parent / "src" / "app" / "WindowIcon.h"
    pixels = base.resize((64, 64), Image.Resampling.LANCZOS).convert("RGBA").tobytes()
    lines = [
        "#pragma once",
        "",
        "namespace el {",
        "",
        "inline constexpr int kWindowIconSize = 64;",
        "inline constexpr unsigned char kWindowIconPixels[] = {",
    ]
    for start in range(0, len(pixels), 16):
        chunk = ", ".join(f"0x{value:02x}" for value in pixels[start : start + 16])
        lines.append(f"    {chunk},")
    lines += ["};", "", "} // namespace el", ""]
    header_path.parent.mkdir(parents=True, exist_ok=True)
    header_path.write_text("\n".join(lines))
    print(f"wrote {header_path}")
    print(f"wrote {ico_path}")
    print(f"icon frames: {', '.join(str(size) for size in sorted(payloads))}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
