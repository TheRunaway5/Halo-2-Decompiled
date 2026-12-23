Word lightmap_owner(Case& c,std::mt19937& rng,Word n) {
    const Word sp=n%19==2 ? (stack&~4095u)+0xff8 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word at=sp-64;at<sp+64;at+=4) m.put(at,rng());

    // The page allocator returns the policy as its salted token unless
    // bit 28 requests a miss. Bit 29 makes only the row allocator fail.
    const Word index=n%17==3 ? 0xffffu : (n*37u)&0xffff;
    c.policy=0x81230000u|index;
    if (n%13==4) c.policy|=0x10000000u;
    if (n%13==5) c.policy|=0x20000000u;
    if (n>=128 && n%17==8) c.policy|=0x40000000u;
    if (n>=128 && n%23==9) c.policy=~0u;
    const Word slot=c.policy&0x20000000u ? 0xffffu : index;
    const Word alias=n<8 ? 0 : n%16;
    const Word descriptor=alias==1 ? sp-0x24 : output+0xfe2;
    const Word cache=alias==2 ? sp-12-0x34 : directory;
    const Word pages=root, pool=row;
    const Word page=alias==3 ? sp-20 : alias==4 ? sp-24 : 0x65000ff6;
    Word tracking=0x66000ff9;
    switch (alias) {
    case 5: tracking=descriptor+0x18; break; // The page token replaces the row's pointer.
    case 6: tracking=descriptor-4; break; // The size changes before the sector rounding.
    case 7: tracking=descriptor-8; break;
    case 8: tracking=sp+4; break; // The new row changes the last caller argument.
    case 9: tracking=sp-20; break;
    case 10: tracking=sp-16; break;
    case 11: tracking=sp-12; break;
    }

    constexpr Word sizes[]{0,1,511,512,513,0xfffffe00u,0xfffffe01u,0xffffffffu};
    constexpr Word shifts[]{0,1,9,31,32,63,0xff,0x12340009};
    c.abi.gp[0]=(rng()&0xffffff00u)|(n%3==2 ? 0x80 : 0);
    m.put(sp+8,(rng()&0xffffff00u)|(n%3==1 ? 1u : 0u));
    m.put(sp+12,rng());
    m.put(0x4f2d6c,cache);
    m.put(cache+0x64,pages);
    m.put(cache+0x34,n<128 ? shifts[n%8] : rng());
    m.put(pages+0x44,page-24*index);
    m.put(pages+0x38,index+1);
    m.put(page+8,rng());
    m.put(0x4f2d64,n%2 ? 0xfffff000u : 0x68000000u);
    m.put(0x4f2d5c,pool);
    m.put(pool+0x44,tracking-12*slot);
    m.put(pool+0x38,slot+1);
    m.put(descriptor,rng());
    m.put(descriptor+4,n<128 ? sizes[n%8] : rng());
    m.put(descriptor+0x18,rng());
    m.put(descriptor+0x1e,0xff,1);
    m.put(descriptor+0x20,~0u);
    m.put(tracking+2,0,1);
    m.put(tracking+3,rng(),1);
    m.put(tracking+4,rng());
    m.put(tracking+8,rng());
    m.put(sp+4,descriptor);
    if (alias==5) m.put(c.policy+0x1e,0xff,1);
    if (alias==12) {
        // The 130F38 reload must observe the committed write transformation.
        m.write_clear_dword_addr=tracking+8;
        m.put(0x1e,0xff,1);
    }
    if (n>=128 && n%11==7) {
        m.denied_write=sp-20;
        m.writes_before_denial=1+(n&1);
    }
    const Word misses[]{0x4f2d6c,cache,pages,page+8,pool,tracking+8,descriptor,
                        descriptor+0x1e,tracking+2,sp+8,sp};
    return misses[(n/11)%std::size(misses)];
}
