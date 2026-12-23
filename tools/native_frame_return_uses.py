"""Original TU1.5 register operands within one straight-line i386 block.

Capstone register sets do not describe the zeroed high dwords of a
scalar memory load, a shuffle selection, or which flags Jcc consumes.
Keep this separate from measured host state. An overlap is a candidate
for source review, never proof that the host transports that value.
"""
from collections import Counter, defaultdict

from capstone import x86_const as X
from native_execution_report import register_lanes

CF, PF, AF, ZF, SF, DF, OF = 1, 4, 16, 64, 128, 1024, 2048
ARITH = CF | PF | AF | ZF | SF | OF
CONDITIONS = {
    'o': OF, 'no': OF, 'b': CF, 'ae': CF, 'e': ZF, 'ne': ZF,
    'be': CF | ZF, 'a': CF | ZF, 's': SF, 'ns': SF, 'p': PF, 'np': PF,
    'l': SF | OF, 'ge': SF | OF, 'le': ZF | SF | OF, 'g': ZF | SF | OF,
}
SCALAR = {'addss', 'mulss', 'subss', 'divss', 'minss', 'maxss', 'cmpss'}
PACKED = {'addps', 'mulps', 'subps', 'divps', 'minps', 'maxps', 'andps', 'orps', 'xorps', 'andnps'}


class ReturnUses:
    def __init__(self):
        self.xmm = 0xffffffff
        self.flags = ARITH | DF
        self.status = 0xffff
        self.stack = list(range(8))
        self.reads = Counter()
        self.sites = []

    def read(self, kind, pc, bits):
        first = bits & ~self.reads[kind]
        if first:
            self.sites.append([kind, pc, first])
            self.reads[kind] |= first

    def vector(self, op):
        args, m = op.operands, op.mnemonic
        indexes = [a.reg-X.X86_REG_XMM0 if a.type == X.X86_OP_REG and
                   X.X86_REG_XMM0 <= a.reg <= X.X86_REG_XMM7 else None for a in args]
        if all(x is None for x in indexes):
            return
        dst, src = indexes[:2]
        left = right = write = 0
        if m in ('movaps', 'movups', 'movss'):
            if dst == src:
                return
            # Legacy MOVSS from memory zeros dwords 1..3, a register
            # source only replaces dword zero. Neither reads the merge.
            right = 1 if m == 'movss' else 15
            write = 15 if src is None else right
        elif m in ('movhps', 'movlps'):
            right = write = 12 if m == 'movhps' else 3
        elif m in ('comiss', 'ucomiss'):
            left = right = 1
        elif m in ('sqrtss', 'rsqrtss', 'rcpss', 'cvtsi2ss', 'cvttss2si', 'cvtss2si'):
            right = write = 1
        elif m in SCALAR or (m.startswith('cmp') and m.endswith('ss')):
            left = right = write = 1
        elif m == 'movmskps':
            right = 15
        elif m == 'shufps':
            selector = args[2].imm
            left = 1 << (selector & 3) | 1 << ((selector >> 2) & 3)
            right = 1 << ((selector >> 4) & 3) | 1 << ((selector >> 6) & 3)
            write = 15
        elif m in PACKED or (m.startswith('cmp') and m.endswith('ps')):
            write = 15
            if not (dst == src and m in ('xorps', 'andnps')):
                left = right = 15
        else:
            raise ValueError(f'Unhandled XMM operands at {op.address:#x} {m} {op.op_str}')
        for index, mask in ((dst, left), (src, right)):
            if index is not None:
                self.read('xmm', op.address, self.xmm & (mask << (4*index)))
        if dst is not None:
            self.xmm &= ~(write << (4*dst))

    def integer_flags(self, op):
        m = op.mnemonic
        use = killed = 0
        for prefix in ('cmov', 'set', 'j'):
            if m.startswith(prefix) and m[len(prefix):] in CONDITIONS:
                use = CONDITIONS[m[len(prefix):]]
        if m in ('sbb', 'adc', 'rcl', 'rcr', 'cmc'):
            use |= CF
        if m in ('pushf', 'pushfd'):
            use |= self.flags
        elif m == 'lahf':
            use |= ARITH & ~OF
        elif m in ('loope', 'loopne'):
            use |= ZF
        elif m.split()[-1] in ('movsb', 'movsw', 'movsd', 'stosb', 'stosw', 'stosd',
                               'lodsb', 'lodsw', 'lodsd', 'cmpsb', 'cmpsw', 'cmpsd',
                               'scasb', 'scasw', 'scasd'):
            use |= DF
        if m in ('add', 'adc', 'cmp', 'neg', 'sbb', 'sub', 'comiss', 'ucomiss',
                 'fcomi', 'fucomi', 'fcompi', 'fucompi'):
            killed = ARITH
        elif m in ('and', 'test', 'or', 'xor'):
            killed = ARITH & ~AF
        elif m in ('inc', 'dec'):
            killed = ARITH & ~CF
        elif m in ('mul', 'imul'):
            killed = CF | OF
        elif m in ('shl', 'shr', 'sar', 'sal') and op.operands[-1].type == X.X86_OP_IMM:
            n = op.operands[-1].imm & 31
            if n:
                killed = ZF | SF | PF
                if n < op.operands[0].size*8 or m == 'sar':
                    killed |= CF
                if n == 1:
                    killed |= OF
        elif m in ('clc', 'stc', 'cmc', 'bt', 'bts', 'btc', 'btr'):
            killed = CF
        elif m in ('cld', 'std'):
            killed = DF
        elif m in ('popf', 'popfd'):
            killed = self.flags
        elif m == 'sahf':
            killed = ARITH & ~OF
        self.read('eflags', op.address, self.flags & use)
        self.flags &= ~killed

    def floating(self, op):
        m = op.mnemonic
        if not m.startswith('f'):
            return
        indexes = [a.reg-X.X86_REG_ST0 for a in op.operands if a.type == X.X86_OP_REG
                   and X.X86_REG_ST0 <= a.reg <= X.X86_REG_ST7]

        def read_slot(index):
            if index < len(self.stack) and self.stack[index] is not None:
                self.read('x87_slots', op.address, 1 << self.stack[index])

        if m in ('fnstsw', 'fstsw'):
            self.read('x87_status', op.address, self.status)
        elif m in ('fnstcw', 'fstcw'):
            self.read('x87_control', op.address, 0xffff)
        elif m in ('fclex', 'fnclex'):
            self.status &= ~0x80ff
        elif m in ('fld', 'fild', 'fldz', 'fld1', 'fldpi', 'fldln2', 'fldl2e'):
            for index in indexes:
                read_slot(index)
            self.stack.insert(0, None)
        elif m in ('fst', 'fstp', 'fist', 'fistp', 'fisttp'):
            read_slot(0)
            for index in indexes:
                if index < len(self.stack):
                    self.stack[index] = None
            if m.endswith('p') and self.stack:
                self.stack.pop(0)
        elif m == 'fxch':
            # Capstone can expose the implicit ST(0) before the encoded slot.
            index = indexes[-1] if indexes else 1
            read_slot(0)
            read_slot(index)
            # Both values have already been recorded.
            for slot in (0, index):
                if slot < len(self.stack):
                    self.stack[slot] = None
        elif m.startswith(('fadd', 'fsub', 'fmul', 'fdiv', 'fiadd', 'fisub', 'fimul', 'fidiv',
                           'fcom', 'fucom', 'ficom', 'fsqrt', 'fcos', 'fabs', 'fchs', 'fsin', 'ftst')):
            read_slot(0)
            for index in indexes:
                read_slot(index)
            if m.startswith(('fcom', 'fucom', 'ficom', 'ftst')) and not m.endswith(('i', 'pi')):
                self.status &= ~0x4700
            if m.endswith('p') or m.endswith('pi'):
                if m.endswith('pp'):
                    read_slot(1)
                    del self.stack[:2]
                elif self.stack:
                    self.stack.pop(0)
        else:
            raise ValueError(f'Unhandled x87 operands at {op.address:#x} {m} {op.op_str}')

    def accept(self, op):
        self.vector(op)
        self.integer_flags(op)
        self.floating(op)


