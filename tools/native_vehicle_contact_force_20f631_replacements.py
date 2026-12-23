"""Bind the native parent work surrounding the three Original force callbacks."""

from collections import Counter
import re

from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_contact_force_20f631.hpp"\n'
DETAIL = 'halo2::native_vehicle_contact_force_20f631_detail'
MOTION_UNIT = '2aedab2ca8c33ffc6b63e8d2ac11eb2f163f5f36a3b3b2b7d12bc296da0fde8a'
MOTION_ENTRIES = ('f35c0', 'f4650')
REGION = re.compile(r'^L20ad31:[\s\S]*?(?=^L20ade0:)', re.M)
CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
SPANS = (
    ('20ad31', '20ad4c', 9, 'fb9fbda0838d537d175a6476dfb4c1887d5f1cafafe71c1588682635d4531cc9',
     'db5a6df2d64b91d572145dfa2182cd28fa279436fe35ac0b59bced7bb6fb58d4', ('20ad4c',)),
    ('20ad51', '20ad85', 18, 'ca60525786d41cef775c47e8959ebea044e4915164531d14473a83975b4228b9',
     '63a36154184a1f540966e5e3cb538e0d7532e2380250ea427ab270379ee5df7a', ('20ad85',)),
    ('20ad8a', '20adc1', 18, 'd9e06872a4d6261f47f5cbd295b32e6d852869eb9797634826b6aee22e40486b',
     '547c9d21a9528998a353421d3ab961224e16c1c99dc2fb16edc53e8d5b705e0a', ('20adcf',)),
    ('20adc1', '20adca', 4, '33c0717fa42ff7dde6e81894fe8f87a441ac201192948f3366319bb290acbca9',
     'eb957283f9616cdc3d7091c92015cc5a792da387bdfaee1a88d4d4834832e722', ('20adca',)),
    ('20adcf', '20ade0', 2, '2eccfad76a6d8b150e55a7101c99b5002d6a8670082afba2fd672fe83eecd669',
     '97e26652d44844bdeb9bf0c3e0676daaf31f2787aaa2115b7d6a62412b98e492', ('20ade0',)),
)
CALLS = (('20ad4c', '20b2b0', '20ad51'), ('20ad85', '20b2b0', '20ad8a'), ('20adca', '20b3b0', '20adcf'))
ACTUAL = (('20b2b0', '20fbb0'), ('20b3b0', '20fcb0'), ('20ad51', '20f651'),
          ('20ad8a', '20f68a'), ('20adcf', '20f6cf'))
PUSHES = (('20ad3c','20ad3d','20ad42','20ad4a','20ad4b'),('20ad75','20ad76','20ad7b','20ad83','20ad84'),
          (),('20adc5','20adc7'),())


def region(source):
    owner = OWNER.search(source)
    found = REGION.search(owner[0]) if owner else None
    if found is None:
        raise ValueError('Vehicle 20F631 force region is missing')
    return found, owner


def span(owner, index):
    low, high, *_ = SPANS[index]
    found = re.search(rf'^.*instruction(?:_literal)?\(0x{low}u\)[\s\S]*?(?=^.*instruction(?:_literal)?\(0x{high}u\))', owner, re.M)
    if not found:
        raise ValueError(f'Vehicle force parent 20F631 stage {index} missing')
    return found


def canonical_owner(canonical):
    found, owner = region(canonical)
    inside = found[0]
    outer = owner[0][:found.start()] + owner[0][found.end():]
    labels = set(re.findall(r'^L([0-9a-f]+):', inside, re.M))
    inbound = Counter(target for target in re.findall(r'goto L([0-9a-f]+);', outer) if target in labels)
    vocab = ('case 0x209a50u:return 0x20e350u;', 'case 0x209a50u:run_209a50(s);break;',
             *(f'case 0x{pc}u:return 0x{actual}u;' for pc, actual in ACTUAL))
    if inbound != {'20ad31':1, '20adc1':1} or any(canonical.count(route) != 1 for route in vocab):
        raise ValueError('Vehicle 20F631 incoming continuation or selected map changed')
    for site, target, resume in CALLS:
        call = (f'const auto target=selected(0x{target}u,s.image);'
                f's.push(0x{site}u,selected(0x{resume}u,s.image));dispatch(s,target,0x{site}u,false);')
        if inside.count(call) != 1:
            raise ValueError(f'Original vehicle force child call {site} changed')
    return owner[0]


def prepared_reference(canonical, index):
    owner = canonical_owner(canonical)
    stage = span(owner, index)[0]
    _, _, sites, raw, prepared, _ = SPANS[index]
    fallback, count = CALLBACK.subn(r's.instruction_literal(\1);', stage)
    if count != sites or digest(stage) != raw or digest(fallback) != prepared:
        raise ValueError(f'Vehicle 20F631 phase {index} changed')
    return fallback


