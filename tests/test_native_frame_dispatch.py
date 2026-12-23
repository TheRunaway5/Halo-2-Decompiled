#!/usr/bin/env python3
"""Check TU1.5 dispatcher measurements against synthetic i386 instructions."""
from collections import Counter
from pathlib import Path
import sys
import unittest

import capstone

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from audit_native_frame_dispatch import Image, cursor_kind, join_operands, prefix, resolve
from audit_native_frame_dispatch import register_block, register_review
from native_execution_report import (BYTE_FIELDS, LANE_FIELDS, REGISTER_FIELDS, OPERAND_FIELDS, OPERAND_KINDS,
                                     SCALAR_FIELDS,
                                     observe_stack, stack_report)


def fixture(code):
    image = Image.__new__(Image)
    image.data = bytes.fromhex(code)
    image.sections = [(0x1000, len(image.data), 0, len(image.data))]
    image.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    image.md.detail = True
    image.cache = {}
    return image


class Instructions(unittest.TestCase):
    def test_stack_pointer_and_original_memory_direction(self):
        # push ebp / mov ebp, esp / sub esp, 8 / test [esp+16], edx /
        # fld [ebp+12] / fstp [ebp+12] / lea eax, [ebp+12] / ret
        image = fixture('55 89e5 83ec08 85542410 d9450c d95d0c 8d450c c3')
        reads, stop = prefix(image, 0x1000)
        self.assertEqual((reads, stop), ([(0x1006, 4, 4), (0x100a, 8, 4)], 'ret'))
        targets = {0x1000: dict(original_block_reads=reads)}

        def classify(pc, offset=4, width=4, kind=2):
            return cursor_kind(image, targets, (0x900, 0x1000, 0, pc, offset, width, kind, 1))

        self.assertEqual(classify(0x1006), 'entry_block_slot')
        self.assertEqual(classify(0x1006, 8), 'esp_relative')
        self.assertEqual(classify(0x100a), 'ebp_relative')
        self.assertEqual(classify(0x100a, 8, 2), 'different_width')
        self.assertEqual(classify(0x100d), 'no_explicit_read')
        self.assertEqual(classify(0x1010), 'no_explicit_read')
        self.assertEqual(classify(0x1013, 0), 'ret_word')
        self.assertEqual(classify(0x1013, 4), 'other_at_ret')
        self.assertEqual(classify(0x900), 'transfer_pc')
        self.assertEqual(classify(0x800), 'unknown_pc')
        self.assertEqual(classify(0x1006, kind=1), 'view')

    def test_block_limits_and_caller_pc(self):
        image = fixture('8b0424 7504 8b442404 c3')
        self.assertEqual(prefix(image, 0x1000), ([], 'jne'))
        self.assertEqual(prefix(fixture('5c 8b442404 c3'), 0x1000), ([], 'ret'))
        image = fixture('e800000000 ffd2 ffe3')
        self.assertEqual(resolve(image, {0x900: 0x1000}, 0x900, 0x1005, 0), (0x1000, 'direct'))
        self.assertEqual(resolve(image, {}, 0x1007, 0x2000, 1), (0x1007, 'indirect'))
        self.assertEqual(resolve(image, {}, 0x1005, 0x1005, 0), (None, 'entry'))
        with self.assertRaises(ValueError):
            resolve(image, {}, 0x1000, 0x1006, 0)

    def test_gp_operand_order_and_subregister_definitions(self):
        # push esi / mov bl,1 / mov eax,[esi] / xor edx,edx /
        # mov [ecx],ebx / test [esp+4],edi / call eax
        image = fixture('56 b301 8b06 31d2 8919 857c2404 ffd0')
        block = register_block(image, 0x1000)
        self.assertEqual(block['stop'], 'call')
        self.assertEqual(block['uses'], [
            ['ebx', 'value', 0x1007, 14], ['ecx', 'address', 0x1007, 15],
            ['edi', 'value', 0x1009, 15], ['esi', 'address', 0x1003, 15],
            ['esi', 'push', 0x1000, 15]])
        # A self move preserves the incoming value. The conditional
        # branch ends this block before either of the next operands.
        code = fixture('89c0 8d4000 8b00 7502 89d9 c3')
        self.assertEqual(register_block(code, 0x1000)['uses'], [['eax', 'address', 0x1005, 15]])
        long_block = fixture('90 ' * 141 + '8b442404 c3')
        self.assertEqual(register_block(long_block, 0x1000)['stop'], 'ret')
        self.assertEqual(prefix(long_block, 0x1000), ([(0x108d, 4, 4)], 'ret'))
        self.assertEqual(register_block(fixture('b480 ffd0'), 0x1000)['uses'],
                         [['eax', 'target', 0x1002, 13]])
        for insns in ('31c0', '19c0', '83e000', '83c8ff', '29c0'):
            self.assertEqual(register_block(fixture(insns+' ffd0'), 0x1000)['uses'], [])

    def test_vector_operands_and_flags(self):
        def masks(code):
            return register_block(fixture(code + ' c3'), 0x1000)['state_masks']

        self.assertEqual(masks('0f57c0 f30f58c1'), {'xmm': 0x10})
        # Scalar register MOVSS keeps high lanes, unlike a memory load.
        self.assertEqual(masks('f30f10c1 0f2900'), {'xmm': 0x1e})
        self.assertEqual(masks('f30f1000 0f2900'), {})
        self.assertEqual(masks('0f1600 0f2900'), {'xmm': 3})
        self.assertEqual(masks('0fc6c1aa'), {'xmm': 0x44})
        self.assertEqual(masks('0fc6c01b'), {'xmm': 15})
        self.assertEqual(masks('f30f52c1 f30f1100'), {'xmm': 16})
        self.assertEqual(masks('0f2ec1 7200'), {'xmm': 17})
        self.assertEqual(masks('40 7600'), {'eflags': 1})  # INC leaves CF
        self.assertEqual(masks('19c0'), {'eflags': 1})  # SBB EAX,EAX reads CF
        self.assertEqual(masks('f3ab'), {'eflags': 1024})
        self.assertEqual(masks('d3e8 7500'), {'eflags': 64})  # variable shift can be zero
        self.assertEqual(masks('d1e8 7500'), {})
        self.assertEqual(masks('7c00'), {'eflags': 0x880})
        self.assertEqual(masks('d900 d918'), {})
        self.assertEqual(masks('d900 dec1 d918'), {'x87_slots': 1})
        self.assertEqual(masks('d9c9 d918'), {'x87_slots': 3})
        self.assertEqual(masks('d818 dfe0'), {'x87_slots': 1, 'x87_status': 0xb8ff})
        self.assertEqual(masks('d938'), {'x87_control': 0xffff})

    def test_changed_lanes_account_for_exact_returns(self):
        # CALL, MOVSS [EAX],XMM0, JB, RET. One simultaneous address,
        # scalar and CF change is one return. ZF alone is not consumed.
        image = fixture('e806000000 f30f1100 7200 c3')
        key = [0x1000, 0x100b, 0]
        counts = dict(site=key[0], target=key[1], measured=7, unwound=1, gp_except_esp=5,
                      eax=4, ecx=1, xmm=4, xmm0_lo=2, xmm0_hi=2, eflags=3, same_except_esp=1)
        gps = [(1, 0, 1), (8, 0, 2), (16, 0, 1), (0, 0, 2), (1, 1, 1)]
        events = [(1, 1, 1, 0), (8, 2, 0, 0), (16, 4, 0, 0), (0, 0, 64, 0), (1, 1, 1, 1)]
        changed = dict(fields=REGISTER_FIELDS, rows=[[counts.get(k, 0) for k in REGISTER_FIELDS]],
                       byte_fields=BYTE_FIELDS, byte_rows=[[*key, *row] for row in gps],
                       lane_fields=LANE_FIELDS, lane_rows=[[*key, gp, xmm, flags, 0, 0, 0, other, 1]
                                                           for gp, xmm, flags, other in events])
        review = register_review(image, [[*key, 7, 0x1000, 'direct']], dict(register_changes=changed))
        totals = review['register_review']['lanes_by_return']
        self.assertEqual(totals, dict(unwound=1, returns=6, any_operand=3, no_overlap=3, gp=3, xmm=1, eflags=1))

    def test_register_byte_overlap_is_per_return(self):
        # CALL, TEST AL,AL, TEST AH,AH, PUSH EBX, RET. One AL+EBX
        # change still counts once. EAX's high word has no read here.
        image = fixture('e806000000 84c0 84e4 53 c3 c3')
        transfers = [[0x1000, 0x100b, 0, 7, 0x1000, 'direct']]
        counts = dict(site=0x1000, target=0x100b, measured=7, unwound=1,
                      gp_except_esp=6, same_except_esp=1, eax=5, ebx=2)
        values = [(0x1001, 0), (0x1000, 0), (0x02, 0), (0x0c, 0), (1, 1), (0, 0), (1, 0)]
        changed = dict(fields=REGISTER_FIELDS, rows=[[counts.get(k, 0) for k in REGISTER_FIELDS]],
                       byte_fields=BYTE_FIELDS, byte_rows=[[0x1000, 0x100b, 0, mask, unwind, 1]
                                                          for mask, unwind in values])
        review = register_review(image, transfers, dict(register_changes=changed))['register_review']
        self.assertEqual(review['blocks']['0x1005']['operand_masks'], [3, 0xf000])
        self.assertEqual(review['bytes_by_return'], dict(used_bytes_changed=3, pushed_bytes_changed=1,
                                                         no_matching_change=2, unwound=1))
        self.assertEqual(review['byte_rows'], [review['bytes_by_return']])
        changed['byte_rows'][0][3] = 1
        with self.assertRaises(ValueError):
            register_review(image, transfers, dict(register_changes=changed))

    def test_register_changes_match_observed_callers(self):
        # call 1008 / mov ecx,[eax] / ret / push ebx / ret
        image = fixture('e803000000 8b08 c3 53 c3')
        transfers = [[0x1000, 0x1008, 0, 8, 0x1000, 'direct'],
                     [0x1008, 0x1008, 0, 3, None, 'entry']]
        fields = ['site', 'target', 'tail', 'measured', 'eax']
        rows = [[*transfers[0][:4], 6], [*transfers[1][:4], 1]]
        def examine(records):
            return register_review(image, transfers, dict(register_changes=dict(fields=fields, rows=records)))
        review = examine(rows)['register_review']
        self.assertEqual(review['visits_by_input'], {'push_only': 11})
        self.assertEqual(review['visits_by_return'], {'possibly_consumed': 8, 'entry': 3})
        self.assertEqual(review['rows'][0], ['push_only', 0x1005, 'possibly_consumed', {'eax': 6}])
        self.assertEqual(review['rows'][1], ['push_only', None, 'entry', {}])
        for broken in (rows[1:], rows * 2, [rows[0], [*rows[1][:3], 2, 1]]):
            with self.assertRaises(ValueError):
                examine(broken)

