"""Exact fullBBD10 object parent-hierarchy attached predicate owner authentication and default install."""
import hashlib,re
CONTEXTS={
 'd172508db4b53046a0a2fea880967003ec23ef2377ab303f2743d96ae7028b08':{
  'dd420e389ace10e043973198d59268c875bebb8a0e7ed2d2f2d04ea2f4f46981',
  '5eab69b03c4be4556290b5ba3e7765897c12d0064ea5b20267317b365ea4a657',
 },
 '12431dc93389ec265834e077e6334e892efafcec64e89d4e12abeb4d9251b3c9':{
  '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4',
 },
}
# BBD10 is a pure leaf: no callees.
PREFIX='\n    if(halo2::native_object_hierarchy_root_detail::bridge(s))return;'
INCLUDE='#include "rendering/native_tu15_object_hierarchy_root.hpp"\n'
BODY=re.compile(r'static void run_bbd10\(WorldState &s\) \{.*?\n\}',re.S)
SITES=19
def digest(text):return hashlib.sha256(text.encode()).hexdigest()
def canonical_body(body):
    opening=body.index('{')+1
    return body[:opening]+body[opening+len(PREFIX):]if body[opening:].startswith(PREFIX)else body
def authenticate(source):
    matches=list(BODY.finditer(source))
    if len(matches)!=1:raise ValueError('Expected one completeBBD10 object hierarchy root owner')
    match=matches[0];body=canonical_body(match[0]);pin=digest(body)
    if pin not in CONTEXTS:raise ValueError('CompleteBBD10 object hierarchy root body drift')
    resolver=re.search(r'std::uint32_t selected\(std::uint32_t p,SourcePhysicsContactImage image\)\{.*?\}\}',source,re.S)
    if not resolver or digest(resolver[0])not in CONTEXTS[pin]:raise ValueError('CompleteBBD10 object hierarchy root context drift')
    from native_selected_operand_binding import require_selected_identity
    require_selected_identity(source,body,CONTEXTS[pin])
    return match,body
def replace_object_hierarchy_root(source):
    if not BODY.search(source):return source
    match,body=authenticate(source);opening=body.index('{')+1;bound=body[:opening]+PREFIX+body[opening:]
    if match[0]!=bound:source=source[:match.start()]+bound+source[match.end():]
    if source.count(INCLUDE)>1:raise ValueError('Duplicate object hierarchy root include')
    return source if INCLUDE in source else INCLUDE+source


def install(canonical, output):
    """Bind the literal live-support copy after operand specialization."""
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return output, []
    raw = BODY.search(canonical)
    if not raw or digest(raw[0]) != '12431dc93389ec265834e077e6334e892efafcec64e89d4e12abeb4d9251b3c9':
        return output, []
    # This complete copy has no selected operands or child calls. Its only
    # preparation is the one-for-one instruction-cursor substitution.
    prepared = re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                      r's.instruction_literal(\1);', raw[0])
    found = BODY.search(output)
    if not found or found[0] != prepared:
        return output, []
    opening = output.index('{', found.start()) + 1
    return INCLUDE + output[:opening] + PREFIX + output[opening:], ['bbd10']


SIBLING_SITES = {
    'source_run_ai_frame_tu15': ('2cae7a',),
    'source_run_shadow_frame_tu15': ('3d7ba', '4bccb'),
}
OBSERVED_INCLUDE = '#include "rendering/native_observed_object_hierarchy_root.hpp"\n'


def install_sibling(canonical, output, owner, *, literal):
    """Use the shared observed hierarchy walk in a fixed TU1.5 compiler alias."""
    from specialize_native_operands import INSTRUCTION

    original, reference = authenticate(canonical)
    found = BODY.search(output)
    public = re.search(rf'^void {owner}\(.*?^}}', canonical, re.M | re.S)
    sites = SIBLING_SITES[owner]
    if (not found or not public or OBSERVED_INCLUDE in output or
            'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public[0] or
            public[0].count('case 0xbbd10u:run_bbd10(s);break;') != 1 or
            canonical.count('if(target==selected(0xbbd10u,s.image)){run_bbd10(s);return;}') != 1):
        raise ValueError(f'Invalid TU1.5 BBD10 sibling owner {owner}')
    callers = re.findall(r's\.push\(0x([0-9a-f]+)u,selected\(0x[0-9a-f]+u,s.image\)\);run_bbd10\(s\);',
                         canonical)
    if tuple(callers) != sites or any(text.count('run_bbd10(s);') != len(sites) + 2
                                     for text in (canonical, output)):
        raise ValueError(f'TU1.5 BBD10 sibling routes changed in {owner}')
    expected = original[0]
    if literal:
        expected = re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1', expected)
        expected = INSTRUCTION.sub(r's.instruction_literal(\1);', expected)
    if found[0] != expected or len(INSTRUCTION.findall(reference)) != SITES:
        raise ValueError(f'Prepared TU1.5 BBD10 sibling body changed in {owner}')
    tag = 'true' if literal else 'false'
    replacement = ('static void run_bbd10(WorldState &s) {\n'
                   f'    halo2::native_observed_object_hierarchy_root::run<{tag}>(s);\n'
                   '}')
    return OBSERVED_INCLUDE + output[:found.start()] + replacement + output[found.end():], {
        'bbd10': dict(owner=owner, original_body_sha256=digest(reference), observation_sites=SITES,
                      literal_callbacks=literal, reference_body_retained=False, direct_call_sites=list(sites))
    }
