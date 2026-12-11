"""Capture an x86 Windows process crash and collect matching binaries and PDBs."""

import argparse
from contextlib import contextmanager
import ctypes
from ctypes import wintypes
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
import uuid


MICROSOFT_SYMBOLS = "https://msdl.microsoft.com/download/symbols"
X86 = 0x014C


class SymbolIndex(ctypes.Structure):
    """Mirror SYMSRV_INDEX_INFOW from the Debugging Tools for Windows."""

    _fields_ = [
        ("sizeofstruct", wintypes.DWORD),
        ("file", wintypes.WCHAR * 261),
        ("stripped", wintypes.BOOL),
        ("timestamp", wintypes.DWORD),
        ("size", wintypes.DWORD),
        ("dbgfile", wintypes.WCHAR * 261),
        ("pdbfile", wintypes.WCHAR * 261),
        ("guid", ctypes.c_ubyte * 16),
        ("sig", wintypes.DWORD),
        ("age", wintypes.DWORD),
    ]


def pe_machine(path):
    """Return the PE machine number of path, or raise for an unreadable or invalid image."""
    with path.open("rb") as image:
        image.seek(0x3C)
        offset, = struct.unpack("<I", image.read(4))
        image.seek(offset)
        signature, machine = struct.unpack("<4sH", image.read(6))
        if signature != b"PE\0\0":
            raise ValueError(f"Invalid PE image: {path}")
        return machine


@contextmanager
def symbol_handler(directory):
    """Yield a DbgHelp DLL and initialized process handle and release its session on exit."""
    library_path = directory / "dbghelp.dll"
    expected = X86 if struct.calcsize("P") == 4 else 0x8664
    if pe_machine(library_path) != expected:
        raise ValueError("Use Python and Debugging Tools with the same architecture.")
    with os.add_dll_directory(str(directory)):
        library = ctypes.WinDLL(str(library_path), use_last_error=True)
        process_handle = ctypes.windll.kernel32.GetCurrentProcess
        process_handle.restype = wintypes.HANDLE
        process = process_handle()

        library.SymInitializeW.argtypes = [wintypes.HANDLE, wintypes.LPCWSTR, wintypes.BOOL]
        library.SymCleanup.argtypes = [wintypes.HANDLE]
        library.SymSetOptions.argtypes = [wintypes.DWORD]
        library.SymSrvGetFileIndexInfoW.argtypes = [
            wintypes.LPCWSTR, ctypes.POINTER(SymbolIndex), wintypes.DWORD,
        ]
        library.SymFindFileInPathW.argtypes = [
            wintypes.HANDLE, wintypes.LPCWSTR, wintypes.LPCWSTR, ctypes.c_void_p,
            wintypes.DWORD, wintypes.DWORD, wintypes.DWORD, wintypes.LPWSTR,
            ctypes.c_void_p, ctypes.c_void_p,
        ]
        # Fail on mismatched PDBs and suppress interactive symbol-server prompts.
        library.SymSetOptions(0x00000400 | 0x00000200 | 0x00080000)
        if not library.SymInitializeW(process, None, False):
            raise ctypes.WinError(ctypes.get_last_error())
        try:
            yield library, process
        finally:
            library.SymCleanup(process)


def file_index(library, path):
    """Return a DbgHelp index for path, or None if DbgHelp cannot read its metadata."""
    index = SymbolIndex()
    index.sizeofstruct = ctypes.sizeof(index)
    if library.SymSrvGetFileIndexInfoW(str(path), ctypes.byref(index), 0):
        return index
    return None


def pdb_identity(name, guid, signature, age):
    """Return a serializable CodeView identity, or None when the name or signature is absent."""
    filename = Path(name).name
    if not filename.lower().endswith(".pdb") or any(char in filename for char in ":*?"):
        return None
    if guid and any(guid):
        return {"name": filename, "guid": str(uuid.UUID(bytes_le=guid)), "age": age}
    if signature:
        return {"name": filename, "signature": signature, "age": age}
    return None


