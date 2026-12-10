#!/usr/bin/env python3
"""Compare the native 13A7E0 coordinator, local callbacks and pool drain on x86.

Complete runs supply an explicit callback table as input and execute the real
registered leaves. The pinned table runs through the spatial, script,
first-person and presentation shutdown callbacks. Every incomplete path
stops at its actual child entry without supplying a result.
"""

import argparse
from collections import Counter
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from validate_native_campaign_bsp_requests_tu15 import (
    ACTIVE, BASE, NEW_DEFAULT, NEW_PIN, NONE, REGISTER_ORDER, ROOT, STACK, STOP, TARGET,
    OriginalAudioCpu, Xbe, _Code,
)
from validate_native_campaign_map_callbacks_tu15 import OWNERS as LATER_CALLBACKS, declarations as later_callback_inputs
from validate_native_campaign_map_geometry_retirement_tu15 import OWNER as GEOMETRY_CALLBACK, declarations as geometry_inputs
from validate_native_campaign_map_object_retirement_tu15 import (
    OWNER as OBJECT_CALLBACK, declarations as object_inputs, original_types,
)
from validate_native_campaign_map_rule_retirement_tu15 import (
    OWNER as RULE_CALLBACK, declarations as rule_inputs, original_rules,
)
from validate_native_campaign_map_user_retirement_tu15 import OWNER as USER_CALLBACK, declarations as user_inputs
from validate_native_campaign_map_session_retirement_tu15 import OWNER as SESSION_CALLBACK, declarations as session_inputs
from validate_native_campaign_map_sound_pool_reset_tu15 import declarations as audio_pool_inputs
from validate_native_campaign_map_dsp_effect_tu15 import (
    OUTPUT as DSP_OUTPUT, STAGING as DSP_STAGING, FS as DSP_FS,
    declarations as dsp_inputs, install_original_tls,
)
from native_campaign_full_map_fixture_tu15 import add_later_owner_inputs
from validate_native_campaign_map_active_audio_retirement_tu15 import declarations as active_audio_inputs

TABLE, LAST = 0x44aedc, 0x44b848
GAME_CELL = 0x4f3218
COUNT = (LAST - TABLE) // 0x24 + 1
TABLE_BYTES = (COUNT - 1) * 0x24 + 4
EMPTY = 0x31d400
LEAVES = {EMPTY, 0x11e570, 0x149110, 0x10e430, 0x1a5a10, 0x178b10, 0x203610, 0x13eaa0, 0x2282f0}
VIEW_RECORDS = BASE + 0x20000
VIEW_EFFECT_ROWS = BASE + 0x29000
PRESENTATION_RECORDS = 0x55c400
PRESENTATION_VTABLES = 0x465c14
PRESENTATION_VTABLE_BYTES = 0xe0
PRESENTATION_POOL = BASE + 0x18000
LIGHT_PARTITION = BASE + 0x17000
CLOCK_IMPORT, CLOCK_CELL = 0x41b774, 0x8000009c
DSP_BASE = BASE+0x48000
DSP_DELTA = DSP_BASE-BASE
AUDIO_RESET_KINDS = ('original-audio-inactive-source','original-audio-map-pool-reset','original-audio-dsp-complete',
                     'original-audio-full-unload','original-audio-active-manager','original-audio-busy-empty-clock',
                     'original-audio-live-sources','original-audio-timed-live-sources','original-audio-static-voices',
                     'original-audio-source-controllers','original-audio-source-cache','original-audio-shared-voices')
POOL_CELLS = (0x52d71c, 0x52d718, 0x52d714, 0x51df74, 0x4f720c, 0x4f7208,
              0x4fafbc, 0x4fafb8, 0x5021fc)
SPATIAL_POOLS = (0x52be7c, 0x52be80, 0x50eef8, 0x50eefc, 0x50eee0, 0x50eedc,
                 0x52d87c, 0x50eef4, 0x50eef0, 0x50eeec, 0x5020c8, 0x505e70, 0x510fa8)
