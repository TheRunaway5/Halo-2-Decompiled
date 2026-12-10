#!/usr/bin/env python3
"""Compare native SHA services with unchanged TU1.5 thunks and kernel bodies on x86."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import platform
import struct
import subprocess

from disc import inspect_xbe


ROOT = Path(__file__).resolve().parents[1]
TITLE = Path.home() / (
    ".local/share/halo2-native/imports/halo2-dlc-927a4b262a57/"
    "Halo 2 DLC/content/u5English/default.xbe"
)
LOCKOUT = Path.home() / (
    ".local/share/halo2-native/cache-reset-backups/20261012T201413Z/"
    "assets/disc/maps/lockout.map"
)
KERNEL = ROOT / "work/sandbox-primary-v15/gpu-kernel-early-original-boot-v254"
HEADER = ROOT / "src/campaign/native_campaign_cache_sha1_tu15.hpp"
TITLE_PIN = "21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd"
LOCKOUT_PIN = "14c54046f259842bdac765526e7fe2d991369502041647f47db409ce845987a9"
CODE_PIN = "15b8e78cb768146c1d469cda8c39482f545227b6a3c63d6f0e19ea30de08dbfb"
DATA_PIN = "68744aadbe50bd1921711d34487d008f943d425f8c674bcad4b7eafe0a6976c1"
KERNEL_BASE = 0x80010000
INIT, UPDATE, FINAL = 0x2E1010, 0x2E100A, 0x2E1004
EDGES = {
    INIT: (335, 0x41B638, 0x8002F937, 0x80036270, 0x8002F628, 0x80031330),
    UPDATE: (336, 0x41B634, 0x8002F93D, 0x80036274, 0x8002F62D, 0x80031370),
    FINAL: (337, 0x41B630, 0x8002F943, 0x80036278, 0x8002F632, 0x80031490),
}
MAP_START, FIRST_BYTES, SECOND_BYTES = 30205952, 303104, 4014080
MAP_DIGEST = "1c2945c6c945a524bc15a24ff5d6856859cb3968"
LOCKOUT_SIGNING_ROW = 0x4544E8
LOCKOUT_BSP_MAPPING_FILE_OFFSET = 0x1D29520
CONTEXT_BANK, DIGEST_BANK, STACK_BANK, DATA_BANK = 0x18000000, 0x18000200, 0x18001000, 0x20000000
CONTEXT_SIZE, DIGEST_SIZE = 160, 64
CONTEXT, DIGEST = CONTEXT_BANK + 8, DIGEST_BANK + 8
CONTEXT_AT, DIGEST_AT = 36, 36 + CONTEXT_SIZE
OUTPUT_SIZE = 36 + CONTEXT_SIZE + DIGEST_SIZE


ASM = """
.code32
.section .title,"ax"
.incbin "title.bin"
.section .imports,"aw"
.incbin "imports.bin"
.section .kernel,"ax"
.incbin "kernel.bin"
.section .bank,"aw",@nobits
.space 0x3000
.section .data_bank,"aw",@nobits
.space 0x400000
.section .bridge,"ax"
.globl _start
_start:
    mov $bridge_stack_end,%esp
next:
    mov $request,%ecx
    mov $56,%edx
    call read_exact
    mov $0x18000000,%ecx
    mov $160,%edx
    call read_exact
    mov $0x18000200,%ecx
    mov $64,%edx
    call read_exact
    mov $0x20000000,%ecx
    mov request+52,%edx
    call read_exact
    mov request+20,%eax
    movl $capture,(%eax)
    mov request+40,%ecx
    mov %ecx,4(%eax)
    mov request+44,%ecx
    mov %ecx,8(%eax)
    mov request+48,%ecx
    mov %ecx,12(%eax)
    push request+36
    popfl
    mov request+4,%eax
    mov request+8,%ecx
    mov request+12,%edx
    mov request+16,%ebx
    mov request+24,%ebp
    mov request+28,%esi
    mov request+32,%edi
    mov request+20,%esp
    jmp *request
