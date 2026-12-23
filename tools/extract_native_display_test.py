"""Use the production display bindings with authenticated TU1.5 test callers."""
from pathlib import Path
from tempfile import TemporaryDirectory
from hashlib import sha256
import sys

import native_frame_misc_replacements as frame
from native_frame_display import owners


def cache_reference(source: Path) -> list[str]:
    from specialize_native_operands import CALL, CASE, MAPPING

    raw = source.read_text()
    if sha256(raw.encode()).hexdigest() != '980ce3a373bfa35a05fbb75d9dcdaae189f264c1e93aee09cdbaa9f50863e995':
        raise ValueError('Recheck the TU1.5 display cache reference and all children')
    start = raw.index('std::uint32_t sign_extend(')
    bodies = [raw[start:raw.index('\n}', start) + 2]]
    death = (source.parent / 'death_cycle_runtime_tu15_generated.cpp').read_text()
    if sha256(death.encode()).hexdigest() != 'd7539dd9ba2f1f9e13131c1cef6c4779d5e816e416a8029978b84bf74bc4b8fa':
        raise ValueError('Recheck the TU1.5 cache residency callback')
    mappings = [{int(k, 16): int(v, 16) for k, v in CASE.findall(MAPPING.search(text)['cases'])}
                for text in (raw, death)]
    for name in ('4057f0', '12fcb0', '16ea60', '12ef60', '140430', '12edf0'):
        addresses = mappings[name == '12fcb0']
        original = frame.body(death if name == '12fcb0' else raw, name, complete_cfg=True)[0]
        if name in ('16ea60', '12fcb0', '4057f0'):
            # Compare against the original instructions under the native
            # bitmap, page policy and resource busy adapters.
            original = original[:original.index('{') + 1] + '\n' + original[original.index('if(s.services.instruction)'):]
        for match in CALL.finditer(original):
            address = int(match[1], 16)
            if addresses.get(address) != address:
                raise ValueError(f'Remapped cache operand {address:#x} in {name}')
        bodies.append(original)
    return bodies


def extract(root: Path, output: Path) -> None:
    source = {
        '1307c0': root / 'src/physics/physics_live_support_tu15_generated.cpp',
        '12f110': root / 'src/gameplay/units/source_combat_action_tu15_generated.cpp',
    }
    functions = []
    cache = output.name == 'cache_reference.inc'
    for name, definition in (() if cache else owners().items()):
        raw = source[name].read_text()
        reference = frame.body(raw, name)
        if (not frame.admitted(raw, name) or frame.digest(reference) != definition['pin']):
            raise ValueError(f'Original display resource owner {name} changed')
        prepared, installed = frame.install(raw, raw, names=(name,))
        if installed != [name]:
            raise ValueError(f'Missing resource owner {name}')
        test = frame.body(prepared, name, complete_cfg=True)
        if not test or test[0].count('native_display_resources::run<') != 1:
            raise ValueError(f'Invalid display resource owner {name}')
        # The stock verification wrapper consumes a recorded child trace.
        # Here both sides must execute the same independent child fixture.
        original = reference[0].replace(f'run_{name}(', f'native_frame_misc_reference_{name}(', 1)
        functions.extend((original, test[0]))
    if cache:
        functions = cache_reference(source['12f110'])
    with TemporaryDirectory(dir=output.parent) as temp:
        generated = Path(temp) / output.name
        generated.write_text('\n'.join(functions) + '\n')
        generated.replace(output)


if __name__ == '__main__':
    extract(*map(Path, sys.argv[1:]))
