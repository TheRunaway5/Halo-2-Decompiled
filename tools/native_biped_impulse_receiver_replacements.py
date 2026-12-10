"""Bind the authenticated receiver frames into the actual DeathCycle owner."""

from dataclasses import dataclass
import hashlib


UNIT = 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
HEADER = 'src/gameplay/units/native_tu15_biped_impulse_receiver.hpp'
ANCHOR = '#include "physics/runtime/physics_world_runtime_internal.hpp"\n'
INCLUDE = '#include "gameplay/units/native_tu15_biped_impulse_receiver.hpp"\n'
REFERENCE = '#if 0  // Retained source reference for the paired receiver audit.\n'
END = '#endif\n'
UNREACHABLE = 'throw std::runtime_error("Original solver fell outside authenticated CFG");'


def marker(site):
    return f'if(s.services.instruction){{s.services.instruction(0x{site:x}u);}}'


@dataclass(frozen=True)
class Slice:
    begin: str
    end: str
    bound: str
    sha256: str
    literal_sha256: str


PARENT_BEGIN = Slice(marker(0xb98b0), marker(0xb98e4), '''    if (native_tu15_biped_impulse_receiver::BipedImpulseReceiver{s}.resolve_impulse(
        [](auto &value) { run_1cd7f0(value); })) goto Lb994b;
''', '5376c2b02e8c08359db3d23161ec8f63d1482fbc1c140711ad71231f4be82b15',
    '14082d36ca74ac6db9af46e1778e3e50a174eccbb8a6c737d61877f1e7d6fb32')
PARENT_END = Slice('Lb994b: ', UNREACHABLE, '''Lb994b:
    native_tu15_biped_impulse_receiver::BipedImpulseReceiver{s}.finish();
    return;
''', 'f9f7ac4efba5ee07f836d08b5317181514595bfe4be5fc016bfc342237fa78da',
    '7d446aead26d1817f35febd7866ad7b270414b25c22f3ce5eb5fc79b9e0e053d')
CHILD_BEGIN = Slice(marker(0x1cd7f0), marker(0x1cd82b), '''    if (native_tu15_biped_impulse_receiver::ImpulseDependency{s}.has_no_dependency()) goto L1cdb48;
''', 'feeb8b291843e7cc8f4a79514fa4e0af9c4adbe48801db5b964fa54d80e725b5',
    '8485e502862b34fc0a11993ab85586ba07eaadf36cff305b4713aa32cbe2d1b5')
CHILD_END = Slice('L1cdb48: ', UNREACHABLE, '''L1cdb48:
    native_tu15_biped_impulse_receiver::ImpulseDependency{s}.finish();
    return;
''', '9b88b48382cf840d3e9785564552499fb9bc19ee39f95eee65eb6274426673ef',
    '3c42ed460bff63c9ac54957bef63ae40f1ffa96667c1487af6068b04f78c1374')
SLICES = (PARENT_BEGIN, PARENT_END, CHILD_BEGIN, CHILD_END)


def authenticate(block, raw):
    if not raw.startswith(block.begin) or hashlib.sha256(raw.encode()).hexdigest() not in (block.sha256, block.literal_sha256):
        raise ValueError(f'Original biped receiver slice changed at {block.begin}')


def strip(source):
    if INCLUDE not in source:
        return source
    if source.count(INCLUDE) != 1:
        raise ValueError('Biped receiver include changed')
    for block in SLICES:
        wrapper = block.bound + REFERENCE
        if source.count(wrapper) != 1:
            raise ValueError('Biped receiver binding changed')
        before, retained = source.split(wrapper, 1)
        raw, after = retained.split(END, 1)
        authenticate(block, raw)
        if not after.startswith(block.end):
            raise ValueError('Biped receiver continuation changed')
        source = before + raw + after
    return source.replace(INCLUDE, '', 1)


def install(source):
    if source != strip(source):
        return source
    if source.count(ANCHOR) != 1:
        raise ValueError('Biped receiver include anchor changed')
    for block in SLICES:
        if source.count(block.begin) != 1:
            raise ValueError('Biped receiver source entry changed')
        start = source.index(block.begin)
        end = source.index(block.end, start)
        raw = source[start:end]
        authenticate(block, raw)
        source = source[:start] + block.bound + REFERENCE + raw + END + source[end:]
    return source.replace(ANCHOR, ANCHOR + INCLUDE, 1)
