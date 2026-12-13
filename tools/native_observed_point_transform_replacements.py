"""Install the shared TU1.5 point transform in both complete compiler inputs."""

import hashlib
import re

from native_frame_misc_replacements import body
from native_selected_operand_binding import require_selected_identity


ENTRY = '145070'
INCLUDE = '#include "physics/runtime/native_observed_point_transform.hpp"\n'
OWNERS = {
    'source_run_physics_live_support_tu15': (
        '58db1c7ed797baa414dacdc124adc4027fb0697cdff05474c5646450ccbb8b9c',
        7, 'case 0x145070u:run_145070(s);return;',
    ),
    'source_run_sandbox_special_tu15': (
        '1af16d15579aae267a0bf89fb3cfb0638ae11ec6846312751f913bb58699070e',
        3, 'if(target==selected(0x145070u,s.image)){run_145070(s);return;}',
    ),
}
SANDBOX_RESOLVER = '0fddb23fd6f15344aa915c1c50b845847dd34460782d49467474e9e1cfed5fed'
SELECTED = re.compile(r'selected\((0x[0-9a-f]+u),s\.image\)')


def install(canonical, output, owner, *, literal):
    from specialize_native_operands import INSTRUCTION

    pin,calls,dispatch=OWNERS[owner]
    source,compiled=(body(text,ENTRY,complete_cfg=True) for text in (canonical,output))
    if (not source or not compiled or f'void {owner}(' not in canonical or INCLUDE in output or
            hashlib.sha256(source[0].encode()).hexdigest()!=pin or len(INSTRUCTION.findall(source[0]))!=49):
        raise ValueError(f'Canonical TU1.5 point transform changed in {owner}')
    calls_pattern=r'\brun_145070\((?:s|active|value)\);'
    if any(text.count('case 0x145070u:run_145070(s);break;')!=1 or
           len(re.findall(calls_pattern,text))!=calls or
           text.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;')!=1
           for text in (canonical,output)):
        raise ValueError(f'TU1.5 point transform routing changed in {owner}')
    require_selected_identity(canonical,source[0],(SANDBOX_RESOLVER,))
    expected=source[0]
    if literal:
        expected=SELECTED.sub(r'\1',expected)
        expected=INSTRUCTION.sub(r's.instruction_literal(\1);',expected)
    current_dispatch=SELECTED.sub(r'\1',dispatch) if literal else dispatch
    if compiled[0]!=expected or canonical.count(dispatch)!=1 or output.count(current_dispatch)!=1:
        raise ValueError(f'Configured TU1.5 point transform body or dispatch changed in {owner}')
    route = ('case 0x145070u: run_145070(active); return;' if owner.endswith('live_support_tu15')
             else 'case 0x145070u: run_145070(value); return;' if literal
             else 's.push(0x10a483u,selected(0x10a488u,s.image));run_145070(s);')
    if output.count(route)!=1:
        raise ValueError(f'Configured TU1.5 point transform caller changed in {owner}')
    tag='true' if literal else 'false'
    wrapper=(compiled[0].split('\n',1)[0]+'\n'
             f'    halo2::native_observed_point_transform::run<{tag}>(s);\n}}')
    return INCLUDE+output.replace(compiled[0],wrapper,1), {
        ENTRY: dict(owner=owner,original_body_sha256=pin,observation_sites=49,
                    literal_callbacks=literal,reference_body_retained=False)
    }