class Coverage(unittest.TestCase):
    def setUp(self):
        self.image = fixture('8b442404 c3')
        self.targets = {0x1000: dict(original_block_reads=prefix(self.image, 0x1000)[0])}
        self.routes = Counter({(0x900 + i, 0x1000, 0): 2 for i in range(5)})
        self.transfers = [[*key, count, key[0], 'direct'] for key, count in self.routes.items()]
        self.frame = dict(
            stack_accesses=dict(fields=SCALAR_FIELDS, rows=[
                [0x900, 0x1000, 0, 2, 0, 0, 0, 0, 0, 0, 2, 2, 3],
                [0x901, 0x1000, 0, 2, 0, 1, 0, 0, 0, 1, 0, 0, 0],
                [0x902, 0x1000, 0, 2, 0, 0, 1, 0, 0, 0, 0, 0, 0],
                [0x903, 0x1000, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0],
                [0x904, 0x1000, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0]]),
            stack_operands=dict(fields=OPERAND_FIELDS, kinds=list(OPERAND_KINDS), rows=[
                [0x900, 0x1000, 0, 0x1000, 4, 4, 2, 3],
                [0x900, 0x1000, 0, 0x1004, 0, 4, 2, 2],
                [0x901, 0x1000, 0, 0x1004, 8, 64, 1, 1],
                [0x902, 0x1000, 0, 0x1004, 0, 4, 0, 1]]))

    def report(self):
        summary = dict(totals=Counter())
        observe_stack(self.frame, self.routes, summary)
        return stack_report(self.routes, summary)

    def join(self, report):
        return join_operands(self.image, self.targets, self.transfers, report)['operand_review']

    def test_per_route_coverage(self):
        review = self.join(self.report())
        self.assertEqual(review['classes'], ['entry_block_slot', 'ret_word', 'view', 'ret_word'])
        self.assertEqual(review['totals']['near_scalars'], {'entry_block_slot': 3})
        self.assertEqual(review['visits_by_route'], dict(near_reads_or_scalars=2,
                         near_views_only=2, return_region_only=2, no_sample=2, partial_coverage=2))

    def test_bad_operands(self):
        row = self.frame['stack_operands']['rows'][0]
        for slot, value in [(4, 68), (5, 0), (5, 5), (6, 3), (7, 2)]:
            with self.subTest(slot=slot, value=value), self.assertRaises(ValueError):
                old, row[slot] = row[slot], value
                try:
                    self.report()
                finally:
                    row[slot] = old

    def test_bad_join(self):
        for change in (
                lambda r: r['stack_accesses']['totals'].update(near_reads=1),
                lambda r: r['stack_accesses']['rows'].pop(),
                lambda r: r['stack_accesses']['rows'].append(r['stack_accesses']['rows'][0]),
                lambda r: r['stack_operands']['rows'].pop(),
                lambda r: r['stack_operands']['rows'][0].__setitem__(0, 0x800)):
            with self.assertRaises(ValueError):
                report = self.report()
                change(report)
                self.join(report)


if __name__ == '__main__':
    unittest.main()
