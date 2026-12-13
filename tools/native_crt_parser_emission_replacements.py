"""Bind verified CRT formatter stages in the TU1.5 LiveSupport parser."""

from hashlib import sha256
import re

from native_frame_misc_replacements import body, digest


BODY_PINS = ('9c966b093f944eac844912db2d533113dbb887ea938d05e33f064da619eea616',
             '6a2cfceeaeb45e6b1bc3113b373d9c3c7e5ba0e23d26d0b30bb3edf7f9761f86')
SLICE_PINS = ('a681528e04eaa6c40006cc04f8243236ad65df71352ad357ab15d86ef4adfc11',
              'd1864998ff8cdd2be934b05dc917c0c58a02afd9617d303487adbe7c8e0fc250')
FRAME_PINS = (
    ('4e764dd69cd419cbd972ef22ee288ea963bb711c99d49fd8fe86441d8b6720ba',
     'b6df30a9444b52b71f9b587e5525e9678b1b9a68cf2124e6992e75a22bfdde57'),
    ('e55af1f25027e209368c375443430a0f543323c97e6e36fcd08e3bf2ede164a7',
     '4ac717b67e46837398f7ab63446decad21400e9d646448cef802abefb5ddf02a'),
)
GRAMMAR_PINS = ('f9ffcaae39125faad1d9828928e8fc2d047566630996c590ed3d908640dd5e08',
                'cdf556e22fbbe8ec88ac7d30448b485e6db755b0001b105d0e3e9b73f7cd667d')
COUNT_PINS = ('a52103a65413843974c471c396795b54d7d23a8fd3c841864b10e619792af18d',
              '86e4d0409d86deea51d53ab256dd5ef0aa138ed2460015eb0b83d3fabaf5a186')
INTEGER_PINS = ('b164e45adcdacc88bd7336b9433d0acd3f1fa28457e3a43979bc391ac931d761',
                '718e5aca7b3dd70225be546e780e79c4125e5d5c7548b026349a9b50dececc03')
FLOAT_PINS = (
    ('94556fac41b793449a02f91018314036c49db3eb25afc0f1b5c1f196be39b481',
     '0e46e262bd8d9e56ac5cbd6344dea62be74539aca84545a9d08207be487ab64f'),
    ('c550672daa8d39839210770b763e176e04f7a459f2dee3d2097c7732fe2e3077',
     '332f742f8ec2c4f55b168498d49398e1dfad4a65901320243724a78c0670be73'),
)
TEXT_PINS = (
    ('a6af351b9913f1f47fd8688a0c5061602d9bb2a140289f02c6f5db0fe63a7cc1',
     'bf7f347c7b7beb1ab0b3bf6fdbb0fc27dd16f1dbe7b79c05cbece9c748b62414',
     '3da6169ebe36ec1d6bb10d27c4dd672d565815f20cf3f12be465dcd64c40cf94'),
    ('b0e48b08507f0af2d6049c3e6ecfb6dcf607394bd5a44c7ec9246d6a1f7298bc',
     '041de17b57e9919d4c751fb1fab25b1826486f2aeb1691947246c992b199576b',
     '4b24df995555704d23afb4f2cadb05575a09bdfdb4670ff8e0c5bac05eea91ec'),
)
RADIX_PINS = (
    ('67dc94de60ec04c79aca43fbc25ac8513a585df13de9188aba364fb2fdba33c3',
     '3c84e00cb98ef7ba987675c20bf40bd1754068600ec734f5480293d5b2d688e7'),
    ('3f7c7389157b9808568cba853c6386fbd248ea2434e9f8c94bfdbbaae28e4cef',
     '6ce9a4453a2af54eea1997156007f8534f28cf6456cb03693e1c569dccdea613'),
)
CONVERSION_PINS = (
    '4cbb29ce40442e534cc1337fd20c41cac6583094785202208a8324075abf2aab',
    'b9109918feffa68f957682056b5934eddda30084997d6af99946700f2530bac6',
)
INCLUDE = '#include "physics/runtime/native_tu15_crt_formatter_parser.hpp"\n'
ENTRY, CLEANUP, RESUME = 'L32d8a8', 'L32d997', 'L32d9aa'
CHILDREN = ('32d1fd', '32d221', '3305b9', '32ed91')
CALLS = ('32d1fd', '32d221', '32d1fd', '3305b9', '32d221', '32d221', '32d1fd', '32ed91')
FRAME_HANDLERS = ('32d44a', '32d2cc', '32d2e9', '32d335', '32d370', '32d379', '32d3b1', '32d483')
GRAMMAR_HANDLERS = FRAME_HANDLERS[:-1]
CONVERSION = '32d483'
CONVERSION_ENTRIES = ('L32d483', 'L32d536', 'L32d6e0')
CONVERSION_EXITS = ('L32d509', 'L32d513', 'L32d585', 'L32d589', 'L32d5b3', 'L32d5c3', 'L32d5d1',
                    'L32d760', 'L32d763', 'L32d78c', 'L32d7a6', 'L32d8a5', 'L32d8a8')
