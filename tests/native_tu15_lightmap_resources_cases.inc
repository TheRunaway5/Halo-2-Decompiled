Word lightmap_choose(Case& c,std::mt19937& rng,Word n) {
    const Word sp=stack+n%16,mode=n%8,alias=n/8%8;
    random_abi(rng,c,sp);
    c.full_observation=true;
    // The mode-3 and mode-0 requests at 130980 use independent status
    // bits. Include success with a null query result and a skipped retry.
    c.policy=n>=128 && n%37==0 ? ~0u : mode==6 ? 3u : n;
    auto& m=c.memory;
    for (Word i=sp-80;i<sp+12;i+=4) m.put(i,rng());
    const Word hit=alias==4 ? sp-12 : directory+n%4;
    const Word bsp=root+n%4;
    const Word cell=alias==6 ? sp-12 : 0x66000fffu+n%4;
    const Word value=alias==3 ? sp-12 : alias==5 ? sp-16 : row+0x50+n%4;
    const Word dst=alias==1 ? sp-4 : alias==2 ? sp-12 : alias==7 ? value : output+n%4;
    constexpr Word ids[]={0,3,0x7fffffffu,0x80000000u,0xfffffffeu,1,65535,8};
    constexpr Word indices[]={0,1,0xffff,0x8000,0x7fff,0xfffe,0x1234,4};
    const Word cluster=n<128 ? ids[alias] : rng();
    const Word instance=mode<2 ? (n<128 ? ids[alias] : rng()&0xfffffffeu) : ~0u;
    const Word index=n<128 ? indices[alias] : rng()&0xffff;
    c.abi.gp[2]=hit;
    m.put(sp+4,dst);
    m.put(dst,rng());
    m.put(hit,cluster);
    m.put(hit+4,instance);
    m.put(hit+8,mode==2 ? 5 : ~0u);
    if (alias==4) {
        // The EBX and EDI pushes replace hit+8 and hit+0 before use.
        c.abi.gp[3]=mode==2 ? 5 : ~0u;
        c.abi.gp[7]=cluster;
    }
    m.put(0x4ecc18,bsp);
    m.put(bsp+0x144,cell-0x34-instance*0x58);
    m.put(cell,index,2);
    const Word live_index=alias==6 ? c.abi.gp[6]&0xffff : index;
    m.put(bsp+0x13c,value-0x50-sign_extend(live_index,2)*0xc8);
    m.put(bsp+0xa0,value-0x50-cluster*0xb0);
    m.put(0x4f2d64,mode==7 ? 0 : 1);
    m.put(value-0x28,rng());
    m.put(value,n%11==1 ? 0 : rng());
    const Word misses[]={hit,bsp,cell,value,dst,0x4f2d64};
    return misses[n%std::size(misses)];
}

Word lightmap_query(Case& c,std::mt19937& rng,Word n) {
    const Word sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.policy=n>=128 && n%37==0 ? ~0u : n;
    auto& m=c.memory;
    for (Word i=sp-16;i<sp+8;i+=4) m.put(i,rng());
    const Word pointer=n%13==4 ? sp-4 : n%13==5 ? sp-8 : row+0x50+n%4;
    c.abi.gp[7]=pointer-0x50;
    m.put(pointer-0x28,rng());
    m.put(pointer,n%7==1 ? 0 : rng());
    m.put(0x4f2d64,n%3 ? 0x80000000u : 0);
    return n%2 ? pointer : 0x4f2d64;
}

Word lightmap_resource(Case& c,std::mt19937& rng,Word n) {
    constexpr Word frames[]={0,0xffff,0x8000,2,3,0x7fff,1,2};
    constexpr Word counts[]={0,1,3,0x7fff,0x8000,0xffffffffu,0x80000000u,0x7fffffffu};
    const Word sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word i=sp-12;i<sp+8;i+=4) m.put(i,rng());
    const Word handle=n%13==0 ? ~0u : rng();
    const Word frame=n<128 ? frames[n%8] : rng()&0xffff;
    const Word count=n<128 ? counts[n/8%8] : rng();
    const Word cell=directory+16*(handle&0xffff)+8;
    const Word descriptor=n%17==7 ? sp-4-0x44 : n%17==8 ? sp-4-0x48 : root+n%4;
    c.abi.gp[0]=handle;
    c.abi.gp[1]=(rng()&0xffff0000u)|frame;
    m.put(0x4f0414,directory);
    m.put(cell,n%19==0 ? 0 : descriptor);
    m.put(descriptor+0x44,count);
    // Exercise a per-frame bias, packed base wrap and saved ESI aliases.
    m.put(descriptor+0x48,n%3==0 ? row+frame*(168-116) : n%3==1 ? 0xfffffff0u : rng());
    const Word misses[]={cell,descriptor+0x44,descriptor+0x48,0x4f0414,sp};
    return misses[n%std::size(misses)];
}
