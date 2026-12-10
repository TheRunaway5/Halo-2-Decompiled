#!/usr/bin/env python3
"""Capture the original damage aftermath gate and authored no-model return."""

import struct

import native_damage_reporting_reference as reporting


setup, contact, impact = reporting.setup, reporting.contact, reporting.impact
attribution, local = reporting.attribution, reporting.local
ENTRY, CONTINUE, AFTERMATH = 0xda777, 0xda7ab, 0xde1d0
STACK_PROBE, MODEL, MODEL_LIMIT, REGION_BITS = 0x32a660, 0xd80a0, 0xde090, 0xddd60
RANGES = (
    (ENTRY, CONTINUE, 0xf50, 'f4afb8f1a1c2f47048093c76f2116e9e0e17bbb7be42aef01ed92c806f3e0f54',
     'f4afb8f1a1c2f47048093c76f2116e9e0e17bbb7be42aef01ed92c806f3e0f54'),
    (AFTERMATH, 0xde4f8, 0xf50, '130bdb6ce9e5c8c97dcc8013d02ac65c0f5ba4314abd7f1c08482101f486d649',
     'a98091552fcd458bda67d76a5f470d58e4dc4a7a8b53429b244ba2f1a76b34a1'),
    (MODEL_LIMIT, 0xde1c1, 0xf50, '0a7b47a198401459704d20fe8ac4d617f78d6b731d09f06a44564ade6e3ca367',
     '72e2417d3c76e2735734ac9d0469b27649f9a5a663b3c0f377ce90f73fe26470'),
    (REGION_BITS, 0xde083, 0xf50, '68869cc5e3299a98d861688a64a1e0fec4f93ea8ba08fae3288a8e57fec7fe21',
     'd9de45a0f00e70c935c878ba91e2cbf68624e0486e3e91e4223cf38ae7fd446e'),
    (STACK_PROBE, 0x32a6a1, 0x3b70, 'b77ad187f6f3db2a5ae4f8e214b023d7c62ce25a38ce769a993d2a8c81643760',
     'b77ad187f6f3db2a5ae4f8e214b023d7c62ce25a38ce769a993d2a8c81643760'),
    setup.RANGES[1],
)
CASES = (
    ('authored_no_model_absent_handle', None),
    ('declared_handle_with_empty_masks', (0, 0)),
    ('first_mask_calls_no_model_aftermath', (1, 0)),
    ('second_mask_calls_no_model_aftermath', (0, 2)),
    ('overlapping_dwords_pass_both_masks', (0x8111, 0x1002)),
)


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    reporting.authenticate(image, code, profile)
    for start, end, _, disc_hash, update_hash in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (
            update_hash if profile == 'tu15' else disc_hash)
    for pc, target in ((0xda782, CONTINUE), (0xda792, CONTINUE), (0xda7a6, AFTERMATH), (0xde1d5, STACK_PROBE),
                       (0xde21e, MODEL), (0xde27a, MODEL_LIMIT), (0xde281, REGION_BITS), (0xddd65, STACK_PROBE)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)


