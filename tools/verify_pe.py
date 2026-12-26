#!/usr/bin/env python3
"""Small, dependency-free PE verifier for the TH075 proxy build."""
from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path


class PEError(Exception):
    pass


def read_u16(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 2 > len(data):
        raise PEError(f"out-of-bounds 16-bit read at 0x{offset:X}")
    return struct.unpack_from("<H", data, offset)[0]


def read_u32(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 4 > len(data):
        raise PEError(f"out-of-bounds 32-bit read at 0x{offset:X}")
    return struct.unpack_from("<I", data, offset)[0]


def read_c_string(data: bytes, offset: int) -> str:
    if offset < 0 or offset >= len(data):
        raise PEError(f"invalid string offset 0x{offset:X}")
    end = data.find(b"\0", offset)
    if end < 0:
        raise PEError(f"unterminated string at 0x{offset:X}")
    return data[offset:end].decode("ascii", errors="replace")


def inspect_pe(path: Path) -> dict:
    data = path.read_bytes()
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise PEError("missing DOS MZ header")
    pe = read_u32(data, 0x3C)
    if data[pe:pe + 4] != b"PE\0\0":
        raise PEError("missing PE signature")

    machine = read_u16(data, pe + 4)
    section_count = read_u16(data, pe + 6)
    optional_size = read_u16(data, pe + 20)
    optional = pe + 24
    magic = read_u16(data, optional)
    if magic == 0x10B:
        data_directories = optional + 96
        architecture = "x86"
    elif magic == 0x20B:
        data_directories = optional + 112
        architecture = "x64"
    else:
        raise PEError(f"unsupported optional header magic 0x{magic:04X}")

    sections = []
    section_start = optional + optional_size
    for index in range(section_count):
        base = section_start + index * 40
        name = data[base:base + 8].split(b"\0", 1)[0].decode("ascii", "replace")
        virtual_size = read_u32(data, base + 8)
        virtual_address = read_u32(data, base + 12)
        raw_size = read_u32(data, base + 16)
        raw_pointer = read_u32(data, base + 20)
        sections.append((name, virtual_address, max(virtual_size, raw_size), raw_pointer))

    def rva_to_offset(rva: int) -> int:
        if rva == 0:
            return 0
        for _name, va, span, raw in sections:
            if va <= rva < va + span:
                result = raw + (rva - va)
                if result >= len(data):
                    break
                return result
        raise PEError(f"RVA 0x{rva:X} does not map to file data")

    exports = []
    export_rva = read_u32(data, data_directories)
    if export_rva:
        exp = rva_to_offset(export_rva)
        ordinal_base = read_u32(data, exp + 16)
        function_count = read_u32(data, exp + 20)
        name_count = read_u32(data, exp + 24)
        functions = rva_to_offset(read_u32(data, exp + 28))
        names = rva_to_offset(read_u32(data, exp + 32))
        name_ordinals = rva_to_offset(read_u32(data, exp + 36))
        for index in range(name_count):
            name_rva = read_u32(data, names + index * 4)
            ordinal_index = read_u16(data, name_ordinals + index * 2)
            if ordinal_index >= function_count:
                raise PEError("export name refers to an invalid ordinal index")
            exports.append({
                "name": read_c_string(data, rva_to_offset(name_rva)),
                "ordinal": ordinal_base + ordinal_index,
            })

    imports = []
    import_rva = read_u32(data, data_directories + 8)
    if import_rva:
        descriptor = rva_to_offset(import_rva)
        for _ in range(512):
            original_thunk = read_u32(data, descriptor)
            name_rva = read_u32(data, descriptor + 12)
            first_thunk = read_u32(data, descriptor + 16)
            if not (original_thunk or name_rva or first_thunk):
                break
            imports.append(read_c_string(data, rva_to_offset(name_rva)))
            descriptor += 20
        else:
            raise PEError("import descriptor table has no terminator")

    return {
        "path": str(path),
        "size": len(data),
        "machine": machine,
        "architecture": architecture,
        "exports": exports,
        "imports": imports,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("dll", type=Path)
    parser.add_argument("--expect-arch", default="x86", choices=("x86", "x64"))
    parser.add_argument("--export", default="DirectInput8Create")
    parser.add_argument("--ordinal", type=int, default=1)
    parser.add_argument("--forbid-import", action="append", default=[])
    parser.add_argument("--require-import", action="append", default=[])
    args = parser.parse_args()

    try:
        pe = inspect_pe(args.dll)
        if pe["architecture"] != args.expect_arch:
            raise PEError(f"expected {args.expect_arch}, got {pe['architecture']}")
        expected_machine = 0x14C if args.expect_arch == "x86" else 0x8664
        if pe["machine"] != expected_machine:
            raise PEError(f"machine type mismatch: 0x{pe['machine']:04X}")
        matching = [item for item in pe["exports"] if item["name"] == args.export]
        if not any(item["ordinal"] == args.ordinal for item in matching):
            raise PEError(f"{args.export} was not exported at ordinal {args.ordinal}")
        forbidden = {name.casefold() for name in args.forbid_import}
        found = [name for name in pe["imports"] if name.casefold() in forbidden]
        if found:
            raise PEError("forbidden runtime imports found: " + ", ".join(found))
        required = {name.casefold() for name in args.require_import}
        missing = sorted(required - {name.casefold() for name in pe["imports"]})
        if missing:
            raise PEError("required imports missing: " + ", ".join(missing))
        print(f"PE verified: {pe['architecture']} (machine 0x{pe['machine']:04X})")
        print(f"Size: {pe['size']} bytes")
        print(f"Export: {args.export} @ {args.ordinal}")
        print("Imports: " + (", ".join(pe["imports"]) if pe["imports"] else "(none)"))
        return 0
    except (OSError, PEError) as error:
        print(f"PE verification failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