def codeview(record):
    """Return a PDB identity from a dump's RSDS or NB10 record, or None if unavailable."""
    if record[:4] == b"RSDS" and len(record) >= 24:
        guid, age = struct.unpack_from("<16sI", record, 4)
        name = record[24:].split(b"\0", 1)[0].decode("utf-8", errors="replace")
        return pdb_identity(name, guid, 0, age)
    if record[:4] == b"NB10" and len(record) >= 16:
        signature, age = struct.unpack_from("<II", record, 8)
        name = record[16:].split(b"\0", 1)[0].decode("utf-8", errors="replace")
        return pdb_identity(name, None, signature, age)
    return None


def read_at(stream, offset, size):
    """Read exactly size bytes from a binary stream at the given file offset."""
    stream.seek(offset)
    data = stream.read(size)
    if len(data) != size:
        raise ValueError("Unexpected end of minidump.")
    return data


def dump_modules(path):
    """Read loaded and unloaded module records from a Microsoft minidump at path."""
    with path.open("rb") as dump:
        signature, _, stream_count, directory = struct.unpack("<4sIII", read_at(dump, 0, 16))
        if signature != b"MDMP":
            raise ValueError(f"Invalid minidump: {path}")
        for stream in range(stream_count):
            kind, stream_size, offset = struct.unpack(
                "<III", read_at(dump, directory + stream * 12, 12),
            )
            if kind not in (4, 14):
                continue
            if kind == 4:
                header_size, stride = 4, 108
                count, = struct.unpack("<I", read_at(dump, offset, 4))
            else:
                header_size, stride, count = struct.unpack("<III", read_at(dump, offset, 12))
            if stride < (108 if kind == 4 else 24) or header_size + count * stride > stream_size:
                raise ValueError("Invalid module list in minidump.")
            for entry in range(count):
                position = offset + header_size + entry * stride
                record = read_at(dump, position, stride)
                base, size, checksum, timestamp, name_offset = struct.unpack_from(
                    "<QIIII", record,
                )
                name_size, = struct.unpack("<I", read_at(dump, name_offset, 4))
                name = read_at(dump, name_offset + 4, name_size).decode("utf-16-le")
                identity = None
                if kind == 4:
                    cv_size, cv_offset = struct.unpack_from("<II", record, 76)
                    identity = codeview(read_at(dump, cv_offset, cv_size))
                yield {
                    "path": name,
                    "state": "loaded" if kind == 4 else "unloaded",
                    "base": f"0x{base:08x}",
                    "size": size,
                    "timestamp": timestamp,
                    "checksum": checksum,
                    "pdb": identity,
                }


