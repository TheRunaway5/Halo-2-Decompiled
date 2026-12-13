"""Install the observer-complete root location in its two TU1.5 owners."""

import hashlib
import re

import native_frame_misc_replacements as frame
from native_selected_operand_binding import require_selected_identity


ENTRY = 'bc330'
INCLUDE = '#include "rendering/native_observed_object_root_location.hpp"\n'
OWNERS = {
    'source_run_physics_live_support_tu15': (
        '93552d655fc5a475e9d10803aa6a5a0bbd245cdc82358869b4c481a222749222',
        8, 'case 0xbc330u:run_bc330(s);return;',
    ),
    'source_run_sandbox_special_tu15': (
        '9bb3a575d50befd413c29436dc985bf59fa30ea16049686141fb88dfa6c4ce6f',
        3, 'if(target==selected(0xbc330u,s.image)){run_bc330(s);return;}',
    ),
}
SANDBOX_RESOLVER = '0fddb23fd6f15344aa915c1c50b845847dd34460782d49467474e9e1cfed5fed'
SELECTED = re.compile(r'selected\((0x[0-9a-f]+u),s\.image\)')


def install(canonical, output, owner, *, literal):
    from specialize_native_operands import INSTRUCTION

    pin,calls,dispatch=OWNERS[owner]
    source,compiled=(frame.body(text,ENTRY,complete_cfg=True) for text in (canonical,output))
    if (not source or not compiled or f'void {owner}(' not in canonical or INCLUDE in output or
            hashlib.sha256(source[0].encode()).hexdigest()!=pin or len(INSTRUCTION.findall(source[0]))!=25):
        raise ValueError(f'Canonical TU1.5 root location changed in {owner}')
    calls_pattern=r'\brun_bc330\((?:s|active|value)\);'
    if any(text.count('case 0xbc330u:run_bc330(s);break;')!=1 or
           len(re.findall(calls_pattern,text))!=calls or
           text.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;')!=1
           for text in (canonical,output)):
        raise ValueError(f'TU1.5 root location routing changed in {owner}')
    require_selected_identity(canonical,source[0],(SANDBOX_RESOLVER,))
    expected=source[0]
    if literal:
        begin,end,_,_=frame.markers(ENTRY)
        opening=expected.index('{')+1
        expected=expected[:opening]+frame.prefix(ENTRY,source)+expected[opening:]
        expected=SELECTED.sub(r'\1',expected)
        expected=INSTRUCTION.sub(r's.instruction_literal(\1);',expected)
        reference=begin+frame.reference(ENTRY,source)+end
        if output.count(reference)!=1:
            raise ValueError(f'Configured TU1.5 root location reference changed in {owner}')
        output=output.replace(reference,'',1)
    current_dispatch=SELECTED.sub(r'\1',dispatch) if literal else dispatch
    if compiled[0]!=expected or canonical.count(dispatch)!=1 or output.count(current_dispatch)!=1:
        raise ValueError(f'Configured TU1.5 root location body or dispatch changed in {owner}')
    route = ('case 0xbc330u: run_bc330(active); return;' if owner.endswith('live_support_tu15')
             else 'case 0xbc330u: run_bc330(value); return;' if literal
             else 's.push(0x10a5f9u,selected(0x10a5feu,s.image));run_bc330(s);')
    if output.count(route)!=1:
        raise ValueError(f'Configured TU1.5 root location caller changed in {owner}')
    tag='true' if literal else 'false'
    wrapper=(compiled[0].split('\n',1)[0]+'\n'
             f'    halo2::native_observed_object_root_location::run<{tag}>(s);\n}}')
    return INCLUDE+output.replace(compiled[0],wrapper,1), {
        ENTRY: dict(owner=owner,original_body_sha256=pin,observation_sites=25,
                    literal_callbacks=literal,reference_body_retained=False)
    }