def atomic_fallback(stage, index):
    if tuple(re.findall(r'\bs\.push\(0x([0-9a-f]+)u,', stage)) != PUSHES[index]:
        raise ValueError(f'Vehicle 20F631 phase {index} push topology changed')
    return re.sub(r'\bs\.push\((0x[0-9a-f]+u,[^;]+)\);',
        r'if(s.image==SourcePhysicsContactImage::TitleUpdate15)halo2::native_two_bone_solve::push_word(s,\1);else s.push(\1);', stage)


def exit_label(pc):
    return f'L_contact_force_child_{pc}' if any(pc == site for site, *_ in CALLS) else f'L{pc}'


def stage_hook(canonical, index):
    entry, _, _, _, _, exits = SPANS[index]
    stage = atomic_fallback(prepared_reference(canonical, index), index)
    label = f'L{entry}: '
    original_entry = stage.startswith(label)
    if original_entry:
        stage = stage.removeprefix(label)
    sites = re.findall(r'instruction_literal\(0x([0-9a-f]+)u\)', stage)
    for pc in sites[1:]:
        pattern = rf'^([^\n]*instruction_literal\(0x{pc}u\);)'
        stage, count = re.subn(pattern, rf'L_contact_force_resume_{pc}:\n\1', stage, flags=re.M)
        if count != 1:
            raise ValueError(f'Vehicle 20F631 resume label {pc} changed')
    cases = ''.join(f'    case 0x{pc}u: goto L_contact_force_resume_{pc};\n' for pc in sites[1:])
    cases += ''.join(f'    case 0x{pc}u: goto {exit_label(pc)};\n' for pc in exits)
    if index in (0, 1):
        child_return = CALLS[index][2]
        cases += f'    case 0x{child_return}u: goto L_contact_force_join_{child_return};\n'
    if index in (1, 2):
        label = (label.rstrip()+'\n' if original_entry else '') + f'L_contact_force_join_{entry}:'
        original_entry = True
    return ((label.rstrip()+'\n' if original_entry else '')+
            f'    switch ({DETAIL}::bridge(s,0x{entry}u)) {{\n'
            '    case 0: break;\n'+cases+
            '    default: throw std::logic_error("Unknown vehicle contact force continuation");\n    }\n'+stage)


def install(canonical, output):
    found, owner = region(output)
    if digest(canonical) != MOTION_UNIT:
        raise ValueError('Vehicle contact motion dispatch changed')
    bindings = {}
    for entry in MOTION_ENTRIES:
        raw = f'case 0x{entry}u:run_{entry}(s);break;'
        bound = (f'case 0x{entry}u: {{ halo2::native_frame_vehicle_contact::Motion active(s,entry); '
                 f'run_{entry}(s); break; }}')
        bindings[raw] = bound
    if output.count(INCLUDE) == 1 and found[0].count(DETAIL+'::bridge') == len(SPANS):
        if any(output.count(bound) != 1 for bound in bindings.values()):
            raise ValueError('Vehicle contact motion binding changed')
        return output, ['20f631']
    if INCLUDE in output:
        raise ValueError('Unexpected active contact-force include')
    existing = found[0]
    # Capturing all offsets against the same input keeps neighboring real calls
    # and child return PCs at their existing generated dispatch sites.
    pieces = []
    cursor = 0
    for index, span_data in enumerate(SPANS):
        low, high, *_ = span_data
        first = re.search(rf'^.*instruction_literal\(0x{low}u\)', existing, re.M).start()
        last = re.search(rf'^.*instruction_literal\(0x{high}u\)', existing, re.M)
        stop = last.start() if last else len(existing)
        original = existing[first:stop]
        if original != prepared_reference(canonical, index):
            raise ValueError(f'Unexpected active contact-force phase {index}')
        pieces.extend((existing[cursor:first],stage_hook(canonical,index)))
        cursor = stop
    pieces.append(existing[cursor:])
    active = ''.join(pieces)
    for site, _, _ in CALLS:
        marker = f's.instruction_literal(0x{site}u);'
        if active.count(marker) != 1:
            raise ValueError(f'Original force CALL instruction {site} changed')
        active = active.replace(marker, f'{exit_label(site)}: {marker}', 1)
    start, end = owner.start()+found.start(), owner.start()+found.end()
    result = INCLUDE + output[:start] + active + output[end:]
    for raw, bound in bindings.items():
        if result.count(raw) != 1:
            raise ValueError('Missing vehicle contact motion owner')
        result = result.replace(raw, bound, 1)
    return result, ['20f631']
