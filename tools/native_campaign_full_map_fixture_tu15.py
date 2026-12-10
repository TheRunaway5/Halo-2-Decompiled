"""Declared later-owner inputs for a full original-map shutdown comparison."""

import struct

from validate_native_campaign_bsp_requests_tu15 import BASE, NONE

SUFFIX = BASE+0x60000


def add_later_owner_inputs(banks, type_banks, rule_banks, seed):
    banks={**banks,**type_banks,**rule_banks}
    raw=bytearray(0xb000)
    cursor=SUFFIX

    def allocate(size):
        nonlocal cursor
        address=cursor
        cursor+=max(4,(size+15)&~15)
        assert cursor<=SUFFIX+len(raw)
        return address

    def put(at,value,width=4):
        struct.pack_into({1:'<B',2:'<H',4:'<I'}[width],raw,at-SUFFIX,value)

    def cell(at,ptr):
        banks[at]=struct.pack('<I',ptr)

    def pool(at,size=0x50,offset=0x29,active=0x80):
        address=allocate(size)
        cell(at,address)
        put(address+offset,active,1)
        return address

    for at in (0x4f7210,0x4f7214,0x515f14):pool(at)
    pool(0x4f5504,4,offset=0)
    banks[0x4f5508]=bytes([0x51+seed])*(0x143*4)
    banks[0x4c2ac0]=bytes([int(seed>=2)])+bytes(15)+b'\xff'*0x1000
    cell(0x4922a0,0x29a403c5+seed)
    pool(0x52be6c,offset=0x20)
    if 0x51daf4 not in banks:pool(0x51daf4,0x304,offset=0x300)
    cell(0x56aff8,0x501902bc+seed)

    # The earlier spatial callback leaves these configured object pools
    # visible to the later object shutdown, with no pending object slots.
    objects=struct.unpack('<I',banks[0x4ecbd0])[0]
    original=bytearray(banks[BASE])
    original[objects-BASE+0x29]=0
    banks[BASE]=bytes(original)
    for at in (0x4ecc04,0x4ecc08,0x4ecbec,0x4ecbf0,0x4ecbf8,0x4ecbdc,
               0x4ecbe8,0x4ecbe4,0x4eabb8,0x4eabb4,0x4eabac,0x4eaba8):pool(at)

    # 1801C0 still closes a configured geometry cache when its page list
    # is empty. 43960 supplies the original page-removal callback.
    render=pool(0x4f7220,active=seed&1)
    put(render+0x38,0)
    pool(0x4f721c,0x3810,offset=0,active=0)
    geometry=allocate(0x70)
    pages=allocate(0x50)
    cell(0x515f28,geometry)
    put(geometry+0x20,0x43810);put(geometry+0x64,pages)
    put(geometry+0x3c,NONE);put(geometry+0x40,NONE)

    # 69350 and 15A630 consume the same rule publication. The former
    # clears its flag, and the latter clears the registered rule index.
    session=allocate(0x1300)
    publication=allocate(0x30)
    old_publication=allocate(0x84)
    rule=allocate(0xc18)
    cell(0x4dc04c,session);cell(0x4dc050,publication);cell(0x4f63b8,rule)
    banks[0x4f9c6c]=bytes([0x80 if seed==0 else 0])
    banks[0x51dfa0]=bytes([0x45+seed]);banks[0x51dfb1]=b'\x01'
    put(rule+0xc14,(0,1,4,8)[seed]);put(session+0x18,1)
    put(publication+4,0x270d8c)
    if seed>=2:put(publication+8,old_publication);put(old_publication+0x80,0x4b732e90)
    for start,stride,offsets in ((0x88,0x220,(-8,0x80,0x108,0x190)),(0x908,0x240,(-8,0x88,0x118,0x1a8))):
        for row in range(4):
            for index,slot in enumerate(offsets):
                record=session+start+row*stride+slot
                put(record,0x94130000+row*8+index if seed>=2 and row==index else NONE)
                put(record+4,0xa34bc1);put(record+8,0x67d30935)

    # User retirement and the following 14E130 callback share the real
    # descriptor. One later profile keeps a real user with no device binding.
    users=allocate(0x40)
    user_pool=pool(0x4f54f4)
    user_rows=allocate(2*0x21c)
    cell(0x4f54f0,users);cell(0x5020a4,allocate(0x40))
    for at in range(users+0xc,users+0x2c,4):put(at,NONE)
    put(user_pool+0x44,user_rows)
    if seed==3:
        put(users+0x10,0xa6010001)
        put(user_rows+0x21c,0xa601,2)
        put(user_rows+0x21c+0x24,NONE)
    banks[SUFFIX]=bytes(raw)
    return banks