capture:
    mov %eax,response
    mov %ecx,response+4
    mov %edx,response+8
    mov %ebx,response+12
    mov %esp,response+16
    mov %ebp,response+20
    mov %esi,response+24
    mov %edi,response+28
    mov $bridge_stack_end,%esp
    pushfl
    pop response+32
    mov $response,%ecx
    mov $36,%edx
    call write_exact
    mov $0x18000000,%ecx
    mov $160,%edx
    call write_exact
    mov $0x18000200,%ecx
    mov $64,%edx
    call write_exact
    jmp next
read_exact:
    test %edx,%edx
    jz done
    mov $3,%eax
    xor %ebx,%ebx
    int $0x80
    test %eax,%eax
    jle terminate
    add %eax,%ecx
    sub %eax,%edx
    jmp read_exact
write_exact:
    test %edx,%edx
    jz done
    mov $4,%eax
    mov $1,%ebx
    int $0x80
    test %eax,%eax
    jle terminate
    add %eax,%ecx
    sub %eax,%edx
    jmp write_exact
done:
    ret
terminate:
    xor %ebx,%ebx
    mov $1,%eax
    int $0x80
.section .bridge_data,"aw",@nobits
.balign 16
request: .space 56
response: .space 36
bridge_stack: .space 4096
bridge_stack_end:
"""

LAYOUT = """
ENTRY(_start)
PHDRS {
  title PT_LOAD FLAGS(5);
  imports PT_LOAD FLAGS(6);
  bridge PT_LOAD FLAGS(5);
  bridge_data PT_LOAD FLAGS(6);
  bank PT_LOAD FLAGS(6);
  data_bank PT_LOAD FLAGS(6);
  kernel PT_LOAD FLAGS(5);
}
SECTIONS {
  .title 0x002e1004 : { *(.title) } :title
  .imports 0x0041b630 : { *(.imports) } :imports
  .bridge 0x08048000 : { *(.bridge) } :bridge
  .bridge_data 0x08049000 (NOLOAD) : { *(.bridge_data) } :bridge_data
  .bank 0x18000000 (NOLOAD) : { *(.bank) } :bank
  .data_bank 0x20000000 (NOLOAD) : { *(.data_bank) } :data_bank
  .kernel 0x80010000 : { *(.kernel) } :kernel
  /DISCARD/ : { *(.text) *(.data) *(.bss) }
}
"""

NATIVE = r"""
#include "campaign/native_campaign_cache_sha1_tu15.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <iostream>
#include <vector>

using namespace halo2::native_campaign_cache_sha1_tu15;
class Bank final : public Memory {
public:
    static constexpr Word context = 0x18000000u;
    static constexpr Word digest_offset = 0x200u;
    static constexpr Word data = 0x20000000u;
    std::array<std::byte, 0x3000> fixed{};
    std::vector<std::byte> input;
    bool ordinary_pages{};

    std::span<const std::byte> source(Word at, std::size_t count) const {
        if (at >= context && std::uint64_t(at - context) + count <= fixed.size())
            return std::span(fixed).subspan(at - context, count);
        if (at >= data && std::uint64_t(at - data) + count <= input.size())
            return std::span(input).subspan(at - data, count);
        throw std::out_of_range("unowned test memory read");
    }
    void read(Word at, std::span<std::byte> bytes) const override {
        std::ranges::copy(source(at, bytes.size()), bytes.begin());
    }
    void write(Word at, std::span<const std::byte> bytes) override {
        if (at < context || std::uint64_t(at - context) + bytes.size() > fixed.size())
            throw std::out_of_range("unowned test memory write");
        std::ranges::copy(bytes, fixed.begin() + (at - context));
    }
    std::optional<std::span<const std::byte>> try_read_view(Word at, std::size_t count) const noexcept override {
        if (!ordinary_pages)
            return std::nullopt;
        if (at >= context && std::uint64_t(at - context) + count <= fixed.size())
            return std::span(fixed).subspan(at - context, count);
        if (at >= data && std::uint64_t(at - data) + count <= input.size())
            return std::span(input).subspan(at - data, count);
        return std::nullopt;
    }
};