STORES = {
    0x13a7e5: ('rsp', -4, 4), 0x13a7e6: ('rax', 0x1120, 1),
    0x13a7f8: ('rsp', -4, 4), 0x13a80b: ('rcx', 1, 1),
    0x11e570: (None, 0x505e90, 1), 0x14911e: ('rax', 0, 1),
    0x10e435: ('rax', 0x1d84, 1), 0x1a5a1e: ('rcx', 0x29, 1), 0x1a5a21: ('rdx', 0x29, 1),
    0x203615: ('rax', 0x29, 1),
    0x13eab2: ('rax', 4, 1), 0x13eab5: ('rax', 5, 1), 0x13eab8: ('rax', 0x22, 1),
    0x13eabe: ('rax', 5, 1), 0x13eac1: ('rax', 0x22, 1),
    0x14a46c: (None, 0x55c438, 1),
    0x14a4c9: (None, 0x55d32c, 4), 0x14a4d0: (None, 0x55d464, 4), 0x14a4d7: (None, 0x55d680, 4),
    0x14a4e0: (None, 0x55c42c, 1), 0x14a4e6: (None, 0x55d670, 4), 0x14a4ec: (None, 0x55d674, 4),
    0x14a4f2: (None, 0x55d67c, 4), 0x14a4f8: (None, 0x55d678, 4),
    0x23b6a9: ('rdi', 0, 4), 0x23b6ab: ('rsi', 0x64, 4),
    0x23b876: ('rdi', 8, 4), 0x23b886: ('rdi', 0xc, 4), 0x23b896: ('rdi', 0x30, 4),
    0x23b89a: ('rdi', 0x34, 4), 0x23be89: ('rsi', 0x3d, 1), 0x23c01f: ('rdx', 0x38, 4),
    0x23c01a: ('rdi', 0, 4), 0x23c2fa: ('rsi', 0x38, 4), 0x23c3a6: ('rdi', 0, 4),
    0x23c3a8: ('rsi', 0x3c, 4), 0x23c3ab: ('rsi', 0x1c0, 4),
    0x191229: ('rdx', 0x30, 4), 0x191236: ('rcx', 8, 4), 0x19123e: ('rdx', 0x34, 4),
    0x19124c: ('rcx', 0xc, 4), 0x191253: ('rdx', 0x38, 4),
    0x2297aa: ('rdi', 0, 4), 0x2297d0: ('rax', -8, 4), 0x2297d3: ('rax', -4, 4), 0x2297d6: ('rax', 0, 4),
    0x229804: ('rsp', 3, 1), 0x229831: ('rsp', 3, 1), 0x22985c: ('rsp', 3, 1), 0x229887: ('rsp', 3, 1),
    0x229816: (None, 0x4f2c24, 2), 0x22981c: (None, 0x4f2c26, 2),
    0x229841: (None, 0x4f2c28, 2), 0x229847: (None, 0x4f2c2a, 2),
    0x22986c: (None, 0x4f2c2c, 2), 0x229872: (None, 0x4f2c2e, 2),
    0x22988b: (None, 0x4f2c30, 2), 0x229891: (None, 0x4f2c32, 2),
    0x16b19c: ('rdx', 0, 4), 0x16b19f: ('rdx', 4, 4), 0x16b1a2: ('rdx', 8, 4),
    0x16b1ef: ('rsi', 0, 4),
    0x16ad55: ('rbp', -8, 4), 0x16ad76: ('rbp', -0xc, 4), 0x16ad79: ('rbp', -0x1c, 4),
    0x16ad7c: ('rbp', -1, 1), 0x16ad9c: ('rsi', 0, 4),
    0x16ae12: ('rsi', 0, 4), 0x16ae15: ('rbx', 0x304, 4), 0x16ae1c: ('rbx', 0, 4),
    0x16b22b: ('rsi', 4, 4), 0x16b310: ('rsi', 0xf0, 2), 0x17a5a3: ('rsp', 8, 4),
    0x17a5db: ('rsp', 0x18, 4), 0x17a659: ('rsp', 0x1c, 4), 0x17a65d: ('rsp', 0x14, 4),
    0x17a6a5: ('rsi', 0, 4), 0x17a6c6: ('rsp', 0x14, 4), 0x17a6d6: ('rbp', 0x58, 4),
    0x17a742: ('rsp', 0x10, 4),
    0x212abb: ('rcx', 0x2a, 2), 0x212abf: ('rcx', 0x44, 4), 0x212ac2: ('rcx', 0x29, 1),
    0x212ad5: ('rax', 0x29, 1), 0x212ad8: ('rcx', 0x29, 1),
    0x211561: ('rax', 0x29, 1), 0x211594: (None, 0x505e60, 1),
    0x16e8d1: ('rdi', 0, 4), 0x16e8d8: ('rdi', 0, 1), 0x16e8f8: ('rax', 0, 4),
    0x16e8fa: ('rsi', 0, 2), 0x16e904: ('rdx', 0x34, 4), 0x16e91c: ('rdx', 0x38, 4),
    0x16e92d: ('rdx', 0x3c, 4),
    0x178b1e: ('rcx', 0x29, 1), 0x178b27: ('rdx', 0x29, 1), 0x178b30: ('rcx', 0x29, 1),
    0x178b39: ('rdx', 0x29, 1), 0x178b42: ('rcx', 0x29, 1), 0x178b45: ('rdx', 0x29, 1),
    0x1cfdf0: ('rcx', 0x29, 1), 0x1cfdf9: ('rdx', 0x29, 1), 0x1cfe02: ('rax', 0x29, 1),
    0x1cfe0a: ('rcx', 0x29, 1), 0x1cfe13: ('rdx', 0x29, 1), 0x1cfe1c: ('rax', 0x29, 1),
    0x1cfe24: ('rcx', 0x29, 1), 0x1cfe2d: ('rdx', 0x29, 1), 0x1cfe36: ('rax', 0x29, 1),
    0x1cfe39: ('rcx', 0x29, 1), 0x1cfe3c: ('rdx', 0x29, 1), 0x1cfe49: ('rax', 0x29, 1),
    0x1cfe57: ('rcx', 1, 1),
    0x2976ef: ('rsp', 0x18, 4), 0x2976f7: ('rsp', 0xc, 4), 0x2976ff: ('rsp', 0x10, 1),
    0x297703: ('rsp', 0x12, 2), 0x297708: ('rsp', 0x14, 4),
    0x29772a: ('rcx', 8, 4), 0x29772d: ('rcx', 4, 4), 0x297730: ('rcx', 0xc, 4),
    0x297748: ('rdx', 0x29, 1), 0x297756: ('rax', 0x29, 1),
    0x29cb2b: ('rsp', 0x1c, 4), 0x29cb7b: ('rdi', 0x29, 1), 0x29cba4: ('rsp', 0x1c, 4),
    0x29cbfd: ('rcx', 0, 4),
    0xba5b5: ('rdi', 2, 1), 0xba5d9: ('rbp', 0xab, 1),
    0xba5e0: ('rbp', 0xa8, 2), 0xba5e9: ('rbp', 0xa4, 4),
    0xc5283: ('rsi', 2, 1), 0x1d311d: ('rsp', 0x10, 4),
    0x1d3165: ('rsi', 0, 4), 0x1d3176: ('rcx', 0, 4),
    0x18b74e: ('rsi', 0x29, 1), 0x18b752: ('rax', 0x20, 4), 0x18b759: ('rax', 0x24, 4),
    0x18b840: ('rax', 4, 1),
    0x2282f0: (None, 0x50ebf4, 1),
    0x128fe5: ('rsp', 7, 1), 0x128fee: ('rsp', 0xc, 1),
    0x128ffb: ('rax', 0x7d, 1), 0x128fff: ('rax', 0x7b, 1), 0x129003: ('rax', 0x7d, 1),
    0x129139: ('rcx', 0x80, 4), 0x129144: ('rcx', 0x1f8, 4), 0x12914a: ('rcx', 0x200, 4),
    0x129155: ('rcx', 0x84, 4), 0x12915d: ('rax', 0x20, 4), 0x129160: ('rax', 0x24, 4),
    0x1283ed: ('rax', 0x7a, 1), 0x128407: (None, 0x52d664, 4),
    0xbcf3d: ('rbp', 6, 2), 0xbcf4a: ('rbp', 8, 4), 0xbcf50: ('rbp', 6, 2),
    0xbcf5b: ('rbp', 6, 2),
}
STORES.update((0x16adaa+lane*8, ('rsi', 0x2098+lane*4, 4)) for lane in range(13))
STORES.update({
    0x17e73e: ('rcx', 0x29, 1), 0x17e741: ('rdx', 0x29, 1),
    0x157fcd: ('rdi', 0, 4), 0x157fd4: ('rax', 0, 1), 0x2b590: ('rax', 0x29, 1),
    0x1f2d5: (('rcx','rdi'), 0x34, 4), 0x1f301: (('rcx','rdi'), 0x34, 4),
    0x1f328: (('rcx','rdi'), 0x34, 4), 0x1f353: (('rcx','rdi'), 0x34, 4),
    0x1f2d9: ('rax', -0x10, 4), 0x1f305: ('rax', -8, 4),
    0x1f32c: ('rax', 0, 4), 0x1f357: ('rax', 8, 4), 0x226a5: (None, 0x4922a0, 4),
    0x1f4795: ('rax', 0x20, 1), 0x10fb65: ('rax', 0x300, 1), 0x21c130: (None, 0x56aff8, 4),
    0x14e13e: ('rax', 0x29, 1), 0x14e14c: ('rax', 0, 4), 0x14e152: ('rax', 8, 2), 0x14e158: ('rax', 0xa, 2),
    0x1d02a0: ('rax', -0xa, 4), 0x1d02a3: ('rax', -6, 4), 0x1d02a6: ('rax', 0, 2),
    0xc1069: ('rsp', 0x14, 4),
    0x1801d6: ('rax', 0x29, 1), 0x1804ef: ('rcx', 2, 1), 0x1804f2: ('rdi', 0x3804, 4),
    0x18050b: ('rcx', 2, 1), 0x18050e: ('rdi', 0x3808, 4), 0x43833: ('rsi', 0, 4),
    0x18071e: (('rsi','rdi'), 0x30, 4), 0x18073a: (('rsi','rdi'), 0x34, 4),
    0x180759: ('rsi', 0x3800, 4), 0x18077a: (('rsi',('rdi',4)), 0, 4),
    0x140347: (('rdx',('rax',8)), 0xc, 4), 0x140350: ('rdi', 0x3c, 4),
    0x14036c: (('rdx',('rax',8)), 0x10, 4), 0x14037e: ('rdi', 0x40, 4),
    0x118455: ('rax', 0x29, 1), 0x119155: ('rax', 0x29, 1), 0xc5ad5: ('rax', 0x29, 1),
    0xd6e34: ('rax', 0x29, 1), 0x10b5b5: ('rax', 0x29, 1), 0xb8b0b: ('rax', 0x29, 1),
    0xb8b18: ('rax', 0x29, 1), 0xb8b25: ('rax', 0x29, 1), 0xb8ba0: ('rdi', 0x29, 1),
    0xb8bae: ('rax', 0x29, 1), 0xb8bbb: ('rax', 0x29, 1), 0xb8bc8: ('rax', 0x29, 1),
    0xb8bd5: ('rax', 0x29, 1), 0xbe355: ('rsi', 2, 1), 0xbe365: ('rbx', 0x30, 4),
    0xbe372: ('rdi', 8, 4), 0xbe377: ('rbx', 0x34, 4), 0xbe384: ('rdi', 0xc, 4),
    0xbe38c: ('rbx', 0x38, 4), 0xbe390: ('rsi', 8, 4),
    0x15a650: ('rax', 0xc14, 4),
    0x1ef8b5: ('rsp', 0x14, 4), 0x1ef8fd: ('rsp', 0x1c, 4), 0x1efa55: ('rsp', 0x14, 4),
    0x1ef939: ('rdi', 0, 4), 0x1ef93b: ('rsp', 0x18, 4), 0x1ef9b6: ('rdi', 0, 4),
    0x6936a: ('rcx', 0x80, 4), 0x69374: ('rax', 0, 4),
    0x6937a: ('rdx', 0xc, 4), 0x69381: ('rdx', 4, 4),
    0x6a7d2: ('rsp', 0x10, 4), 0x6a7da: ('rsp', 0x14, 4), 0x6a8af: ('rsi', 4, 4),
    0x6a338: ('rbp', 0, 4), 0x6a33b: ('rbp', 4, 4), 0x6a33e: ('rbp', 8, 4), 0x19a80f: (None, 0x51dfa0, 1),
    0x221ac7: ('rcx', 2, 1),
    0x16e608: ('rsi', 0x38, 4), 0x16e60f: ('rsi', 0x3c, 4), 0x16e616: ('rsi', 0x34, 4),
    0x16e625: ('rdi', 0, 2), 0x16e648: ('rdi', 0, 4), 0x16e64f: ('rdi', 0, 1),
    0x16e669: (('rcx','rdx'), 0, 2), 0x16e68d: ('rdi', 0, 4), 0x16e694: ('rdi', 0, 1),
    0x32a538: ('rdi', 0, 1),
    0x128407: (None, 0x52d664, 4), 0x128420: ('rax', 0, 4), 0x128423: ('rax', 4, 4),
    0x1972a5: ('rax', 0x24, 2), 0x1972ab: ('rax', 0x22, 2),
    0x38849e: ('rcx', 0, 4), 0x38de73: ('rdi', 0, 4), 0x3886a6: ('rdi', 0, 4),
    0x223f3c: ('rsp', 0x1c, 4), 0x223f7f: ('rcx', 2, 1), 0x223f91: ('rbp', 8, 4),
    0x225caf: ('rsp', 4, 4),
    0x128309: ('rsp', 0xc, 4),
})
for base, sites in ((-8,(0x6bca5,0x6bca8,0x6bcab,0x6bcad)), (0x80,(0x6bcb8,0x6bcbe,0x6bcc4,0x6bcca)),
                    (0x108,(0x6bcd8,0x6bcde,0x6bce4,0x6bcea)), (0x190,(0x6bcf8,0x6bcfe,0x6bd04,0x6bd0a))):
    STORES.update((pc,('rax',base+displacement,4)) for pc,displacement in zip(sites,(0,4,8,0x20),strict=True))
for base, sites in ((-8,(0x6bd95,0x6bd98,0x6bd9b)), (0x88,(0x6bda5,0x6bdab,0x6bdb1)),
                    (0x118,(0x6bdbf,0x6bdc5,0x6bdcb)), (0x1a8,(0x6bdd9,0x6bddf,0x6bde5))):
    STORES.update((pc,('rax',base+displacement,4)) for pc,displacement in zip(sites,(0,4,8),strict=True))