CHARACTER = '32d1ca'
COUNT, COUNT_END = 'L32d7a6', 'L32d7d0'
INTEGER_NORMALIZE, INTEGER_END, DIVIDER = 'L32d7f8', 'L32d8a5', '3322a0'
FLOAT_UPPER, FLOAT_BASIC, FLOAT_HEAD_END = 'L32d509', 'L32d513', 'L32d536'
FLOAT_TAIL, FLOAT_END = 'L32d623', 'L32d6d9'
FLOAT_CALLS = ('32cf16', '46ec80', '46ec8c', '46ec84')
TEXT_FIRST, TEXT_SCRATCH, TEXT_COUNTED = 'L32d5b3','L32d5c3','L32d5d1'
TEXT_SHARED_END = 'L32d6e0'
TEXT_ENTRIES = (TEXT_FIRST,TEXT_SCRATCH,TEXT_COUNTED,FLOAT_END,INTEGER_END)
RADIX_HEAD, RADIX_TAIL = 'L32d585','L32d760'
RADIX_ENTRIES = (RADIX_HEAD,'L32d589','L32d590',RADIX_TAIL,'L32d763','L32d78c')
CFG_TRAP = 'throw std::runtime_error("Original solver fell outside authenticated CFG");\n'


def install(canonical, output, *, literal, native_entries):
    from native_model_marker_lookup_replacements import function

    provider = function(canonical, 'source_run_physics_live_support_tu15')
    original = body(canonical, '32d258', complete_cfg=True)
    current = body(output, '32d258', complete_cfg=True)
    if (provider.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1 or
            provider.count('case 0x32d258u:run_32d258(s);break;') != 1 or
            original is None or digest(original) != BODY_PINS[0] or
            current is None or digest(current) != BODY_PINS[literal] or INCLUDE in output):
        raise ValueError('LiveSupport CRT formatter parser body or image route changed')
    if any(entry not in native_entries for entry in (*CHILDREN, CHARACTER, DIVIDER)):
        raise ValueError('LiveSupport CRT formatter stages require their native direct children')

    parser = current[0]
    if any(parser.count(f'{label}:') != 1 for label in (ENTRY, CLEANUP, RESUME)):
        raise ValueError('LiveSupport CRT formatter emission label changed')
    begin = parser.index(ENTRY+':')
    end = parser.index(RESUME+':')
    frame_begin = parser.index('{\n')+2
    grammar_begin = parser.index('L32d2cc:')
    conversion_begin = parser.index(f'L{CONVERSION}:')
    float_head = parser.index(FLOAT_UPPER+':')
    float_head_end = parser.index(FLOAT_HEAD_END+':')
    radix_head = parser.index(RADIX_HEAD+':')
    text_first = parser.index(TEXT_FIRST+':')
    float_tail = parser.index(FLOAT_TAIL+':')
    float_end = parser.index(FLOAT_END+':')
    text_shared_end = parser.index(TEXT_SHARED_END+':')
    radix_tail = parser.index(RADIX_TAIL+':')
    count_begin = parser.index(COUNT+':')
    count_end = parser.index(COUNT_END+':')
    integer_end = parser.index(INTEGER_END+':')
    frame_end = parser.index(CFG_TRAP, end)
    opening = parser[frame_begin:grammar_begin]
    grammar = parser[grammar_begin:conversion_begin]
    count = parser[count_begin:count_end]
    integer = parser[count_end:integer_end]
    floating = (parser[float_head:float_head_end],parser[float_tail:float_end])
    text_slices = (parser[text_first:float_tail], parser[float_end:text_shared_end], parser[integer_end:begin])
    radix_slices = (parser[radix_head:text_first],parser[radix_tail:count_begin])
    fetch = parser[end:frame_end]
    original_slice = parser[begin:end]
    labels = set(re.findall(r'^(L[0-9a-f]+):', original_slice, re.M))
    outer_jumps = re.findall(r'\bgoto (L[0-9a-f]+);', parser[:begin]+parser[end:])
    inner_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);', original_slice))
    if (sha256(original_slice.encode()).hexdigest() != SLICE_PINS[literal] or
            labels.intersection(outer_jumps) != {ENTRY, CLEANUP} or
            inner_jumps-labels != {RESUME} or
            tuple(re.findall(r'\brun_([0-9a-f]+)\(s\);', original_slice)) != CALLS):
        raise ValueError('LiveSupport CRT formatter emission range or direct call graph changed')
    removed_labels = set(re.findall(r'^(L[0-9a-f]+):', opening+fetch, re.M))
    retained_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);', parser[grammar_begin:end]))
    frame_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);', opening+fetch))
    if (tuple(sha256(section.encode()).hexdigest() for section in (opening,fetch)) != FRAME_PINS[literal] or
            frame_jumps-removed_labels != {'L'+handler for handler in FRAME_HANDLERS} or
            retained_jumps.intersection(removed_labels) != {RESUME}):
        raise ValueError('LiveSupport CRT parser frame ranges or format-state edges changed')
    grammar_labels = set(re.findall(r'^(L[0-9a-f]+):', grammar, re.M))
    grammar_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);', grammar))
    outer_grammar_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);', parser[:grammar_begin]+parser[conversion_begin:]))
    if (sha256(grammar.encode()).hexdigest() != GRAMMAR_PINS[literal] or
            grammar_labels.intersection(outer_grammar_jumps) != {'L'+handler for handler in GRAMMAR_HANDLERS} or
            grammar_jumps-grammar_labels != {RESUME} or
            tuple(re.findall(r'\brun_([0-9a-f]+)\(s\);', grammar)) != (CHARACTER, CHARACTER)):
        raise ValueError('LiveSupport CRT formatter grammar range, edges or direct character calls changed')
    count_labels = set(re.findall(r'^(L[0-9a-f]+):', count, re.M))
    outer_count_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);', parser[:count_begin]+parser[count_end:]))
    count_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);', count))
    if (sha256(count.encode()).hexdigest() != COUNT_PINS[literal] or
            count_labels.intersection(outer_count_jumps) != {COUNT} or count_jumps-count_labels != {CLEANUP}):
        raise ValueError('LiveSupport CRT formatter count store range or branch edges changed')
    integer_labels = set(re.findall(r'^(L[0-9a-f]+):', integer, re.M))
    outer_integer_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);', parser[:count_end]+parser[integer_end:]))
    integer_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);', integer))
    if (sha256(integer.encode()).hexdigest() != INTEGER_PINS[literal] or
            integer_labels.intersection(outer_integer_jumps) != {COUNT_END,INTEGER_NORMALIZE} or
            integer_jumps-integer_labels != {ENTRY} or
            tuple(re.findall(r'\brun_([0-9a-f]+)\(s\);',integer)) != (DIVIDER,)):
        raise ValueError('LiveSupport CRT formatter integer stage range, edges or divide child changed')
    float_body = ''.join(floating)
    float_labels = set(re.findall(r'^(L[0-9a-f]+):',float_body,re.M))
    outer_float_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);',
        parser[:float_head]+parser[float_head_end:float_tail]+parser[float_end:]))
    float_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);',float_body))
    call_operands = re.findall(r'const auto target=(?:r\(s\.memory,\()?0x([0-9a-f]+)u',float_body)
    if (tuple(sha256(section.encode()).hexdigest() for section in floating) != FLOAT_PINS[literal] or
            float_labels.intersection(outer_float_jumps) != {FLOAT_UPPER,FLOAT_BASIC} or
            float_jumps-float_labels or tuple(call_operands) != FLOAT_CALLS or
            float_body.count('dispatch(s,target,') != len(FLOAT_CALLS)):
        raise ValueError('LiveSupport CRT formatter floating stage range, edges or live dispatch changed')
    text_body = ''.join(text_slices)
    text_labels = set(re.findall(r'^(L[0-9a-f]+):',text_body,re.M))
    text_outside = (parser[:text_first]+parser[float_tail:float_end]+parser[text_shared_end:integer_end]+parser[begin:])
    outer_text_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);',text_outside))
    text_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);',text_body))
    if (tuple(sha256(section.encode()).hexdigest() for section in text_slices) != TEXT_PINS[literal] or
            text_labels.intersection(outer_text_jumps) != set(TEXT_ENTRIES)-{FLOAT_END} or
            text_jumps-text_labels != {ENTRY} or re.search(r'\brun_[0-9a-f]+\(s\);|\bdispatch\(',text_body)):
        raise ValueError('LiveSupport CRT counted text finalization range, edges or direct call graph changed')
    radix_body = ''.join(radix_slices)
    radix_labels = set(re.findall(r'^(L[0-9a-f]+):',radix_body,re.M))
    radix_outer = parser[:radix_head]+parser[text_first:radix_tail]+parser[count_begin:]
    outer_radix_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);',radix_outer))
    radix_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);',radix_body))
    if (tuple(sha256(section.encode()).hexdigest() for section in radix_slices) != RADIX_PINS[literal] or
            radix_labels.intersection(outer_radix_jumps) != set(RADIX_ENTRIES)-{'L32d590'} or
            radix_jumps-radix_labels != {COUNT_END,INTEGER_NORMALIZE} or
            re.search(r'\brun_[0-9a-f]+\(s\);|\bdispatch\(',radix_body)):
        raise ValueError('LiveSupport CRT integer argument/radix ranges or continuations changed')

    conversion_letter = parser.index(CONVERSION_ENTRIES[1]+':')
    conversion = (parser[conversion_begin:float_head]+parser[conversion_letter:radix_head]+
                  parser[text_shared_end:radix_tail])
    conversion_outside = (parser[:conversion_begin]+parser[float_head:conversion_letter]+
                          parser[radix_head:text_shared_end]+parser[radix_tail:])
    conversion_labels = set(re.findall(r'^(L[0-9a-f]+):', conversion, re.M))
    conversion_jumps = set(re.findall(r'\bgoto (L[0-9a-f]+);', conversion))
    conversion_incoming = set(re.findall(r'\bgoto (L[0-9a-f]+);', conversion_outside))
    if (sha256(conversion.encode()).hexdigest() != CONVERSION_PINS[literal] or
            conversion_labels.intersection(conversion_incoming) != {CONVERSION_ENTRIES[0]} or
            conversion_jumps-conversion_labels != set(CONVERSION_EXITS) or
            tuple(re.findall(r'\brun_([0-9a-f]+)\(s\);', conversion)) != ('3305b9',)):
        raise ValueError('LiveSupport CRT conversion dispatch ranges, edges or direct character route changed')

    tag = 'true' if literal else 'false'
    result = f'''static void run_32d258(WorldState &s) {{
    halo2::native_tu15_crt_stdio::run_formatter_parser<{tag}>(
        s, run_{CHARACTER}, run_32d1fd, run_32d221, run_3305b9, run_32ed91, run_{DIVIDER},
        [](WorldState &owner, std::uint32_t target, std::uint32_t site) {{ dispatch(owner, target, site, false); }});
}}'''
    output = INCLUDE + output[:current.start()] + result + output[current.end():]
    return output, dict(owner='32d258', image='TitleUpdate15', entries=[ENTRY[1:], CLEANUP[1:]],
                        continuation=RESUME[1:], replaced_instruction_sites=92, literal_callbacks=literal,
                        original_body_sha256=BODY_PINS[0], replaced_range_sha256=SLICE_PINS[literal],
                        direct_children=list(CHILDREN),
                        frame=dict(entries=['32d258', RESUME[1:]], continuations=list(FRAME_HANDLERS),
                                   replaced_instruction_sites=48, replaced_range_sha256=list(FRAME_PINS[literal])),
                        grammar=dict(entries=list(GRAMMAR_HANDLERS), continuation=RESUME[1:],
                                     replaced_instruction_sites=129, replaced_range_sha256=GRAMMAR_PINS[literal],
                                     direct_character_calls=2, direct_child=CHARACTER),
                        count=dict(entries=[COUNT[1:]], continuation=CLEANUP[1:], replaced_instruction_sites=12,
                                   replaced_range_sha256=COUNT_PINS[literal]),
                        integer=dict(entries=[COUNT_END[1:],INTEGER_NORMALIZE[1:]],
                                     continuations=[INTEGER_END[1:],ENTRY[1:]], direct_child=DIVIDER,
                                     replaced_instruction_sites=85, replaced_range_sha256=INTEGER_PINS[literal]),
                        floating=dict(entries=[FLOAT_UPPER[1:],FLOAT_BASIC[1:]], continuation=FLOAT_END[1:],
                                      dispatch_operands=list(FLOAT_CALLS), replaced_instruction_sites=75,
                                      replaced_range_sha256=list(FLOAT_PINS[literal])),
                        text=dict(entries=[label[1:] for label in TEXT_ENTRIES], continuation=ENTRY[1:],
                                  replaced_instruction_sites=36, replaced_range_sha256=list(TEXT_PINS[literal])),
                        radix=dict(entries=[label[1:] for label in RADIX_ENTRIES if label!='L32d590'],
                                   continuations=[COUNT_END[1:],INTEGER_NORMALIZE[1:]], replaced_instruction_sites=27,
                                   replaced_range_sha256=list(RADIX_PINS[literal])),
                        conversion=dict(entries=[CONVERSION], continuations=[v[1:] for v in CONVERSION_EXITS],
                                        direct_child='3305b9', replaced_instruction_sites=103,
                                        replaced_range_sha256=CONVERSION_PINS[literal]),
                        observation_sites=607, replaced_total_instruction_sites=607)
