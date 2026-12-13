"""Run under tools/run_test.py. Only a bounded JSON summary leaves scratch."""

import argparse
import bisect
import collections
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import time

import capstone

REPO = Path(__file__).resolve().parents[2]
SCRIPT = Path(__file__).with_name("Halo3Batch.java")
GHIDRA = REPO / ".tools/ghidra_12.0.3_PUBLIC/support/analyzeHeadless"
ENGINE = Path.home() / ".local/share/Steam/steamapps/common/Halo The Master Chief Collection/halo3/halo3.dll"
EXPECTED = "b209d8454b12dc77e54ccd2c9924ec8d44b8619d21cf98e36ffaf601e67efb63"
BASE = 0x180000000
FILM_RVAS = (0x035498, 0x036890, 0x036c7c, 0x0f1f54, 0x0f2034, 0x0f24d0, 0x107acc,
             0x1cdf40, 0x1ce830, 0x1cf3bc, 0x1cfb78, 0x212e20, 0x327d0c, 0x3292e4)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def ranges(data):
    # Offsets belong to the pinned DLL only. The unwind table supplies
    # disjoint start and end RVAs. It can include fragments of one function.
    entries = [(a, z) for a, z, _ in struct.iter_unpack("<III", data[0xa37c00:0xa77860])]
    starts = [a for a, _ in entries]
    if len(entries) != 21768 or not all(a < z <= b for (a, z), b in zip(entries, starts[1:])):
        raise ValueError("Unexpected unwind ranges")
    # x64 leaf functions may omit unwind records. Search only the gaps.
    text = data[0x400:0x400 + 0x6f811c]
    text_end = 0x1000 + len(text)

    def gap(target):
        return 0x1000 <= target < text_end and entries[bisect.bisect(starts, target) - 1][1] <= target

    # Linear scanning may miss branches after embedded data or decode data
    # as branch operands. Separate these candidates from unwind records.
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    calls, jumps, pointers = set(), set(), set()
    for start, end in entries:
        for _, size, op, operand in md.disasm_lite(text[start - 0x1000:end - 0x1000], start):
            if size == 5 and op in ("call", "jmp") and operand.startswith("0x"):
                target = int(operand, 16)
                if gap(target):
                    if op == "call":
                        calls.add(target)
                    elif target % 4 == 0 and text[target - 0x1001] in (0xcc, 0xc3):
                        jumps.add(target)
    # Follow DIR64 relocations from .rdata and .data (e.g. vtables).
    pos = 0xa81e00
    while pos < 0xa81e00 + 0x16f18:
        page, size = struct.unpack_from("<II", data, pos)
        if size < 8:
            raise ValueError("Invalid relocation block")
        for rel, in struct.iter_unpack("<H", data[pos + 8:pos + size]):
            src = page + (rel & 4095)
            if rel >> 12 == 10 and 0x6fa000 <= src < 0xa3a000:
                offset = src - (0x1a00 if src < 0x89b000 else 0x2400)
                target = struct.unpack_from("<Q", data, offset)[0] - BASE
                if gap(target):
                    pointers.add(target)
        pos += size
    bounds = sorted(set(starts) | calls | jumps | pointers | {text_end})

    def intervals(group):
        return [(a, bounds[bisect.bisect(bounds, a)]) for a in sorted(group)]

    return dict(unwind=entries, direct_calls=intervals(calls),
                relocated_pointers=intervals(pointers - calls),
                aligned_jumps=intervals(jumps - pointers - calls))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dll", type=Path, default=ENGINE)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"])
    print("Ghidra owner", scratch, flush=True)
    data = args.dll.read_bytes()
    if digest(data) != EXPECTED:
        raise ValueError("This analysis targets the Halo 3 MCC DLL identified in THEATER_HALO3_REFERENCE.md")
    if args.output.suffix != ".json" or args.output.is_symlink():
        raise ValueError("Expected a local JSON receipt path")
    groups = ranges(data)
    print({k: len(v) for k, v in groups.items()}, flush=True)
    (scratch / "ranges.tsv").write_text("".join(f"{a:x}\t{b:x}\n" for group in groups.values() for a, b in group))
    script_sha = digest(SCRIPT.read_bytes())
    helper_sha = digest(Path(__file__).read_bytes())
    env = dict(os.environ, JAVA_TOOL_OPTIONS=f"-Duser.home={scratch} -Djava.io.tmpdir={scratch} -XX:ActiveProcessorCount=2",
               XDG_CACHE_HOME=str(scratch / "cache"), XDG_CONFIG_HOME=str(scratch / "config"),
               XDG_DATA_HOME=str(scratch / "data"))
    command = [GHIDRA, scratch, "Halo3", "-import", args.dll.resolve(), "-noanalysis",
               "-scriptPath", SCRIPT.parent, "-postScript", SCRIPT.name, "-deleteProject", "-max-cpu", "2"]
    started = time.monotonic()
    with (scratch / "ghidra.log").open("w") as log:
        result = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT)
    if result.returncode or not (scratch / "finished").exists():
        raise RuntimeError((scratch / "ghidra.log").read_text()[-3500:])
    rows = (scratch / "results.tsv").read_text().splitlines()
    if (len(rows) != int((scratch / "finished").read_text()) or digest(args.dll.read_bytes()) != EXPECTED or
            script_sha != digest(SCRIPT.read_bytes()) or helper_sha != digest(Path(__file__).read_bytes())):
        raise RuntimeError("Incomplete receipt or changed input")
    results = {}
    for row in rows:
        address, status, size, sha = row.split("\t")
        results[int(address, 16) - BASE] = (status, int(size), sha)
    if len(results) != len(rows) or not any(size for _, size, _ in results.values()):
        raise RuntimeError("Decompilation returned duplicate addresses or no pseudocode")

    def summary(group):
        counts = collections.Counter()
        total = 0
        gaps = []
        for a, _ in group:
            status, size, _ = results.get(a, ("unregistered", 0, "-"))
            counts[status] += 1
            total += size
            if status not in ("ok", "warning", "globals_warning") and len(gaps) < 24:
                gaps.append(f"{a:#x}")
        return dict(entries=len(group), status=dict(counts), pseudocode_bytes=total, first_gap_rvas=gaps)

    receipt = dict(dll=args.dll.name, sha256=EXPECTED, image_base=hex(BASE), input_verified_after=True,
                   headless=GHIDRA.relative_to(REPO).as_posix(), capstone=capstone.__version__,
                   script_sha256=script_sha, helper_sha256=helper_sha,
                   range_sha256=digest((scratch / "ranges.tsv").read_bytes()),
                   sorted_results_sha256=digest(("\n".join(sorted(rows)) + "\n").encode()),
                   elapsed_seconds=round(time.monotonic() - started, 2), workers=2, timeout_seconds=8,
                   film_rvas={hex(rva): results.get(rva, ("unregistered", 0, "-"))[0] for rva in FILM_RVAS},
                   coverage={k: summary(v) for k, v in groups.items()})
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt))


if __name__ == "__main__":
    main()