struct Frame {
    Bank &memory;
    std::array<Word, 8> gp{};
    halo2::physics_contact_runtime_detail::Flags flags{};
    Word other_flags{};
    Word observed_entry{};
    void instruction_literal(Word pc) { observed_entry = pc; }
    Word pop() {
        const Word value = detail::r(memory, gp[4]);
        gp[4] += 4;
        return value;
    }
};

int main() {
    std::array<Word, 14> request{};
    std::array<Word, 9> response{};
    Bank bank;
    Frame frame{bank};
    unsigned trial = 0;
    while (std::cin.read(reinterpret_cast<char *>(request.data()), sizeof(request))) {
        std::cin.read(reinterpret_cast<char *>(bank.fixed.data()), 160);
        std::cin.read(reinterpret_cast<char *>(bank.fixed.data() + Bank::digest_offset), 64);
        bank.input.resize(request[13]);
        std::cin.read(reinterpret_cast<char *>(bank.input.data()), bank.input.size());
        if (!std::cin)
            return 2;
        bank.ordinary_pages = (++trial & 1u) != 0;
        std::copy_n(request.begin() + 1, 8, frame.gp.begin());
        frame.flags.load(request[9]);
        frame.other_flags = request[9] & ~0x8d5u;
        const Word stack = frame.gp[4];
        detail::write_word(bank, stack, 0x8048000);
        for (unsigned i = 0; i < 3; ++i)
            detail::write_word(bank, stack + 4 + i * 4, request[10 + i]);
        if (!run(frame, request[0]) || frame.observed_entry != request[0])
            return 3;
        std::ranges::copy(frame.gp, response.begin());
        response[8] = frame.flags.bits() | frame.other_flags;
        std::cout.write(reinterpret_cast<const char *>(response.data()), sizeof(response));
        std::cout.write(reinterpret_cast<const char *>(bank.fixed.data()), 160);
        std::cout.write(reinterpret_cast<const char *>(bank.fixed.data() + Bank::digest_offset), 64);
        std::cout.flush();
    }
    return 0;
}
"""


def sha256(raw):
    return hashlib.sha256(raw).hexdigest()


def u32(raw, at):
    return struct.unpack_from("<I", raw, at)[0]


def reference_files(scratch, title_path, kernel_path):
    title = title_path.read_bytes()
    assert sha256(title) == TITLE_PIN
    kernel = bytearray(0x26300 + 0x5600)
    text = (kernel_path / "early-kernel-section-0.bin").read_bytes()
    data = (kernel_path / "early-kernel-section-1.bin").read_bytes()
    assert sha256(text) == CODE_PIN and sha256(data) == DATA_PIN
    kernel[0x2C0:0x2C0 + len(text)] = text
    kernel[0x25900:0x25900 + len(data)] = data
    export_base = u32(kernel, 0x2C0 + 16)
    assert export_base == 1 and u32(kernel, 0x2C0 + 20) == 366
    export_address = u32(kernel, 0x2C0 + 28)
    imports = bytearray(12)
    for thunk, (ordinal, cell, export, dispatch, jump, body) in EDGES.items():
        offset = thunk - 0x12000 + 0x2000
        assert title[offset:offset + 6] == b"\xff\x25" + struct.pack("<I", cell)
        assert u32(title, cell - 0x41B600 + 0x417000) == 0x80000000 | ordinal
        assert u32(kernel, export_address + 4 * (ordinal - export_base)) + KERNEL_BASE == export
        assert kernel[export - KERNEL_BASE:export - KERNEL_BASE + 6] == b"\xff\x25" + struct.pack("<I", dispatch)
        assert u32(kernel, dispatch - KERNEL_BASE) == jump
        assert kernel[jump - KERNEL_BASE] == 0xE9
        assert u32(kernel, jump - KERNEL_BASE + 1) + jump + 5 == body
        struct.pack_into("<I", imports, cell - 0x41B630, export)
    begin = FINAL - 0x12000 + 0x2000
    for filename, blob in (("title.bin", title[begin:begin + 18]), ("imports.bin", imports), ("kernel.bin", kernel)):
        (scratch / filename).write_bytes(blob)
    (scratch / "bridge.s").write_text(ASM)
    (scratch / "layout.ld").write_text(LAYOUT)
    subprocess.run(["as", "--32", "-o", "bridge.o", "bridge.s"], cwd=scratch, check=True)
    subprocess.run(["ld", "-m", "elf_i386", "-T", "layout.ld", "-o", "original", "bridge.o"],
                   cwd=scratch, check=True)


def native_file(scratch, compiler):
    cpp = scratch / "native.cpp"
    cpp.write_text(NATIVE)
    subprocess.run([compiler, "-std=c++20", "-O2", "-I", str(ROOT / "include"), "-I", str(ROOT / "src"),
                    str(cpp), "-o", str(scratch / "native")], check=True)


def pattern(length, seed):
    return bytes((i * 29 + seed * 71 + (i >> 3)) & 255 for i in range(length))


def read_response(process):
    output = process.stdout.read(OUTPUT_SIZE)
    if len(output) != OUTPUT_SIZE:
        raise RuntimeError(f"{Path(process.args[0]).name} ended with {process.poll()} after {len(output)} bytes")
    return output


class Comparison:
    def __init__(self, original, native):
        self.processes = original, native
        self.counts = Counter()
        self.frames = hashlib.sha256()

    def call(self, name, entry, context_bank, arg=0, size=0, payload=b"",
             stack_alignment=0, context=CONTEXT):
        seed = sum(self.counts.values()) + 1
        gp = [0x6C019EFA ^ (seed * 911 + i * 631) for i in range(8)]
        gp[4] = STACK_BANK + 0x800 + stack_alignment
        initial_flags = 0x202 | ((seed * 313) & 0x8D5)
        digest_bank = pattern(DIGEST_SIZE, seed)
        request = struct.pack("<14I", entry, *gp, initial_flags, context, arg, size, len(payload))
        request += context_bank + digest_bank + payload
        outputs = []
        for process in self.processes:
            process.stdin.write(request)
            process.stdin.flush()
            outputs.append(read_response(process))
        original, native = outputs
        assert original[:32] == native[:32], (
            name, struct.unpack_from("<8I", original), struct.unpack_from("<8I", native))
        flag_mask = 0xED5 if entry == FINAL else 0xEC5
        assert u32(original, 32) & flag_mask == u32(native, 32) & flag_mask, (
            name, hex(u32(original, 32)), hex(u32(native, 32)))
        assert original[36:] == native[36:], (name, original[36:].hex(), native[36:].hex())
        assert u32(native, 16) == gp[4] + {INIT: 8, UPDATE: 16, FINAL: 12}[entry]
        self.counts[entry] += 1
        self.frames.update(native)
        return native[CONTEXT_AT:DIGEST_AT], native[DIGEST_AT:]

    def stream(self, name, chunks, alignment, stack_alignment=0, context=CONTEXT):
        blank = pattern(CONTEXT_SIZE, len(name) + alignment)
        bank, _ = self.call(name + "/init", INIT, blank, context=context)
        for i, chunk in enumerate(chunks):
            bank, _ = self.call(f"{name}/chunk-{i}", UPDATE, bank, DATA_BANK + alignment, len(chunk),
                                bytes(alignment) + chunk, context=context)
        bank, out = self.call(name + "/final", FINAL, bank, DIGEST,
                              stack_alignment=stack_alignment, context=context)
        digest = out[8:28].hex()
        assert digest == hashlib.sha1(b"".join(chunks)).hexdigest(), (name, digest)
        return bank, digest


def compare(original, native, lockout_path, expected_lockout_digest):
    with subprocess.Popen([str(original)], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as ref, \
         subprocess.Popen([str(native)], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as host:
        fixture = Comparison(ref, host)
        lengths = [0, 1, 2, 3, 7, 31, 54, 55, 56, 57, 62, 63, 64, 65, 67, 119, 120, 121, 127, 128, 129, 191, 192, 255]
        for alignment in range(4):
            for size in lengths:
                raw = pattern(size, 3)
                fixture.stream(f"single/{alignment}/{size}", [raw], alignment,
                               stack_alignment=alignment, context=CONTEXT + alignment)
            for first in (1, 2, 3, 31, 55, 56, 63, 64, 65, 111, 127):
                for second in (0, 1, 63, 64, 65, 129):
                    fixture.stream(f"split/{alignment}/{first}/{second}",
                                   [pattern(first, 7), pattern(second, 11)], alignment)
        for high, low in ((0, 0xFFFFFFC0), (2, 0xFFFFFFFD), (0xFFFFFFFF, 0xFFFFFFFC),
                          (0xE0000000, 55)):
            bank, _ = fixture.call("carry/init", INIT, pattern(CONTEXT_SIZE, 9))
            seeded = bytearray(bank)
            struct.pack_into("<II", seeded, 8 + 0x2C, high, low)
            bank, _ = fixture.call("carry/update", UPDATE, seeded, DATA_BANK + 1,
                                   65, b"\0" + pattern(65, 12))
            expected = (((high << 32) | low) + 65) & ((1 << 64) - 1)
            assert struct.unpack_from("<II", bank, 8 + 0x2C) == (expected >> 32, expected & 0xFFFFFFFF)
            fixture.call("carry/final", FINAL, bank, DIGEST)
        bank, _ = fixture.call("alias/init", INIT, pattern(CONTEXT_SIZE, 19))
        for source in (CONTEXT, CONTEXT + 0x20, CONTEXT + 0x35):
            fixture.call("alias/update", UPDATE, bank, source, 60)
        for target in (CONTEXT, CONTEXT + 0x17, CONTEXT + 0x18, CONTEXT + 0x21, CONTEXT + 0x34):
            fixture.call("alias/final", FINAL, bank, target)
        resumed, _ = fixture.call("checkpoint/init", INIT, pattern(CONTEXT_SIZE, 22))
        prefix, suffix = b"abc", b"def"
        checkpoint, _ = fixture.call("checkpoint/prefix", UPDATE, resumed, DATA_BANK, len(prefix), prefix)
        for tail in (suffix, b"x"):
            resumed, _ = fixture.call("checkpoint/resume", UPDATE, checkpoint, DATA_BANK, len(tail), tail)
            retired, out = fixture.call("checkpoint/final", FINAL, resumed, DIGEST)
            assert out[8:28] == hashlib.sha1(prefix + tail).digest()
            _, empty = fixture.call("checkpoint/final-again", FINAL, retired, DIGEST)
            assert empty[8:28] == hashlib.sha1(b"").digest()

        lockout = lockout_path.read_bytes()
        assert sha256(lockout) == LOCKOUT_PIN
        assert struct.unpack_from("<III", lockout, 0x10) == (MAP_START, FIRST_BYTES, SECOND_BYTES)
        mid = MAP_START + FIRST_BYTES
        sections = [lockout[MAP_START:mid], lockout[mid:mid + SECOND_BYTES]]
        _, digest = fixture.stream("authored-lockout-prefix", sections, 0)
        assert digest == MAP_DIGEST
        bsp_offset, bsp_bytes = struct.unpack_from("<II", lockout, LOCKOUT_BSP_MAPPING_FILE_OFFSET)
        assert bsp_bytes and bsp_offset + bsp_bytes <= len(lockout)
        assert lockout[bsp_offset + 12:bsp_offset + 16] == b"psbs"
        sections.append(lockout[bsp_offset:bsp_offset + bsp_bytes])
        _, complete_digest = fixture.stream("authored-lockout-signed", sections, 0)
        assert complete_digest == expected_lockout_digest
        for process in fixture.processes:
            process.stdin.close()
            assert process.wait(timeout=5) == 0
        return fixture, digest, complete_digest, bsp_offset, bsp_bytes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xbe", type=Path, default=TITLE)
    parser.add_argument("--original-kernel", type=Path, default=KERNEL)
    parser.add_argument("--lockout", type=Path, default=LOCKOUT)
    parser.add_argument("--compiler", default=os.environ.get("CXX", "g++"))
    parser.add_argument("--report", type=Path, required=True)
    args = parser.parse_args()
    assert platform.machine() in ("i386", "i686", "x86_64"), "This reference requires a physical x86 CPU"
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"])
    reference_files(scratch, args.xbe, args.original_kernel)
    xbe = inspect_xbe(args.xbe)
    title = args.xbe.read_bytes()
    assert xbe["sha256"] == sha256(title) == TITLE_PIN
    signing_section, = (section for section in xbe["sections"] if section["name"] == ".rdata"
                        and section["address"] <= LOCKOUT_SIGNING_ROW
                        and LOCKOUT_SIGNING_ROW + 0x118 <= section["address"] + section["file_size"])
    row_offset = signing_section["file_offset"] + LOCKOUT_SIGNING_ROW - signing_section["address"]
    row = title[row_offset:row_offset + 0x118]
    assert row[:0x104].split(b"\0", 1)[0] == b"scenarios\\multi\\lockout\\lockout"
    expected = row[0x104:].hex()
    native_file(scratch, args.compiler)
    fixture, digest, complete_digest, bsp_offset, bsp_bytes = compare(
        scratch / "original", scratch / "native", args.lockout, expected)
    report = {
        "status": "passed",
        "reference": "Unchanged English TU1.5 title import thunks and retained owned Complex4627 kernel code executed directly on the x86 CPU",
        "xbe_sha256": TITLE_PIN,
        "retained_kernel_text_sha256": CODE_PIN,
        "retained_kernel_data_sha256": DATA_PIN,
        "source_sha256": sha256(HEADER.read_bytes()),
        "validator_sha256": sha256(Path(__file__).read_bytes()),
        "compiler": args.compiler,
        "frames_compared": sum(fixture.counts.values()),
        "provider_calls": {f"{pc:06X}": count for pc, count in sorted(fixture.counts.items())},
        "native_frames_sha256": fixture.frames.hexdigest(),
        "compared": ["all eight general registers", "defined arithmetic and unchanged control flags",
                     "complete 116-byte context and adjacent guards", "20-byte digest and adjacent guards"],
        "scope": "Caller-visible ABI and source storage, with the original kernel's transient stack scratch outside the comparison",
        "lockout": {"map_sha256": LOCKOUT_PIN, "offset": MAP_START, "updates": [FIRST_BYTES, SECOND_BYTES],
                    "digest_sha1": digest},
        "signed_lockout": {"signing_row": LOCKOUT_SIGNING_ROW,
                           "sections": [[MAP_START, FIRST_BYTES], [MAP_START+FIRST_BYTES, SECOND_BYTES],
                                        [bsp_offset, bsp_bytes]],
                           "digest_sha1": complete_digest,
                           "matches_original_builtin_digest": complete_digest == expected},
        "scratch": str(scratch),
    }
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + "\n")
    print(f"SHA-1 TU1.5 matched {report['frames_compared']} original hardware frames. Signed Lockout SHA-1 {complete_digest}")


if __name__ == "__main__":
    main()
