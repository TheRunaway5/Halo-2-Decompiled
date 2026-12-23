"""Check register operands against the supplied TU1.5 image for native comparisons."""
import hashlib
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools/reference/halo2-decompiled/tools'))
from xbe import Xbe

IMAGE_SHA256 = '21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd'


def authenticated_image(path):
    if hashlib.sha256(path.read_bytes()).hexdigest() != IMAGE_SHA256:
        raise ValueError("Reference arithmetic requires the original TU1.5 executable")
    return Xbe(path)


def original_arithmetic(body, image, sites, expected_count):
    initial = len(sites)
    # The compiler may exchange the operands of commutative intrinsics.
    # With two NaNs that can change the stored payload. Use the physical
    # register pair and authenticated instruction bytes in the oracle. No
    # production arithmetic helpers participate in this reference.
    def replace(match):
        pc, output, op, left, right = match.groups()
        assert left == output and pc not in sites
        modrm = 0xc0 | (int(left) << 3) | int(right)
        opcode = {'mul_ps': '0f59', 'add_ps': '0f58', 'add_ss': 'f30f58', 'mul_ss': 'f30f59'}[op]
        expected = bytes.fromhex(opcode) + bytes([modrm])
        actual = image.read(int(pc, 16), len(expected))
        assert actual == expected, pc
        sites[pc] = actual.hex()
        literal = ','.join(hex(byte) for byte in actual)
        clobbers = ','.join('"xmm' + reg + '"' for reg in sorted({left, right}))
        return (match[0].split(' s.xmm', 1)[0] +
                f' asm volatile("movups %1,%%xmm{left}; movups %2,%%xmm{right}; '
                f'.byte {literal}; movups %%xmm{left},%0" '
                f': "=m"(s.xmm[{left}]) : "m"(s.xmm[{left}]), "m"(s.xmm[{right}]) : {clobbers});')
    changed = re.sub(r'instruction\((?:world_observation_pc\(0x[0-9a-f]+u,)?0x([0-9a-f]+)u(?:,s\))?\);[^ ]* '
                     r's.xmm\[(\d)\]=_mm_(mul_ps|add_ps|add_ss|mul_ss)'
                     r'\(s.xmm\[(\d)\],s.xmm\[(\d)\]\);', replace, body)
    assert len(sites) - initial == expected_count
    return changed