def lane_review(changes, counts, masks, transfers, rows, blocks):
    """Count overlapping returns exactly once, including GP-only rows."""
    samples = register_lanes(changes, counts, masks, '')
    if samples is None:
        return {}
    rest = masks.copy()
    by_call = defaultdict(list)
    for event, count in samples.items():
        site, target, tail, gp, xmm, flags, sw, cw, mxcsr, other = event
        rest[site, target, tail, gp, other & 1] -= count
        by_call[site, target, tail].append((gp, xmm, flags, sw, cw, other, count))
    for (site, target, tail, gp, unwind), count in rest.items():
        if count:
            by_call[site, target, tail].append((gp, 0, 0, 0, 0, unwind, count))
    fields = ('entry', 'tail', 'unwound', 'returns', 'any_operand', 'only_push',
              'no_overlap', 'gp', 'xmm', 'eflags', 'explicit_x87_status',
              'explicit_x87_control', 'x87_depth_with_input')
    totals, result = Counter(), []
    for (site, target, tail, n, *_), (_, resume, _, _) in zip(transfers, rows, strict=True):
        group = Counter()
        if resume is not None:
            gp_used, pushed = blocks[resume]['operand_masks']
            operand = blocks[resume]['state_masks']
        for gp, xmm, flags, sw, cw, other, count in by_call.pop((site, target, tail)):
            if other & 1:
                group['unwound'] += count
                continue
            if resume is None:
                group['tail' if tail else 'entry'] += count
                continue
            group['returns'] += count
            matching = {'gp': gp & gp_used, 'xmm': xmm & operand.get('xmm', 0),
                        'eflags': flags & operand.get('eflags', 0),
                        'explicit_x87_status': sw & operand.get('x87_status', 0),
                        'explicit_x87_control': cw & operand.get('x87_control', 0),
                        'x87_depth_with_input': (other & 4) and operand.get('x87_slots', 0)}
            for name, value in matching.items():
                if value:
                    group[name] += count
            group['any_operand' if any(matching.values()) else
                  'only_push' if gp & pushed else 'no_overlap'] += count
        if (sum(group[k] for k in fields[:4]) != n or
                sum(group[k] for k in fields[4:7]) != group['returns']):
            raise ValueError('Incomplete register lane review')
        totals.update(group)
        result.append([group[k] for k in fields])
    if by_call:
        raise ValueError('Unmapped register lane sample')
    return dict(lane_fields=fields, lane_rows=result, lanes_by_return=dict(totals),
                lane_scope='Rows follow transfers. Entry, tail, unwind and normal returns partition visits. '
                           'Any operand, only PUSH and no overlap partition normal returns. The other '
                           'counts overlap. Only explicit reads in the first original block are joined. '
                           'XMM uses one bit per dword, flags and status use bit masks. Incoming x87 '
                           'slots with a depth change are candidates only. Implicit floating-point '
                           'controls, x87 payloads and later blocks are excluded. This is not proof of '
                           'equivalent host reads or argument transport.')