STORES.update((pc, ('rdx', index*4, 4)) for index, pc in enumerate((0x14e164, 0x14e166, 0x14e169, 0x14e16c)))
STORES.update((pc, ('rax', index*4, 4)) for index, pc in enumerate((0x14e175, 0x14e177, 0x14e17a, 0x14e17d)))
STORES.update((pc, ('rsp', -4, 4)) for pc in (0x1cfdd8, 0x1cfe3f, 0x1cfe4c,
    0x2976e3, 0x2976e4, 0x2976ee, 0x29770c, 0x297737, 0x297738,
    0x29cb1d, 0x29cb1e, 0x29cb1f, 0x29cb20, 0x29cc03, 0x29cc04, 0xbcee6, 0xbcee7, 0xbceec, 0xbcef0,
    0x212aa0, 0x212aa1, 0x212ac5, 0x212b27, 0x212b28, 0x212b29, 0x212b2a, 0x212b3b, 0x212b7e,
    0x212b91, 0x212bc1, 0x212bfe, 0x21155b, 0x21155c, 0x21155d, 0x211560, 0x2115c4,
    0x16ea67, 0x16ea6f, 0x16ea73, 0x16e8a0, 0x16e8a1, 0x16e8a7, 0x16e8c4,
    0x168c90, 0x168c93, 0x168c94, 0x16b15d, 0x16b15e, 0x16b162, 0x16b17a, 0x16b182,
    0x16b189, 0x16b18d, 0x16b1ce, 0x16b1a8, 0x16b1a9, 0x16b1ad,
    0x14a45d, 0x14a45e, 0x14a45f, 0x14a465, 0x14a482, 0x14a492, 0x14a49d, 0x14a4aa,
    0x14a4b4, 0x14a4be, 0x23b698, 0x23b699, 0x23b69c, 0x23b6a1, 0x23b866, 0x23b867,
    0x23b871, 0x23b881, 0x23b891, 0x23be74, 0x23be7d, 0x23be84, 0x23c034, 0x23c037,
    0x23c00e, 0x23c00f, 0x23c014, 0x23c01e, 0x23c022, 0x23c1e6, 0x23c1e9, 0x23c1ee,
    0x23c2f4, 0x23c2f7, 0x23c397, 0x23c398, 0x23c39b, 0x23c39e,
    0x16ad45, 0x16ad50, 0x16ad51, 0x16ad75, 0x16ad87, 0x16ad89, 0x16ad8e, 0x16ad97,
    0x16b14e, 0x16b20b, 0x16b21c, 0x16b21e, 0x16b21f, 0x16b223, 0x16b2cb,
    0x17a573, 0x17a574, 0x17a57f, 0x17a5b3, 0x17a5b4, 0x17a6a0, 0x1a39be, 0x191228,
    0x229790, 0x22979f, 0x2297a0,
    0xba579, 0xba57a, 0xba58d, 0xba593, 0xbbd15, 0xba59e, 0xbbd56, 0xba5b9, 0xbabc0,
    0xba5d4, 0xba608, 0xba609, 0x10e4b0, 0x10e4ba, 0xba60e, 0xba610, 0xba614,
    0xbd980, 0xbd999, 0xba61b, 0xb1c90, 0xb1c98, 0xba622, 0x10fda8,
    0xba5a7, 0xba5a9, 0xba5ab, 0xba5ad, 0xba5af, 0xba5b0,
    0xc0f60, 0xc0f61, 0xc0f62, 0xc0f63, 0xc0fb0, 0xc0fff, 0xc5259, 0xc5273, 0xc5277, 0xc5278, 0xc527e,
    0x1d30f9, 0x1d3100, 0x1d3101, 0x1d3121, 0x1d3160,
    0x18b730, 0x18b742, 0x18b744, 0x18b7c0, 0x18b7c1, 0x18b7cc, 0x18b7f6, 0x18b7f7,
    0x18b815, 0x18b816, 0x18b822, 0x18b823, 0x18ffb0, 0x18ffbb, 0x18ffe5, 0x18ffe6, 0x18ffe7,
    0x1282cb, 0x1282d1, 0x1283d9, 0x1283db,
    0x128fd0, 0x128fd5, 0x12912e, 0x129166, 0x220bf0, 0x128402, 0x128411,
    0x19723b, 0x197242, 0x197244, 0x197249, 0x19724a, 0x19724c, 0x19724e, 0x19724f,
    0x157fc0, 0x226a0, 0x1f29d, 0x1f29e, 0x14e142, 0xc104a, 0xc104f, 0xc1051, 0xc1052, 0xc1053, 0xc1054,
    0x1801c0, 0x1801c2, 0x1801cc, 0x180480, 0x18048e, 0x180495, 0x18049b,
    0x13fd90, 0x13fd91, 0x13fd92, 0x13fd93, 0x13fdec, 0x140320, 0x14032b, 0x14032c,
    0x43810, 0x4382e, 0x1806a0, 0x1806a3, 0x1806ba, 0x1806d6, 0x1806f6, 0x1806ff, 0x180711,
    0xb8ae0, 0xb8ae1, 0xb8ae2, 0xd6e10, 0xd6e11, 0xd6e26, 0xb8afa, 0xb8b28, 0xb8b38,
    0xb8b60, 0xb8b61, 0xb8b7a, 0xbe330, 0xbe34d, 0xbe35d, 0xbe364, 0xbe39c, 0x16ea67, 0x16ea6f, 0x16ea73,
    0x15a648, 0x1eed90, 0x1eed92, 0x1ef880, 0x1ef892, 0x1ef893, 0x1ef899,
    0x6938d, 0x6938e, 0x6a210, 0x6a211, 0x6a216, 0x6a217, 0x6a7c3, 0x6a7c4, 0x6a7cd,
    0x6a7e2, 0x6a899, 0x6a2df, 0x6a2e6, 0x6bc90, 0x6bd80,
    0x220bfb, 0x220bff, 0x220c4b, 0x221a8d, 0x221a97, 0x221ab2, 0x221ad2,
    0x1283f3, 0x16e600, 0x16e601, 0x16e606, 0x16e607, 0x16e61d, 0x32a4e4, 0x32a4ed, 0x32a4ee,
    0x19725a, 0x19725c, 0x197261, 0x197262, 0x197264, 0x197266, 0x197267,
    0x197271, 0x197273, 0x197278, 0x197279, 0x19727b, 0x19727d, 0x19727e,
    0x197289, 0x19728b, 0x197290, 0x197291, 0x197293, 0x197295, 0x197296,
    0x3856ed, 0x3856f0, 0x3856f6, 0x3856fb, 0x385701, 0x385706, 0x38570d, 0x38570e,
    0x3843cd, 0x3843d0, 0x3843d1, 0x384401, 0x384402, 0x384405, 0x384408, 0x38440b, 0x38440e, 0x384411,
    0x38860f, 0x388612, 0x388616, 0x388617, 0x38861c, 0x38863d, 0x388641, 0x388642, 0x388643,
    0x388650, 0x388651, 0x38de62, 0x38de67,
    0x129012, 0x129013, 0x129022, 0x12911e, 0x223ee3, 0x223eea, 0x223eeb, 0x223eec,
    0x12904c, 0x12904d, 0x1290a5, 0x1290a9, 0x1290e9, 0x129e30, 0x129e31, 0x129e6b, 0x129e8a, 0x129eae,
    0x128334, 0x12834a, 0x128377, 0x1283b0, 0x1283d1, 0x128875, 0x12887c, 0x12d323, 0x12d324, 0x12d338,
    0x129e5b, 0x12d0ec, 0x12d0f0, 0x12d0f4, 0x129ecd, 0x129ef2, 0x2206a6, 0x1294a4,
    0x12d1b2, 0x224a76, 0x224a92,
    0x223f8c, 0x223f9c, 0x225ca8, 0x1282f9, 0x1282fa, 0x12830d))
STORES.update({0x12834f: ('rsi',0xb0,4),0x128355: ('rsi',0xae,2),0x12835e: ('rsi',0xb4,4),
               0x128368: ('rsi',0xb8,4),0x12836e: ('rsi',4,1),0x1283a8: ('rsp',0x10,4),0x1283b7: ('rsp',0x10,4)})
STORES.update({0x129e60: ('rsi',0xac,2),0x12d105: ('rdi',0,4),0x12d12e: ('rax',4,1),0x12d131: ('rdi',0x20,4),
               0x12d162: ('rax',4,1),0x12d165: ('rdi',0x1c,4),0x12d1b7: ('rdi',0xa,1),0x12d1ba: ('rdi',0xb,1),
               0x12d1bd: ('rdi',9,1),0x12d1c0: ('rdi',0xc,2),0x12d1c6: ('rdi',0xe,2),0x12d1cc: ('rdi',4,4)})
STORES.update({0x129ee9: ('rax',3,1),0x2206bb: ('rcx',2,1)})
STORES.update({0x1294ed: ('rax',4,1),0x1294f0: ('rcx',4,1)})
STORES.update({0x224a7a: ('rcx',0xa,2),0x224ab2: ('rsi',0,4)})
REPEATED_STORES = {0x16e8d1, 0x16e8d8, 0x23b6a9, 0x23c01a, 0x23c3a6, 0x2297aa, 0x157fcd,
                  0x1ef939, 0x1ef9b6, 0x16e648, 0x16e64f, 0x16e68d, 0x16e694, 0x38de73, 0x3886a6}


def presentation_records(kind, seed, memory):
    records = bytearray([0x80+seed]) * 0x1300
    def store(address, *values):
        struct.pack_into(f'<{len(values)}I', records, address-PRESENTATION_RECORDS, *values)
    def reset(address, vtable):
        store(address, vtable)
        for offset in (8, 0xc, 0x30):
            store(address+offset, 0)

    reset(0x55c454, 0x465c14)
    for row in range(5):
        queued = 0x55c4bc+0x40*row
        reset(queued, 0x465c40)
        store(queued+0x38, 0)
        records[queued+0x3d-PRESENTATION_RECORDS] = (row+seed)&1
        reset(0x55c5fc+0x38*row, 0x465ca0)
        reset(0x55c714+0x38*row, 0x465ca0)
    reset(0x55c82c, 0x465c74)
    reset(0x55c870, 0x465ccc)
    store(0x55c8a8, 0, 0)
    reset(0x55ca38, 0x465ca0)
    record = BASE+0x7e00
    if kind=='original-presentation-resource':
        store(0x55c454+(8, 0xc, 0x30, 0x30)[seed], record)
    elif kind=='original-presentation-extended':
        store(0x55c870+(0x38 if seed&1 else 0x3c), record)
    return bytes(records)


