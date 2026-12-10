"""Bind the exact short and extended TU1.5 Lens Draw packet returns."""

from native_lens_draw_device_state_replacements import CALLBACK, CANONICAL_PIN, OWNER
from native_lens_draw_packet_publication_replacements import BRANCH_LABEL, FALL_LABEL
from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "rendering/effects/native_tu15_lens_draw_packet_return.hpp"\n'
DETAIL = 'halo2::native_lens_draw_packet_return'
EXTENDED = f'{FALL_LABEL}: '
SHORT = f'{BRANCH_LABEL}: '
FOOTER = 'throw std::runtime_error("Original solver fell outside authenticated CFG");'
CANONICAL_ANCHOR = 'if(s.services.instruction){s.services.instruction(0x40467fu);}'
CANONICAL_PINS = ('f707091bac42e00f6075448c04966e24be40ec0536cc3a78e8b594612611ee86',
                  '464f994df5d4d03e94dc31903da525888acf71fb73391fafb8e92f6a54e7bd68')
PREPARED_PINS = ('ace774c3a5adf45803e74c4d08d720ce71a155cc29423e82246e535d5845d72d',
                 '0efd03cebb973bd54e440b40cb6cac52b2f893ce41b0f7b552fef366b8ec1c60')
SITES = (('40467f','404689','40468c','404692','404695','40469b','40469c','4046a1','4046a2','4046a4','4046a5','4046a6'),
         ('4046a7','4046a8','4046ad','4046ae','4046b0','4046b1','4046b2'))


def phases(owner, entry):
    extended, short = owner.split(entry,1)[1].split(SHORT,1)
    return extended,short.split(FOOTER,1)[0]


def install(canonical, prepared):
    original = function(canonical,OWNER)
    if digest(original) != CANONICAL_PIN or original.count(CANONICAL_ANCHOR) != 1:
        raise ValueError('Canonical Lens Draw packet-return owner changed')
    extended, short = phases(original,'\n'+CANONICAL_ANCHOR)
    if (digest(CANONICAL_ANCHOR+extended),digest(short)) != CANONICAL_PINS:
        raise ValueError('Canonical Lens Draw packet return changed')
    owner = function(prepared,OWNER)
    if (prepared.count(owner) != 1 or INCLUDE in prepared or owner.count(EXTENDED) != 1 or
            owner.count(SHORT) != 1 or owner.count(f'goto {FALL_LABEL};') != 1 or
            owner.count(f'goto {BRANCH_LABEL};') != 2 or owner.count(FOOTER) != 1):
        raise ValueError('Prepared Lens Draw packet-return ingress changed')
    extended, short = phases(owner,EXTENDED)
    if ((digest(extended),digest(short)) != PREPARED_PINS or
            tuple(tuple(CALLBACK.findall(phase)) for phase in (extended,short)) != SITES):
        raise ValueError('Prepared Lens Draw packet-return instructions changed')
    updated = owner.replace(EXTENDED,EXTENDED.rstrip()+'\n'+f'    if ({DETAIL}::run<true>(s)) return;\n',1)
    updated = updated.replace(SHORT,SHORT.rstrip()+'\n'+f'    if ({DETAIL}::run<false>(s)) return;\n',1)
    return INCLUDE + prepared.replace(owner,updated,1)