def save_json(path, value):
    """Write value as UTF-8 JSON at path."""
    path.write_text(json.dumps(value, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def sha256(path):
    """Return the lowercase SHA-256 digest of path without loading the file into memory."""
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def copy_artifact(source, target):
    """Copy source to target atomically, keeping partial copies out of the report."""
    target.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=target.parent) as directory:
        staging = Path(directory) / "copy"
        shutil.copyfile(source, staging)
        staging.replace(target)


def unloaded_paths(log):
    """Index absolute paths printed by CDB unload notifications by image base and filename."""
    paths = {}
    with log.open(encoding="mbcs", errors="replace") as stream:
        for line in stream:
            match = re.fullmatch(r"Unload module (.+) at ([0-9a-fA-F]+)\s*", line)
            if match:
                path = Path(match[1])
                key = (f"0x{int(match[2], 16):08x}", path.name.casefold())
                if path.is_absolute():
                    paths.setdefault(key, []).append(path)
    return paths


def copy_images(library, report, modules, program, extra_dirs):
    """Copy timestamp and size-matched PE images and recover unloaded modules' PDB identities."""
    windows = Path(os.environ["SystemRoot"])
    system_dirs = [windows / item for item in ("System32", "SysWOW64")]
    unloaded = unloaded_paths(report / "debugger.log")
    for module in modules:
        original = Path(module["path"])
        name = original.name
        module["system_image"] = windows in original.parents
        module["image"] = None
        if not name or any(char in name for char in ":*?"):
            continue
        directories = [program.parent, *extra_dirs, *system_dirs, windows]
        candidates = [original] if original.is_absolute() else []
        if module["state"] == "unloaded":
            candidates.extend(unloaded.get((module["base"], name.casefold()), ()))
        candidates.extend(directory / name for directory in directories)
        if name.casefold() == program.name.casefold():
            candidates.insert(0, program)
        for candidate in candidates:
            if not candidate.is_file():
                continue
            index = file_index(library, candidate)
            if index is None or (index.timestamp, index.size) != (
                module["timestamp"], module["size"],
            ):
                continue
            identity = pdb_identity(index.pdbfile, bytes(index.guid), index.sig, index.age)
            if module["pdb"] and (not identity or module["pdb"] != identity):
                continue
            key = f'{module["timestamp"]:08X}{module["size"]:x}'
            image = report / "images" / name / key / name
            try:
                if not image.exists():
                    copy_artifact(candidate, image)
            except OSError as error:
                module["image_error"] = str(error)
                continue
            module.pop("image_error", None)
            module["image"] = image.relative_to(report).as_posix()
            module["image_source"] = str(candidate)
            module["image_sha256"] = sha256(image)
            module["system_image"] |= windows in candidate.parents
            module["pdb"] = module["pdb"] or identity
            break


def collect_pdbs(library, process, report, modules, directories, microsoft_symbols):
    """Verify and copy exact matching PDBs into the report's symbol store."""
    store = report / "symbols"
    store.mkdir(exist_ok=True)
    for module in modules:
        identity = module["pdb"]
        module["symbol_status"] = "no-pdb-identity"
        if not identity:
            continue
        module.pop("pdb_file", None)
        module.pop("pdb_sha256", None)
        module.pop("symbol_error", None)
        module["symbol_status"] = "pdb-not-found"
        name, age = identity["name"], identity["age"]
        if Path(name).name != name or not name.lower().endswith(".pdb"):
            module["symbol_status"] = "invalid-pdb-name"
            continue
        if "guid" in identity:
            guid = uuid.UUID(identity["guid"])
            key = f"{guid.hex.upper()}{age:x}"
            identifier = ctypes.create_string_buffer(guid.bytes_le)
            flags = 0x0008
        else:
            key = f'{identity["signature"]:08X}{age:x}'
            identifier = ctypes.c_uint32(identity["signature"])
            flags = 0x0004
        target = store / name / key / name
        options = [str(directory) for directory in directories]
        options.extend(f"srv*{directory}" for directory in directories)
        if microsoft_symbols and module.get("system_image"):
            options.append(f"srv*{store}*{MICROSOFT_SYMBOLS}")
        path = target
        if not path.is_file() and options:
            found = ctypes.create_unicode_buffer(261)
            if library.SymFindFileInPathW(
                process, ";".join(options), name, ctypes.byref(identifier), age, 0,
                flags, found, None, None,
            ):
                path = Path(found.value)
        index = file_index(library, path) if path.is_file() else None
        if index is None or identity != pdb_identity(name, bytes(index.guid), index.sig, index.age):
            continue
        if path != target:
            try:
                copy_artifact(path, target)
            except OSError as error:
                module["symbol_status"] = "pdb-copy-failed"
                module["symbol_error"] = str(error)
                continue
        module["symbol_status"] = "matched"
        module["pdb_file"] = target.relative_to(report).as_posix()
        module["pdb_sha256"] = sha256(target)


def capture(args, library):
    """Run the x86 target under CDB, save crash evidence, and return its module inventory."""
    report, program = args.output.resolve(), args.program.resolve(strict=True)
    debugger = args.debugger.resolve(strict=True)
    if pe_machine(program) != X86 or pe_machine(debugger) != X86:
        raise ValueError("Capture requires an x86 executable and x86 CDB.")
    report.mkdir(parents=True, exist_ok=False)
    started = time.monotonic()
    arguments = args.program_arguments
    if arguments[:1] == ["--"]:
        arguments = arguments[1:]
    windows = sys.getwindowsversion()
    metadata = {
        "started_utc": datetime.now(timezone.utc).isoformat(),
        "windows": list(windows.platform_version),
        "service_pack": [windows.service_pack_major, windows.service_pack_minor],
        "platform": os.environ.get("PROCESSOR_ARCHITEW6432", os.environ.get("PROCESSOR_ARCHITECTURE")),
        "program": str(program),
        "program_sha256": sha256(program),
        "arguments": arguments,
        "debugger": str(debugger),
        "working_directory": str(program.parent),
    }
    save_json(report / "capture.json", metadata)
    build_info = program.parent / "BUILD-INFO.txt"
    if build_info.is_file():
        shutil.copyfile(build_info, report / build_info.name)

    dump = report / "crash.dmp"
    commands = report / "capture.cdb"
    # CDB continues the command script after g when the debugger breaks again.
    # Keep first-chance exceptions in the process so application handlers can run.
    exceptions = "* av asrt dm eh clr gp ii ip dz iov ch lsq isc 3c sbo sov rto rtt bpe sse"
    setup = "; ".join("sxd " + event for event in exceptions.split())
    commands.write_text(
        f'{setup}; sxn ud; g; .lastevent; .dump /mA "{dump}"; '
        ".exr -1; .ecxr; r; ~* kb; lmv; lmu; q\n",
        encoding="mbcs",
    )
    with (report / "debugger.log").open("wb") as log:
        result = subprocess.run(
            [str(debugger), "-G", "-sins", "-y", str(program.parent), "-cf", str(commands),
             str(program), *arguments],
            cwd=str(program.parent), stdin=subprocess.DEVNULL, stdout=log,
            stderr=subprocess.STDOUT,
        )
    metadata["debugger_exit"] = result.returncode
    metadata["dump_written"] = dump.is_file() and dump.stat().st_size != 0
    save_json(report / "capture.json", metadata)

    milliseconds = int((time.monotonic() - started + 5) * 1000)
    query = ("*[System[(EventID=1000 or EventID=1001) and "
             f'TimeCreated[timediff(@SystemTime) <= {milliseconds}]]]'
             f' and *[EventData[Data="{program.name}"]]')
    with (report / "application-events.xml").open("wb") as log:
        subprocess.run(["wevtutil.exe", "qe", "Application", "/q:" + query,
                        "/rd:true", "/c:30", "/f:xml"], stdout=log, stderr=subprocess.STDOUT)
    if not metadata["dump_written"]:
        return None
    modules = list(dump_modules(dump))
    copy_images(library, report, modules, program, args.module_dir)
    save_json(report / "modules.json", modules)
    return modules


def main():
    """Run capture or symbol collection and return 2 if the target produced no dump."""
    parser = argparse.ArgumentParser(
        description=__doc__,
        epilog=("Capture with Python 3.8 x86 and an x86 CDB compatible with Windows 7 SP1. "
                "For offline guests, move the report to another Windows computer and use "
                "symbols with --microsoft-symbols. Use Python and CDB of the same architecture. "
                "The full process dump can contain private data."),
    )
    modes = parser.add_subparsers(dest="mode", required=True)
    capture_parser = modes.add_parser("capture", help="Run the process and capture its crash")
    symbols_parser = modes.add_parser("symbols", help="Resolve PDBs for an existing report")
    for mode in (capture_parser, symbols_parser):
        mode.add_argument("--debugger", required=True, type=Path, help="Path to cdb.exe")
        mode.add_argument("--output", required=True, type=Path, help="Report directory")
        mode.add_argument("--pdb-dir", action="append", type=Path, default=[],
                          help="Local PDB directory or symbol store; repeat for more paths")
        mode.add_argument("--microsoft-symbols", action="store_true",
                          help="Allow Microsoft public symbol lookup for system images")
    capture_parser.add_argument("--program", required=True, type=Path)
    capture_parser.add_argument("--module-dir", action="append", type=Path, default=[],
                                help="Extra directory of PE images for unloaded modules")
    capture_parser.add_argument("program_arguments", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    if os.name != "nt":
        parser.error("This script requires Windows.")
    report = args.output.resolve()
    directories = [directory.resolve(strict=True) for directory in args.pdb_dir]
    with symbol_handler(args.debugger.resolve(strict=True).parent) as (library, process):
        if args.mode == "capture":
            directories.insert(0, args.program.resolve().parent)
            modules = capture(args, library)
            if modules is None:
                print(f"No crash dump was created. See {report / 'debugger.log'}.")
                return 2
        else:
            modules = json.loads((report / "modules.json").read_text(encoding="utf-8"))
        collect_pdbs(library, process, report, modules, directories, args.microsoft_symbols)
    save_json(report / "modules.json", modules)
    matched = sum(module["symbol_status"] == "matched" for module in modules)
    print(f"Matched PDBs for {matched} of {len(modules)} module entries.")
    print(f"Report: {report}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, struct.error) as error:
        print(f"Crash collector: {error}", file=sys.stderr)
        sys.exit(1)