def script_pools(kind, seed, memory, values):
    populated = 'script' in kind
    active = populated and 'paused' not in kind
    values.update({0x505e5c: BASE+0x7800, 0x505e6c: BASE+0x7880, 0x505e58: BASE+0x7900,
                   0x5020b0: BASE+0x7980, 0x5020ac: BASE+0x7a00})

    def pool(cell, stride, rows, bitmap, placements, flags, record_kind):
        count = max(placements, default=-1) + 1
        header = values[cell] - BASE
        struct.pack_into('<I', memory, header+0x24, stride)
        struct.pack_into('<H', memory, header+0x2a, flags)
        struct.pack_into('<III', memory, header+0x34, count, count, len(placements))
        struct.pack_into('<II', memory, header+0x44, BASE+rows, BASE+bitmap)
        memory[rows:rows+stride*count] = bytes(stride*count)
        occupied = [0]*((count+31)//32)
        for index, selector in placements.items():
            occupied[index//32] |= 1<<(index%32)
            row = rows + index*stride
            struct.pack_into('<H', memory, row, 0xff00+index if index<100 else 0x0100+index)
            memory[row+record_kind] = selector
        for i, word in enumerate(occupied):
            struct.pack_into('<I', memory, bitmap+i*4, word)

    threads = {0: 2, 3: 1, 7: 2} if populated and 'empty-threads' not in kind else {}
    syntax = {0: 0, 1: 8, 33: 8, 34: 0} if populated else {}
    runtime = {0: 0, 0x41c: 0, 0x41d: 0, 0x420: 0} if populated else {}
    cleanup = 8 if seed%2 else 0
    pool(0x505e5c, 0x418, 0x8000, 0x7b00, threads, cleanup, 2)
    pool(0x505e6c, 20, 0xa400, 0x7b40, syntax, cleanup | (2 if seed&2 else 0), 6)
    pool(0x505e58, 7, 0xb000, 0x7c00, runtime, cleanup, 2)
    return bytes([active])


def view_effects(kind, seed, memory, values):
    effect_pool = values[0x4f720c]-BASE
    event_pool = values[0x4f7208]-BASE
    occupied = kind in ('original-active-view','original-active-view-first-clear','original-active-view-events')
    linked_events = kind=='original-active-view-events'
    values[0x4f0414] = BASE+0x7ec0
    struct.pack_into('<I', memory, 0x7ec0+0x28, BASE+0x7f20)
    struct.pack_into('<I', memory, 0x7f20+0x0c, 2 if linked_events else 0)
    struct.pack_into('<I', memory, effect_pool+0x24, 0x190)
    struct.pack_into('<I', memory, effect_pool+0x38, 35 if occupied or seed&1 else 0)
    struct.pack_into('<II', memory, effect_pool+0x44, VIEW_EFFECT_ROWS, BASE+0x7d00)
    struct.pack_into('<II', memory, 0x7d00, 0, 6 if occupied else 0x8000)
    rows = bytearray(35*0x190)
    for index, weapon in ((33,0xe6ab0011),(34,0xe6af0012)):
        p = index*0x190
        struct.pack_into('<H', rows, p, 0xc040+index)
        struct.pack_into('<I', rows, p+4, 0xdb120002)
        struct.pack_into('<I', rows, p+0x48, weapon)
        user = (seed+1)&3 if index==33 and kind=='original-active-view-first-clear' else seed
        struct.pack_into('<I', rows, p+0x58, user)
        struct.pack_into('<II', rows, p+0x7c, 0xd1910001 if linked_events and index==34 else NONE, NONE)

    struct.pack_into('<I', memory, event_pool+0x24, 0x3c)
    memory[event_pool+0x2a] = 8 if seed&1 else 0
    struct.pack_into('<III', memory, event_pool+0x34, 5, 5, 4)
    struct.pack_into('<II', memory, event_pool+0x44, BASE+0xd800, BASE+0x7d20)
    struct.pack_into('<I', memory, 0x7d20, 0x1e)
    for index, flags, following in ((1,0xffff,0xd1920002),(2,0x8002,0xd1930003),
                                    (3,0x0004,0xd1940004),(4,0x8000,NONE)):
        struct.pack_into('<HHI', memory, 0xd800+index*0x3c, 0xd190+index, flags, following)
    return bytes(rows)


def flock_light_partition(seed):
    body = bytearray(0x400)
    heads, ref_pool, entry_pool, refs, entries, ref_bits, entry_bits = (
        LIGHT_PARTITION+offset for offset in (0x10,0x40,0xc0,0x150,0x200,0x300,0x304))
    ref_size, entry_size = (13,21) if seed==3 else (12,24)
    ref_indices = (1,2) if seed==3 else (2,)
    entry_indices = (1,2,3) if seed==3 else (1,2)
    put = lambda address, value: struct.pack_into('<I',body,address-LIGHT_PARTITION,value)
    for pool,rows,size,bits,indices,salt in (
            (ref_pool,refs,ref_size,ref_bits,ref_indices,0x6284),
            (entry_pool,entries,entry_size,entry_bits,entry_indices,0x7488)):
        put(pool+0x24,size)
        body[pool-LIGHT_PARTITION+0x2a] = 8 if seed==3 else 0
        for offset,value in ((0x34,8),(0x38,max(indices)+1),(0x3c,len(indices)),(0x44,rows),(0x48,bits)):
            put(pool+offset,value)
        put(bits,sum(1<<index for index in indices))
        for index in indices:
            struct.pack_into('<H',body,rows-LIGHT_PARTITION+index*size,salt)
    light = 0x89120001
    put(refs+2*ref_size+4,0)
    put(refs+2*ref_size+8,0x62840001 if seed==3 else NONE)
    if seed==3:
        put(refs+ref_size+4,0xffff)
        put(refs+ref_size+8,NONE)
        put(heads-4,0x74880003)
        put(entries+3*entry_size+4,light)
        put(entries+3*entry_size+8,NONE)
    put(heads,0x74880002 if seed==0 else 0x74880001)
    put(entries+entry_size+4,light^1)
    put(entries+entry_size+8,0x74880002)
    put(entries+2*entry_size+4,light^2 if seed==2 else light)
    put(entries+2*entry_size+8,NONE)
    return {LIGHT_PARTITION:bytes(body),0x4ecbe0:struct.pack('<III',heads,entry_pool,ref_pool)}


def inputs(original_table, vtables, one, kind, seed, type_banks=None, rule_banks=None):
    gp = dict(zip(REGISTER_ORDER, (0x8abcdef0 + seed, 0x14fedc01, 0x26435789, 0x32108088,
        STACK, 0x54ffcafe, 0x68aba123, 0xa9875555), strict=True))
    if kind in ('later-registered-table','geometry-registered-table','objects-registered-table','rules-registered-table',
                'users-registered-table','session-registered-table'):
        if kind=='objects-registered-table':
            banks = object_inputs(original_table, type_banks, seed, stack=STACK)
        elif kind=='rules-registered-table':
            banks = rule_inputs(original_table, rule_banks, (0,1,5,8)[seed], stack=STACK)
        elif kind=='session-registered-table':
            banks = session_inputs(original_table, rule_banks, seed, stack=STACK)
        else:
            declare = {'later-registered-table': later_callback_inputs,
                       'geometry-registered-table': geometry_inputs, 'users-registered-table': user_inputs}[kind]
            banks = declare(original_table, seed, stack=STACK)
        banks.update({ACTIVE: b'\x00', TARGET: b'\xff\xff'})
        return banks, gp
    game = BASE + (1 if kind == 'descriptor-replaced' else 0)
    memory = bytearray([0x70 + seed]) * 0xe000
    time_base = BASE + 0x1200
    ui = BASE + 0x1600
    memory[time_base - BASE] = 0 if kind == 'timer-inactive' else 0x80 >> seed
    struct.pack_into('<I', memory, game-BASE+8, 1 if seed&1 else 3)
    stack = bytearray([0xf0 + seed]) * 0x1300
    struct.pack_into('<I', stack, 0x1000, STOP)
    values = {GAME_CELL: game, 0x51df54: 0 if kind == 'timer-null' else time_base, 0x51daf0: ui}
    values.update({0x51df50: BASE+0x1740, 0x4f6498: VIEW_RECORDS, 0x4ecc1c: BASE+0x1700})
    values[0x50ebf8] = BASE+0x1ce0
    selected = (0,1,0xa,0xf)[seed]
    for device in range(4):
        record = 0x55d770+device*0xc74
        values[record] = 0x12300000 | (0x10 if selected&(1<<device) else 0)
        values[record+0x114] = 0x34560004 | ((device+seed)&1)*2
    sound_pool, sound_rows, sound_bits = BASE+0x7600, BASE+0x6c00, BASE+0x7700
    sound_state = BASE+0x1900
    source_reset_fixture = kind in AUDIO_RESET_KINDS
    values.update({0x4f2c50: sound_state, 0x50ebe8: 0 if source_reset_fixture else sound_pool,
                   0x52d668: 0, 0x52d670: 0, 0x4f2c4c: 0,
                   0x52d664: 0x32478ba9+seed})
    clock_profiles = ((1,1,1,7), (0,1,1,0), (1,0,1,0), (1,1,0,0))
    clock_flags = (1,1,1,0) if kind=='original-audio-busy-clock' else clock_profiles[seed]
    if source_reset_fixture:
        clock_flags = (0,1,1,0x80 if seed&1 else 0)
        values.update({CLOCK_IMPORT: CLOCK_CELL, CLOCK_CELL: (0x02340000,0,0x81342567,0xffffffff)[seed]})
        values.update({0x51df90: BASE+0x1dc0, 0x52d674: BASE+0x9000})
        struct.pack_into('<I',memory,0x9000+0x2ab0,BASE+0x98a0)
    memory[sound_state-BASE+0x78:sound_state-BASE+0x7c] = bytes(clock_flags)
    sound_live = kind=='original-audio-occupied'
    values.update({0x4f9b5c: sound_pool if sound_live or seed else 0, 0x4f9b58: BASE+0x1820})
    struct.pack_into('<I',memory,sound_pool-BASE+0x24,24)
    memory[sound_pool-BASE+0x29] = int(sound_live or seed>=2)
    struct.pack_into('<II',memory,sound_pool-BASE+0x44,sound_rows,sound_bits)
    if sound_live:
        owner,other_generation = 0x340100d6,0x380100d6
        loops = (((34,owner,0x50),), ((34,owner,0x70),),
                 ((0,owner,0x50),(34,other_generation,0x62),(35,owner,0x24)),
                 ((1,owner,0x28),(34,owner,0xa3),(47,other_generation,0x81)))[seed]
        words = [0,0]
        for index,handle,flags in loops:
            words[index>>5] |= 1<<(index&31)
            row = sound_rows-BASE+index*24
            struct.pack_into('<H',memory,row,0xba50+index)
            memory[row+4]=flags
            struct.pack_into('<I',memory,row+0x0c,handle)
        struct.pack_into('<I',memory,sound_pool-BASE+0x38,loops[-1][0]+1)
        struct.pack_into('<II',memory,sound_bits-BASE,*words)
    else:
        struct.pack_into('<I',memory,sound_pool-BASE+0x38,35 if seed==3 else 0)
        struct.pack_into('<II',memory,sound_bits-BASE,0,0x8000)
    views = bytearray([0x38+seed]) * (0x20cc*4)
    for index in range(4):
        at = index*0x20cc
        occupied = kind.startswith('original-active-view') and index == seed
        struct.pack_into('<III', views, at, 0x39, 0xa6c00001 if occupied else NONE, 7)
        first_weapon = 0xe6ab0011 if occupied else NONE
        second_weapon = 0xe6af0012 if occupied else NONE
        if kind in ('original-active-view-unarmed','original-active-view-first-clear'):
            first_weapon = NONE
        if kind == 'original-active-view-unarmed':
            second_weapon = NONE
        struct.pack_into('<II', views, at+0xc, 0xb9, first_weapon)
        struct.pack_into('<II', views, at+0x101c, 0xba if seed&1 else 0xbb, second_weapon)
    values.update({address: BASE + 0x3400 + 0x80 * i for i, address in enumerate(POOL_CELLS)})
    values.update({address: BASE + 0x4100 + 0x80 * i for i, address in enumerate(SPATIAL_POOLS)})
    script_active = script_pools(kind, seed, memory, values)
    presentation = presentation_records(kind, seed, memory)
    effects = view_effects(kind, seed, memory, values)
    descriptor, objects, object_rows = BASE + 0x4000, BASE + 0x4800, BASE + 0x4900
    flock, flock_rows, bitmap = BASE + 0x6200, BASE + 0x6400, BASE + 0x6300
    values.update({0x5020a8: descriptor, 0x4ecbd0: objects, 0x52d88c: flock})
    memory[descriptor+1-BASE] = int(kind.startswith('original-active'))
    has_objects = kind=='original-active-objects' or kind.startswith('original-active-flock')
    placements = ((12,0), (12,1), (7,0), (12,0)) if has_objects else ()
    struct.pack_into('<I', memory, objects-BASE+0x38, len(placements))
    struct.pack_into('<I', memory, objects-BASE+0x44, object_rows)
    struct.pack_into('<I', memory, flock-BASE+0x24, 0x28)
    struct.pack_into('<I', memory, flock-BASE+0x38, 35 if has_objects else 0)
    struct.pack_into('<II', memory, flock-BASE+0x44, flock_rows, bitmap)
    struct.pack_into('<II', memory, bitmap-BASE, 1, 2)
    struct.pack_into('<H', memory, flock_rows-BASE, 0x0100)
    for row in (0, 33):
        struct.pack_into('<I', memory, flock_rows-BASE+row*0x28+4, NONE)
    if kind.startswith('original-active-flock'):
        object_index = 2 if kind.endswith('nongroup') else 1
        struct.pack_into('<I', memory, flock_rows-BASE+33*0x28+4, 0x23230000 | object_index)
        group = BASE + 0x5400 - 0x20
        struct.pack_into('<II', memory, group-BASE, 0x56200021, NONE)
        struct.pack_into('<I', memory, group-BASE+8, 0x24560002)
    recursive = kind=='original-active-flock-detach-recursive'
    for index, (obj_type, attachment) in enumerate(placements):
        body = BASE + 0x5000 + 0x400 * index
        partition_light = kind=='original-active-flock-light-partition'
        detach = (kind=='original-active-flock-detach' or partition_light or recursive) and index==1
        fallback = kind=='original-active-flock-attached' and index==1
        live_flags = 0x40 if detach or fallback else seed&1
        struct.pack_into('<III', memory, object_rows-BASE+index*12,
                         (obj_type<<24)|(live_flags<<16)|(index+1), 0, body)
        light = detach and (seed!=0 or partition_light)
        struct.pack_into('<II', memory, body-BASE, 0xdb120003, 0x10 if light else 0)
        child = 0x24560002 if fallback else 0x53100004 if recursive and index==1 else NONE
        struct.pack_into('<I', memory, body-BASE+0x10, child)
        struct.pack_into('<I', memory, body-BASE+0x14, NONE)
        struct.pack_into('<H', memory, body-BASE+0xac, 0xffff)
        memory[body-BASE+0xaf] = 0xff
        struct.pack_into('<H', memory, body-BASE+0xc0, 0)
        struct.pack_into('<I', memory, body-BASE+0xd4, NONE)
        struct.pack_into('<I', memory, body-BASE+0x134, attachment)
        struct.pack_into('<h', memory, body-BASE+0x13a, 0x220 if index==0 else -0x20)
        if light:
            light_tag = body-BASE+0x1e0
            struct.pack_into('<HH', memory, body-BASE+0x11c, 8, 0x1e0)
            struct.pack_into('<II', memory, light_tag, 0, 0x89120001)
            values[0x4ecbdc] = BASE+0x7300
            struct.pack_into('<I', memory, 0x7344, BASE+0x7000)
            memory[0x7112] = 0x0a if seed>1 or partition_light else 8
            struct.pack_into('<I', memory, 0x7120, 0x62840002 if partition_light else NONE)
    if recursive:
        struct.pack_into('<I', memory, objects-BASE+0x38, 7)
        for index, parent, sibling, child in ((4,0x23230001,0x53100005,0x53100006),
                                              (5,0x23230001,NONE,NONE), (6,0x53100004,NONE,NONE)):
            body = BASE+0x8000+(index-4)*0x400
            pending = index==4 and seed==0
            header = (7<<24)|(0x10<<16 if pending else 0)|0x5310
            struct.pack_into('<III', memory, object_rows-BASE+index*12, header, 0, body)
            struct.pack_into('<II', memory, body-BASE, 0xdb120003, 0)
            struct.pack_into('<III', memory, body-BASE+0xc, sibling, child, parent)
    struct.pack_into('<I', memory, values[0x4f0414]-BASE+0x38, BASE+0x7f50)
    memory[0x7f52] = 0
    if kind == 'descriptor-replaced':
        # The first 1A5A10 retained write clears the descriptor pointer's low
        # byte. The final map-retire store must reacquire the new descriptor.
        values[0x4fafbc] = GAME_CELL - 0x29
    table = bytearray(original_table)
    if not kind.startswith('original-'):
        for row in range(COUNT):
            struct.pack_into('<I', table, 0x24 * row, 0)
        if kind == 'empty':
            offsets = ()
        elif kind == 'script-table':
            offsets = ((30, 0x212aa0),)
        elif kind == 'view-table':
            offsets = ((32, 0x13eaa0), (31, 0x1410f0))
        elif kind == 'presentation-table':
            offsets = ((32, 0x14a45d),)
        elif kind == 'feedback-table':
            offsets = ((32, 0x229470),)
        elif kind == 'audio-table':
            offsets = ((32, 0x18b730),)
        elif kind == 'audio-leaf-table':
            offsets = ((32, 0x2282f0),)
        else:
            offsets = (
                (COUNT - 1, EMPTY), (63, 0x178b10), (48, 0x149110), (31, 0x10e430),
                (19, 0x1a5a10), (1, 0x11e570), (0, EMPTY),
            )
        for row, owner in offsets:
            struct.pack_into('<I', table, 0x24 * row, owner)
    banks = {BASE: bytes(memory), TABLE: bytes(table), STACK - 0x1000: bytes(stack), VIEW_RECORDS: bytes(views),
             VIEW_EFFECT_ROWS: effects,
             PRESENTATION_RECORDS: presentation, PRESENTATION_VTABLES: vtables, 0x46a0d0: one,
             0x4f2c24: bytes([0x90+seed])*16,
             ACTIVE: b'\x00', TARGET: b'\xff\xff', 0x505e90: bytes([5 + seed]), 0x505e60: script_active,
             0x50ebf4: bytes([7 + seed])}
    banks.update({address: struct.pack('<I', value) for address, value in values.items()})
    if kind=='original-active-flock-light-partition':
        banks.update(flock_light_partition(seed))
    return banks, gp


def fp_packet(cpu):
    result = ctypes.create_string_buffer(512)
    cpu.trace(14,0,ctypes.addressof(result))
    return result


def xmm(packet):
    return [struct.unpack_from('<4I',packet,160+row*16) for row in range(8)]


def original_pending_blocks(cpu, image, decode, banks, seed):
    # Prepare the real linked pool through 1910A0. Each seed frees a
    # different position. The middle case also queues a following block.
    pool = PRESENTATION_POOL
    pool_bytes = bytearray(0x2000)
    struct.pack_into('<III',pool_bytes,0x28,pool+0x200,0x1600,0x1600)
    pool_bytes[0x3c] = seed&1
    cpu.write(pool,bytes(pool_bytes))
    stack = pool+0x1f00
    payloads = []
    for index in range(1 if seed==0 else 3):
        slot = pool+0x100+index*4
        cpu.write(stack,struct.pack('<IIII',STOP,slot,0x24,0x72746d70))
        cpu.prepare(0x1910a0,stack,{'rax':0x61626c6b,'rcx':pool})
        current = cpu.registers()
        for _ in range(300):
            if current.rip == STOP:
                break
            instruction = decode.at(current.rip)
            assert cpu.read(current.rip,instruction.size)==image.read(current.rip,instruction.size)
            cpu.trace(9)
            current = cpu.wait_stop()
        assert current.rip==STOP and current.rax&255 and current.rsp==stack+16
        payload = struct.unpack('<I',cpu.read(slot,4))[0]
        assert pool+0x200 <= payload-0x10 < pool+0x1800
        payloads.append(payload)
    positions = ((0,), (0,), (1,2), (2,))[seed]
    queue = [payloads[index] for index in positions]
    for index,payload in enumerate(queue):
        next_record = queue[index+1] if index+1<len(queue) else 0
        cpu.write(payload,struct.pack('<I',next_record)+bytes([0x3b+seed+index])*0x20)
    record = 0x55c4bc+0x40*seed
    cpu.write(record+0x38,struct.pack('<I',queue[0]))
    cpu.write(record+0x3d,b'\0')
    cpu.write(0x52be2c,struct.pack('<I',pool))
    banks[pool] = cpu.read(pool,len(pool_bytes))
    banks[0x52be2c] = cpu.read(0x52be2c,4)
    banks[PRESENTATION_RECORDS] = cpu.read(PRESENTATION_RECORDS,len(banks[PRESENTATION_RECORDS]))
    return queue


def capture(cpu, image, decode, kind, seed, table, vtables, one, type_banks=None, rule_banks=None, dsp_decode=None):
    banks, gp = inputs(table, vtables, one, kind, seed, type_banks, rule_banks)
    busy_empty_clock = kind=='original-audio-busy-empty-clock'
    timed_sources = kind=='original-audio-timed-live-sources'
    static_voices = kind=='original-audio-static-voices'
    source_controllers = kind=='original-audio-source-controllers'
    source_cache = kind=='original-audio-source-cache'
    shared_voices = kind=='original-audio-shared-voices'
    live_sources = kind=='original-audio-live-sources' or timed_sources or static_voices or source_controllers or source_cache or shared_voices
    active_manager = kind=='original-audio-active-manager' or busy_empty_clock or live_sources
    full_unload = kind=='original-audio-full-unload' or busy_empty_clock or live_sources
    dsp_complete = kind=='original-audio-dsp-complete' or full_unload
    clocks, clock_index, retained_constants = (), 0, ()
    if kind=='original-audio-map-pool-reset' or (dsp_complete and not active_manager):
        banks = audio_pool_inputs(image,banks,seed)
    if timed_sources:
        from validate_native_campaign_map_timed_audio_retirement_tu15 import declarations, CLOCKS, FADE_CONSTANTS
        banks=declarations(image,banks,seed)
        clocks, retained_constants = CLOCKS[seed], FADE_CONSTANTS
    elif static_voices:
        from validate_native_campaign_map_static_voice_retirement_tu15 import declarations, CACHE_ROWS
        banks, remaining_references=declarations(cpu,image,decode,banks,seed)
    elif source_controllers:
        from validate_native_campaign_map_source_controllers_tu15 import declarations, CONTROLLER
        banks=declarations(cpu,image,decode,banks,seed)
    elif source_cache:
        from validate_native_campaign_map_source_cache_tu15 import declarations
        from validate_native_campaign_map_static_voice_retirement_tu15 import CACHE_ROWS
        banks, remaining_references=declarations(cpu,image,decode,banks,seed)
    elif shared_voices:
        from validate_native_campaign_map_shared_voice_retirement_tu15 import declarations, SHARED_POOL, POOL_BYTES
        banks=declarations(cpu,image,decode,banks,seed)
    elif active_manager:
        banks = active_audio_inputs(image,banks,seed,busy_clock=busy_empty_clock,occupied_sources=live_sources)
    if dsp_complete:
        banks.update(dsp_inputs(image,seed,DSP_BASE))
        if full_unload:
            banks=add_later_owner_inputs(banks,type_banks,rule_banks,seed)
            assert banks[TABLE]==table
        else:
            prefix = bytearray(banks[TABLE])
            for offset in range(0,0x44b4e8-TABLE,0x24):struct.pack_into('<I',prefix,offset,0)
            banks[TABLE]=bytes(prefix)
    for address, raw in banks.items():
        if address==0x390bec:assert cpu.read(address,len(raw))==raw==bytes(4)
        elif address in retained_constants:assert cpu.read(address,len(raw))==raw
        else:cpu.write(address, raw)
    pending = original_pending_blocks(cpu, image, decode, banks, seed) if kind=='original-presentation-pending' else []
    tls = install_original_tls(cpu,DSP_FS+DSP_DELTA) if dsp_complete else {}
    cpu.prepare(0x13a7e0, STACK, {**gp,**tls})
    initial_fp = fp_packet(cpu)
    for lane in range(32):
        struct.pack_into('<I',initial_fp,160+lane*4,0x3f300000+seed*32+lane)
    cpu.trace(15,0,ctypes.addressof(initial_fp))
    current = cpu.registers()
    writes, calls, count = [], [], 0
    boundary = boundary_site = 0
    flock_deletions = 0
    flock_detachments = 0
    flock_recursive_calls = 0
    loop_owner_results = []
    while current.rip != STOP:
        pc = current.rip
        instruction = (dsp_decode if dsp_complete and pc>=0x383000 else decode).at(pc)
        assert cpu.read(pc, instruction.size) == image.read(pc, instruction.size)
        if clocks and pc==0x33b595:
            cpu.write(CLOCK_CELL,struct.pack('<I',clocks[clock_index]))
            clock_index+=1
        count += 1
        assert count < 25000
        has_store = pc in STORES and (pc not in REPEATED_STORES or current.rcx)
        if has_store:
            register, offset, width = STORES[pc]
            registers = (register,) if isinstance(register,str) else register or ()
            scaled = (part if isinstance(part,tuple) else (part,1) for part in registers)
            address = (offset + sum(getattr(current,name)*scale for name,scale in scaled)) & NONE
            old = cpu.read(address, width)
        cpu.trace(9)
        current = cpu.wait_stop()
        if has_store:
            writes.append([pc, address, old.hex(), cpu.read(address, width).hex()])
        if pc == 0x13a7f8:
            calls.append([[getattr(current, name) & NONE for name in REGISTER_ORDER], current.eflags & 0x8c5])
            if current.rip==0x1282c0 and kind=='original-audio-busy-clock':
                boundary, boundary_site = current.rip, pc
                break
            assert current.rip in LEAVES|set(LATER_CALLBACKS)|{GEOMETRY_CALLBACK, OBJECT_CALLBACK, RULE_CALLBACK,
                USER_CALLBACK, SESSION_CALLBACK,
                0x1cfdd0, 0x212aa0, 0x1410f0, 0x14a45d, 0x229470, 0x18b730, 0x1282c0}, (kind, hex(current.rip))
        if pc == 0x1283db and kind not in AUDIO_RESET_KINDS:
            boundary, boundary_site = current.rip, pc
            assert boundary == 0x128fd0
            break
        if pc==0x19724f and not dsp_complete:
            boundary, boundary_site = current.rip, pc
            assert kind in AUDIO_RESET_KINDS and boundary==0x3856ed
            break
        if pc == 0xba62a:
            assert current.rip==0x29cc09
            flock_deletions += 1
        if pc == 0xba5b0:
            assert current.rip==0xc0f60
            flock_detachments += 1
        if pc == 0xc1054:
            assert current.rip==0xc0f60
            flock_recursive_calls += 1
        if pc == 0x29cc04 and kind=='original-active-flock-attached':
            boundary, boundary_site = current.rip, pc
            assert boundary == 0xba570
            break
        if pc == 0x19007a:
            assert kind=='original-audio-occupied' and current.rip in (0x18b81b,0x18b828)
            loop_owner_results.append(current.rax & NONE)
        if pc in (0x23b871, 0x23b881, 0x23b891, 0x23c2f7, 0x23c39b):
            boundary, boundary_site = current.rip, pc
            expected_owner = {'original-presentation-resource': 0x14ac85, 'original-presentation-extended': 0x23bbcf}
            assert boundary == expected_owner[kind]
            break
    if full_unload:
        original_owners=sum(bool(struct.unpack_from('<I',table,offset)[0]) for offset in range(0,len(table),0x24))
        assert not boundary and len(calls)==original_owners==54
    elif dsp_complete:
        assert not boundary and len(calls)==(LAST-0x44b4e8)//0x24+1
    elif kind.startswith('original-'):
        if kind=='original-active-flock-attached':
            row = 58
        else:
            row = 50 if kind in ('original-presentation-resource','original-presentation-extended') else 44
        assert boundary and len(calls) == COUNT - row, (kind, len(calls))
    else:
        call_counts = {'empty': 0, 'script-table': 1, 'view-table': 2, 'presentation-table': 1,
                       'feedback-table': 1, 'audio-table': 1, 'audio-leaf-table': 1,
                       'later-registered-table': len(LATER_CALLBACKS), 'geometry-registered-table': 1,
                       'objects-registered-table': 1, 'rules-registered-table': 1, 'users-registered-table': 1,
                       'session-registered-table': 1}
        assert not boundary and len(calls) == call_counts.get(kind, 7), (kind, len(calls))
    if pending:
        assert sum(pc==0x191229 for pc,*_ in writes)==len(pending)
        initial_supply = struct.unpack_from('<I',banks[PRESENTATION_POOL],0x30)[0]
        assert struct.unpack('<I',cpu.read(PRESENTATION_POOL+0x30,4))[0]==initial_supply+len(pending)*0x40
    assert flock_deletions=={'original-active-flock':2,'original-active-flock-nongroup':1,
                             'original-active-flock-detach':2,'original-active-flock-light-partition':2,
                             'original-active-flock-detach-recursive':2}.get(kind,0)
    assert flock_detachments==int(kind in ('original-active-flock-detach','original-active-flock-light-partition',
                                          'original-active-flock-detach-recursive'))
    assert flock_recursive_calls == ((1 if seed==0 else 2) if kind=='original-active-flock-detach-recursive' else 0)
    light_datum_releases = sum(pc==0x16e8f8 for pc,*_ in writes) if kind=='original-active-flock-light-partition' else 0
    if kind=='original-active-flock-light-partition':
        assert light_datum_releases==(2,2,1,4)[seed]
    loop_link_clears = sum(pc==0x18b840 for pc,*_ in writes)
    if kind=='original-audio-occupied':
        make_loop = lambda index: ((0xba50+index)<<16)|index
        at_one,at_34,at_35 = (make_loop(index) for index in (1,34,35))
        assert loop_owner_results == ([NONE],[at_34,at_34],[at_35,at_34,at_34,at_35,at_35],
                                      [at_one,at_one,at_34,at_34,NONE])[seed]
        assert loop_link_clears==(0,1,2,2)[seed]
        assert sum(pc==0x18b74e for pc,*_ in writes)==1
    after = {address: bytearray(raw) for address, raw in banks.items()}
    for _, address, old, new in writes:
        new = bytes.fromhex(new)
        base = next(p for p, data in after.items() if p <= address and address+len(new) <= p+len(data))
        pos = address - base
        assert after[base][pos:pos+len(new)].hex() == old
        after[base][pos:pos+len(new)] = new
    assert clock_index==len(clocks)
    if clocks:after[CLOCK_CELL]=struct.pack('<I',clocks[-1])
    cases = []
    for address, original in banks.items():
        actual = cpu.read(address, len(original))
        assert actual == after[address], (kind, hex(address), 'unobserved original store')
        cases.append(dict(address=address, before=original.hex(), after=actual.hex()))
    geometry_datum_frees = sum(pc==0x16e8f8 for pc,*_ in writes) if kind=='geometry-registered-table' else 0
    if kind=='geometry-registered-table':assert geometry_datum_frees==(0,2,4,5)[seed]
    object_datum_frees = sum(pc==0x16e8f8 for pc,*_ in writes) if kind=='objects-registered-table' else 0
    if kind=='objects-registered-table':assert object_datum_frees==(0,0,2,3)[seed]
    rule_publication_clears = sum(pc==0x15a650 for pc,*_ in writes)
    if kind=='rules-registered-table':assert rule_publication_clears==int(seed in (1,3))
    user_snapshot_words = sum(pc in (0x1ef939,0x1ef9b6) for pc,*_ in writes)
    if kind=='users-registered-table':assert user_snapshot_words==(0,0,120,240)[seed]
    session_channel_steps = sum(pc==0x6a8af for pc,*_ in writes)
    if kind=='session-registered-table':assert session_channel_steps==(0,15,15,15)[seed]
    audio_pool_resets, audio_pool_salts = (sum(pc==site for pc,*_ in writes) for site in (0x16e600,0x16e669))
    if kind=='original-audio-map-pool-reset':
        assert audio_pool_resets==(1,1,2,2)[seed] and audio_pool_salts==(128,64,192,192)[seed]
        assert sum(pc==0x16e8f8 for pc,*_ in writes)==(3,0,5,5)[seed]
    dsp_effect_words = sum(pc==0x3886a6 for pc,*_ in writes)
    active_audio_event_frees = sum(pc==0x223f9c for pc,*_ in writes)
    active_audio_controller_frees = sum(pc==0x223f8c for pc,*_ in writes)
    if active_manager:
        assert active_audio_event_frees==(0,3,3,3)[seed] and active_audio_controller_frees==(0,0,2,2)[seed]
    audio_source_releases = sum(pc==0x1290a9 for pc,*_ in writes)
    assert audio_source_releases==((0,1,3,3)[seed] if live_sources else 0)
    audio_clock_reads = sum(pc==0x128309 for pc,*_ in writes)
    assert audio_clock_reads==int(busy_empty_clock or timed_sources)
    audio_timed_polls = sum(pc==0x1283d1 for pc,*_ in writes)
    assert audio_timed_polls==(2 if timed_sources and seed==2 else 0)
    audio_static_voice_releases = sum(pc==0x129e5b for pc,*_ in writes)
    audio_static_cache_updates = sum(pc in (0x12d12e,0x12d162) for pc,*_ in writes)
    if static_voices or source_cache:
        assert audio_static_voice_releases==(0,1,3,3)[seed] and audio_static_cache_updates==(0,0,6,4)[seed]
        assert [cpu.read(CACHE_ROWS+index*16+4,1)[0] for index in range(3)]==remaining_references
    audio_resource_decrements = sum(pc==0x1294ed for pc,*_ in writes)
    audio_resource_flag_clears = sum(pc==0x1294f0 for pc,*_ in writes)
    expected_resource_decrements = (0,1,3,3)[seed] if source_cache else 3 if shared_voices and seed==3 else 0
    assert audio_resource_decrements==audio_resource_flag_clears==expected_resource_decrements
    audio_shared_voice_refs = sum(pc==0x224a7a for pc,*_ in writes)
    audio_shared_voice_clears = sum(pc==0x224ab2 for pc,*_ in writes)
    audio_shared_voice_frees = sum(pc==0x16e8fa and SHARED_POOL<=address<SHARED_POOL+POOL_BYTES
                                  for pc,address,*_ in writes) if shared_voices else 0
    if shared_voices:
        assert audio_shared_voice_refs==(0,1,3,3)[seed] and audio_shared_voice_clears==(0,0,1,3)[seed]
        assert audio_shared_voice_frees==(0,1,1,3)[seed]
    audio_source_controller_refs = sum(pc==0x2206bb for pc,*_ in writes)
    audio_source_controller_sides = sum(pc==0x129ee9 for pc,*_ in writes)
    audio_source_controller_frees = sum(pc==0x16e8fa and address==CONTROLLER for pc,address,*_ in writes) if source_controllers else 0
    if source_controllers:
        assert audio_source_controller_refs==(0,1,3,3)[seed] and audio_source_controller_sides==(0,1,3,0)[seed]
        assert audio_source_controller_frees==int(seed>0)
        assert audio_static_voice_releases==(3 if seed==3 else 0) and audio_static_cache_updates==(4 if seed==3 else 0)
    final_fp=fp_packet(cpu)
    if dsp_complete:
        assert dsp_effect_words==(8,4,0,8)[seed] and sum(pc==0x3856ed for pc,*_ in writes)==4
        assert sum(pc==0x128423 for pc,*_ in writes)==1
    return dict(name=f'{kind}-{seed}', phase='map-retirement', banks=cases, pending=None, stack=STACK,
        mxcsr=0x1f80, expected_writes=writes, callback_boundary=boundary, callback_boundary_site=boundary_site,
        callback_frames=calls,
        initial_registers=[gp[name] for name in REGISTER_ORDER],
        final_registers=[getattr(current, name) & NONE for name in REGISTER_ORDER],
        final_flags=current.eflags, defined_flags=0x8d5 if boundary_site in (0,0x29cc04) else 0x8c5,
        fs_base=tls.get('fs_base',0), dsp_effect_words=dsp_effect_words,
        full_original_table=full_unload,
        initial_xmm=xmm(initial_fp), final_xmm=xmm(final_fp), clocks=clocks,
        final_mxcsr=struct.unpack_from('<I',final_fp,24)[0] if clocks else None,
        final_x87_status=struct.unpack_from('<H',final_fp,2)[0] if clocks else None,
        original_instructions=count, original_allocated_releases=len(pending), flock_deletions=flock_deletions,
        flock_detachments=flock_detachments, light_datum_releases=light_datum_releases,
        flock_recursive_calls=flock_recursive_calls, geometry_datum_frees=geometry_datum_frees,
        object_datum_frees=object_datum_frees, rule_publication_clears=rule_publication_clears,
        user_snapshot_words=user_snapshot_words, session_channel_steps=session_channel_steps,
        audio_pool_resets=audio_pool_resets, audio_pool_salts=audio_pool_salts,
        active_audio_event_frees=active_audio_event_frees, active_audio_controller_frees=active_audio_controller_frees,
        audio_clock_reads=audio_clock_reads, audio_source_releases=audio_source_releases, audio_timed_polls=audio_timed_polls,
        audio_static_voice_releases=audio_static_voice_releases, audio_static_cache_updates=audio_static_cache_updates,
        audio_source_controller_refs=audio_source_controller_refs, audio_source_controller_sides=audio_source_controller_sides,
        audio_source_controller_frees=audio_source_controller_frees,
        audio_resource_decrements=audio_resource_decrements, audio_resource_flag_clears=audio_resource_flag_clears,
        audio_shared_voice_refs=audio_shared_voice_refs, audio_shared_voice_clears=audio_shared_voice_clears,
        audio_shared_voice_frees=audio_shared_voice_frees,
        loop_owner_lookups=len(loop_owner_results), loop_link_clears=loop_link_clears)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN and image.read(EMPTY, 1) == b'\xc3'
    assert struct.unpack('<I',image.read(CLOCK_IMPORT,4))[0]==CLOCK_CELL
    table = image.read(TABLE, TABLE_BYTES)
    vtables = image.read(PRESENTATION_VTABLES, PRESENTATION_VTABLE_BYTES)
    one = image.read(0x46a0d0,4)
    decode = _Code(image, '.text')
    kinds = ('empty', 'all-leaves', 'timer-null', 'timer-inactive', 'descriptor-replaced',
        'original-inactive', 'original-active-empty', 'original-active-objects',
        'original-active-flock', 'original-active-flock-nongroup', 'original-active-flock-attached',
        'original-active-flock-detach', 'original-active-flock-light-partition', 'original-active-flock-detach-recursive',
        'script-table', 'view-table',
        'original-active-scripts', 'original-paused-script-records', 'original-active-script-empty-threads',
        'original-active-view', 'presentation-table', 'original-presentation-resource',
        'original-presentation-pending', 'original-presentation-extended',
        'original-active-view-unarmed', 'original-active-view-empty-effects', 'original-active-view-first-clear',
        'original-active-view-events', 'feedback-table', 'audio-table', 'audio-leaf-table',
        'original-audio-occupied', 'original-audio-busy-clock', 'original-audio-inactive-source', 'original-audio-map-pool-reset',
        'original-audio-dsp-complete', 'original-audio-full-unload', 'original-audio-active-manager',
        'original-audio-busy-empty-clock', 'original-audio-live-sources', 'original-audio-timed-live-sources',
        'original-audio-static-voices', 'original-audio-source-controllers', 'original-audio-source-cache',
        'original-audio-shared-voices',
        'later-registered-table', 'geometry-registered-table', 'objects-registered-table', 'rules-registered-table',
        'users-registered-table', 'session-registered-table')
    with OriginalAudioCpu(image, scratch/'map-retirement.elf', 0x27f, 0x1f80,
                          read_only_declared_regions=((CLOCK_CELL&~0xfff,0x1000),),
                          extra_declared_regions=((DSP_OUTPUT,0x1000),(DSP_STAGING+DSP_DELTA,0x1000)),
                          source_bank_bytes=0x80000) as cpu:
        cpu.trace(6, cpu.debug_offset+7*8, 0)
        type_banks, type_callbacks = original_types(cpu, image, decode)
        rule_banks, rule_instances = original_rules(cpu, image, decode)
        dsp_decode = _Code(image,'DSOUND')
        profiles = [capture(cpu, image, decode, kind, seed, table, vtables, one, type_banks, rule_banks,dsp_decode)
                    for kind in kinds for seed in range(4)]
    fixtures = scratch/'fixtures.json'
    fixtures.write_text(json.dumps(profiles, separators=(',', ':')))
    canonical = 'src/campaign/source_campaign_activation_tu15_generated.cpp'
    derived = scratch/'source_campaign_activation_tu15.cpp'
    specializer = 'tools/specialize_native_operands.py'
    units = ['tests/native_campaign_bsp_requests_tu15_tests.cpp',
        'src/campaign/native_campaign_bsp_player_reset_tu15.cpp',
        'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
        'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp',
        'src/physics/native_tu15_object_deletion.cpp','src/physics/native_tu15_object_detachment.cpp']
    names = (*units, canonical, specializer, 'src/campaign/native_campaign_map_retirement_tu15.hpp',
        'src/campaign/native_campaign_map_callbacks_tu15.hpp', 'tools/validate_native_campaign_map_callbacks_tu15.py',
        'src/campaign/native_campaign_map_geometry_retirement_tu15.hpp', 'tools/validate_native_campaign_map_geometry_retirement_tu15.py',
        'src/physics/runtime/native_tu15_page_retire_abi.hpp', 'include/halo2/native_tu15_page_retire_kernel.hpp',
        'src/campaign/native_campaign_map_object_retirement_tu15.hpp', 'tools/validate_native_campaign_map_object_retirement_tu15.py',
        'src/campaign/native_campaign_map_rule_retirement_tu15.hpp', 'tools/validate_native_campaign_map_rule_retirement_tu15.py',
        'src/campaign/native_campaign_map_user_retirement_tu15.hpp', 'tools/validate_native_campaign_map_user_retirement_tu15.py',
        'src/campaign/native_campaign_map_session_retirement_tu15.hpp', 'tools/validate_native_campaign_map_session_retirement_tu15.py',
        'src/campaign/native_campaign_spatial_retirement_tu15.hpp', 'src/campaign/native_campaign_flock_retirement_tu15.hpp',
        'src/campaign/native_campaign_flock_object_delete_tu15.hpp', 'include/halo2/native_tu15_object_deletion.hpp',
        'src/campaign/native_campaign_flock_object_detach_tu15.hpp', 'include/halo2/native_tu15_object_detachment.hpp',
        'src/campaign/native_campaign_flock_light_spatial_tu15.hpp',
        'src/physics/runtime/native_tu15_partition_removal.hpp',
        'src/physics/runtime/native_tu15_partition_removal_systems.hpp',
        'src/campaign/native_campaign_script_retirement_tu15.hpp', 'src/campaign/native_campaign_view_retirement_tu15.hpp',
        'src/campaign/native_campaign_presentation_retirement_tu15.hpp',
        'src/campaign/native_campaign_extended_resource_retirement_tu15.hpp',
        'src/campaign/native_campaign_published_resource_retirement_tu15.hpp',
        'src/campaign/native_campaign_first_person_reset_tu15.hpp',
        'src/runtime/native_tu15_memory_pool_release.hpp',
        'src/campaign/native_campaign_feedback_retirement_tu15.hpp',
        'src/campaign/native_campaign_loop_sound_retirement_tu15.hpp',
        'src/audio/native_tu15_linked_loop_owner.hpp',
        'src/audio/native_tu15_sound_kernels_object_loop_sources.cpp',
        'src/campaign/native_campaign_source_audio_retirement_tu15.hpp',
        'src/campaign/native_campaign_source_audio_reset_tu15.hpp',
        'src/campaign/native_campaign_map_sound_pool_reset_tu15.hpp',
        'src/campaign/native_campaign_map_active_audio_retirement_tu15.hpp',
        'src/campaign/native_campaign_map_live_source_retirement_tu15.hpp',
        'src/campaign/native_campaign_map_clock_retirement_tu15.hpp',
        'src/campaign/native_campaign_map_timed_audio_retirement_tu15.hpp',
        'src/campaign/native_campaign_map_static_voice_retirement_tu15.hpp',
        'src/audio/native_tu15_sound_source_stop.hpp','src/audio/native_tu15_sound_eligibility.hpp',
        'src/audio/native_tu15_sound_kernel.hpp',
        'src/audio/native_tu15_sound_binding_cache.hpp', 'src/audio/native_tu15_sound_kernels_resources.cpp',
        'include/halo2/native_campaign_audio_retirement.hpp',
        'src/campaign/native_campaign_map_dsp_effect_tu15.hpp', 'tools/validate_native_campaign_map_dsp_effect_tu15.py',
        'src/physics/runtime/native_tu15_live_support_leaves.hpp', 'src/physics/runtime/native_tu15_live_support_systems.hpp',
        'tools/validate_native_campaign_map_sound_pool_reset_tu15.py',
        'tools/validate_native_campaign_map_active_audio_retirement_tu15.py',
        'tools/validate_native_campaign_map_timed_audio_retirement_tu15.py',
        'tools/validate_native_campaign_map_static_voice_retirement_tu15.py',
        'tools/validate_native_campaign_map_source_controllers_tu15.py',
        'tools/validate_native_campaign_map_source_cache_tu15.py',
        'tools/validate_native_campaign_map_shared_voice_retirement_tu15.py',
        'src/gameplay/weapons/native_tu15_effect_slot_scan.hpp',
        'src/physics/runtime/native_tu15_datum_delete_abi.hpp', 'include/halo2/native_tu15_datum_delete_kernel.hpp',
        'src/physics/runtime/native_tu15_object_scan.hpp', 'include/halo2/native_tu15_object_scan_kernel.hpp',
        'tools/native_campaign_full_map_fixture_tu15.py','tools/validate_native_campaign_map_retirement_tu15.py')
    def pins():
        return {name: hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    source = pins()
    subprocess.run([sys.executable, '-B', specializer, '--source', canonical, '--output', str(derived)],
        cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    receipt = json.loads(derived.with_suffix('.operands.json').read_text())
    assert 'Native map-retirement' in receipt['native_partial_frame_owners']['13a7e0']
    results = {}
    for compiler in ('g++', 'clang++'):
        output = scratch/compiler
        subprocess.run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Iinclude', '-Isrc',
            '-DHALO2_TEST_LINK_MAP_RETIREMENT', *units, str(derived), '-o', str(output)], cwd=ROOT, check=True)
        results[compiler] = subprocess.check_output([str(output), str(fixtures)], text=True).strip()
        print(compiler, results[compiler], flush=True)
    assert pins() == source
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(dict(passed=True, original_sha256=NEW_PIN,
        original_table_sha256=hashlib.sha256(table).hexdigest(), original_vtables_sha256=hashlib.sha256(vtables).hexdigest(),
        original_instructions_patched=False,
        profiles=len(profiles), complete_returns=sum(not row['callback_boundary'] for row in profiles),
        original_table_boundaries=sum(bool(row['callback_boundary']) for row in profiles),
        complete_original_table_returns=sum(row['full_original_table'] for row in profiles),
        complete_original_table_callback_frames=sum(len(row['callback_frames']) for row in profiles if row['full_original_table']),
        complete_original_table_ordered_stores=sum(len(row['expected_writes']) for row in profiles if row['full_original_table']),
        boundary_entries={hex(k):v for k,v in sorted(Counter(row['callback_boundary'] for row in profiles
            if row['callback_boundary']).items())},
        original_instructions=sum(row['original_instructions'] for row in profiles),
        call_frames=sum(len(row['callback_frames']) for row in profiles),
        ordered_stores=sum(len(row['expected_writes']) for row in profiles), compilers=results,
        original_allocated_releases=sum(row['original_allocated_releases'] for row in profiles),
        flock_deletions=sum(row['flock_deletions'] for row in profiles),
        flock_detachments=sum(row['flock_detachments'] for row in profiles),
        flock_recursive_calls=sum(row['flock_recursive_calls'] for row in profiles),
        geometry_datum_frees=sum(row['geometry_datum_frees'] for row in profiles),
        object_datum_frees=sum(row['object_datum_frees'] for row in profiles),
        rule_publication_clears=sum(row['rule_publication_clears'] for row in profiles),
        user_snapshot_words=sum(row['user_snapshot_words'] for row in profiles),
        session_channel_steps=sum(row['session_channel_steps'] for row in profiles),
        audio_pool_resets=sum(row['audio_pool_resets'] for row in profiles),
        audio_pool_salts=sum(row['audio_pool_salts'] for row in profiles),
        active_audio_event_frees=sum(row['active_audio_event_frees'] for row in profiles),
        active_audio_controller_frees=sum(row['active_audio_controller_frees'] for row in profiles),
        audio_clock_reads=sum(row['audio_clock_reads'] for row in profiles),
        audio_source_releases=sum(row['audio_source_releases'] for row in profiles),
        audio_timed_polls=sum(row['audio_timed_polls'] for row in profiles),
        audio_static_voice_releases=sum(row['audio_static_voice_releases'] for row in profiles),
        audio_static_cache_updates=sum(row['audio_static_cache_updates'] for row in profiles),
        audio_source_controller_refs=sum(row['audio_source_controller_refs'] for row in profiles),
        audio_source_controller_sides=sum(row['audio_source_controller_sides'] for row in profiles),
        audio_source_controller_frees=sum(row['audio_source_controller_frees'] for row in profiles),
        audio_resource_decrements=sum(row['audio_resource_decrements'] for row in profiles),
        audio_resource_flag_clears=sum(row['audio_resource_flag_clears'] for row in profiles),
        audio_shared_voice_refs=sum(row['audio_shared_voice_refs'] for row in profiles),
        audio_shared_voice_clears=sum(row['audio_shared_voice_clears'] for row in profiles),
        audio_shared_voice_frees=sum(row['audio_shared_voice_frees'] for row in profiles),
        dsp_effect_words=sum(row['dsp_effect_words'] for row in profiles),
        loop_owner_lookups=sum(row['loop_owner_lookups'] for row in profiles),
        loop_link_clears=sum(row['loop_link_clears'] for row in profiles),
        original_rule_instances=[hex(instance) for instance in rule_instances],
        original_object_type_callbacks=[hex(owner) for owner in type_callbacks],
        light_datum_releases=sum(row['light_datum_releases'] for row in profiles),
        linked_production_dispatch=True, specialized_sha256=receipt['specialized_sha256'],
        owned_scratch=str(scratch), retained_large_artifacts=[], source_sha256=source,
        tested_leafs=[hex(entry) for entry in sorted(LEAVES)], later_map_callbacks=[hex(owner) for owner in LATER_CALLBACKS]),
        indent=2)+'\n')


if __name__ == '__main__':
    main()