def capture(cpu, image, code, stock, profile, seed, name, masks, models):
    _, sizes, request = setup.prepare(cpu, image, code, stock, profile, seed, setup.Case(name), models)
    source = lambda actual: select(actual, profile)
    regs = impact.run_until(cpu, source(ENTRY))
    sp = regs.rsp
    body = contact.word(cpu, sp + 0x18)
    target = contact.word(cpu, sp + 0x10c)
    assert regs.rbp == request and target == setup.VICTIM and body == contact.PARENT
    assert contact.word(cpu, body) == int(stock.target['datum'], 16)
    assert struct.unpack_from('<I', stock.target_definition, 0x38)[0] == local.NONE
    assert contact.word(cpu, body + 0xb4) == local.NONE
    if masks is not None:
        # The authored no-model definition prevents a physics-handle lookup.
        cpu.write(body + 0xb4, impact.words(0x51510003))
        cpu.write(sp + 0x60, struct.pack('<HH', *masks))

    mapped_stack = min(at for at, size in sizes.items() if at <= sp < at + size)
    lower_stack = sp - 0x6000
    if lower_stack < mapped_stack:
        for at, size in tuple(sizes.items()):
            if lower_stack <= at < mapped_stack:
                assert at + size <= mapped_stack
                del sizes[at]
        sizes[lower_stack] = mapped_stack - lower_stack
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    args = impact.words(source(CONTINUE), target, contact.word(cpu, sp + 0x60), contact.word(cpu, sp + 0x62))
    flags = reporting.body_stage.force
    entries, entry_flags_masks, sites, reads, stores = [], [], [], [], []
    spans = [(source(start), source(start) + end - start) for start, end, *_ in RANGES]
    providers = {start for start, _ in spans[1:]}
    probe_sizes = []
    while regs.rip != source(CONTINUE):
        pc = regs.rip
        assert len(sites) < 240 and any(start <= pc < end for start, end in spans), (name, profile, hex(pc))
        if pc in providers:
            entries.append((pc, contact.frame(cpu, regs)))
            mask = flags.FLAGS_DEFINED
            if pc == source(MODEL):
                mask = flags.FLAGS_AFTER_SHIFT_TWO
            elif pc == source(MODEL_LIMIT):
                mask = flags.FLAGS_NO_AUXILIARY
            entry_flags_masks.append(mask)
        if pc == source(AFTERMATH):
            assert regs.rsp == sp - 16 and cpu.read(regs.rsp, len(args)) == args
        elif pc == source(STACK_PROBE):
            probe_sizes.append(regs.rax)
            assert contact.word(cpu, regs.rsp) == source(0xde1da if len(probe_sizes) == 1 else 0xddd6a)
        elif pc == source(MODEL):
            assert regs.rcx == target
        elif pc == source(MODEL_LIMIT):
            assert regs.rax == target
        elif pc == source(REGION_BITS):
            assert cpu.read(regs.rsp, 12) == impact.words(source(0xde286), target, 0x7fffffff)
        op = code.at(pc)
        assert cpu.read(pc, op.size) == op.bytes
        sites.append(pc)
        if pc in (source(0x32a689), source(0x32a696)):
            # Capstone leaves the explicit read unmarked for these TEST forms.
            assert (op.mnemonic, op.op_str) == ('test', 'dword ptr [ecx], eax')
            operands = [(regs.rcx, 4)]
        else:
            operands = attribution.read_operands(op, regs)
        for address, size in operands:
            assert any(at <= address and address + size <= at + length for at, length in sizes.items()), (
                name, profile, hex(pc), hex(address), size)
            reads.append([pc, address, size, cpu.read(address, size).hex()])
        pending = [(address, size, cpu.read(address, size).hex())
                   for address, size in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)

    assert regs.rsp == sp
    if masks is not None and any(masks):
        assert [pc for pc, _ in entries] == [source(pc) for pc in
            (AFTERMATH, STACK_PROBE, MODEL, MODEL_LIMIT, REGION_BITS, STACK_PROBE)]
        assert probe_sizes == [0x13e0, 0x447c]
        assert all(source(pc) in sites for pc in (0xde225, 0xde0d4, 0xdddba, 0xde292, 0xde4f5))
        assert all(sp - 0x6000 <= row[1] < sp for row in stores)
    else:
        assert not (entries or stores)
        assert sites[-1] == source(0xda782 if masks is None else 0xda792)
    return dict(name=name, profile=profile, entry=source(ENTRY), exit=regs.rip, flags_mask=flags.FLAGS_DEFINED,
                before=before, after=contact.frame(cpu, regs), reads=reads, stores=stores, sites=sites,
                entries=entries, entry_flags_masks=entry_flags_masks,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch):
    stock, models = local.stock_damage_reference(), setup.authored_models()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        path = scratch / f'original-damage-aftermath-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, name, masks, models)
                        for seed, (name, masks) in enumerate(CASES))
    return rows
