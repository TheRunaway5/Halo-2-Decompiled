// The TU1.5 format table at 138BBC includes holes and two entries for
// the raw dword path. Use a distinct synthetic color at every palette index.
void texel_tables(Memory& m) {
    constexpr Word targets[]{
        0x138883,0x13888e,0x1388a7,0x1388c0,0x138bb5,0x138bb5,
        0x138796,0x138bb5,0x1387da,0x13882f,0x13887c,0x13887c,
        0x138bb5,0x138bb5,0x138bb5,0x138bb5,0x138bb5,0x1388df,
        0x1388ee,0x1388f6,0x1389e2,0x138aa0,0x138b8e,0x138ba8
    };
    for (Word i=0;i<std::size(targets);++i) m.put(0x138bbc+4*i,targets[i]);
    m.put(0x4500b8,0x42c80000);
    m.put(0x46a0d0,0x3f800000);
    for (Word i=0;i<256;++i) m.put(0x474da8+4*i,0x5a003ca5u^(i*0x01020305u));
}

Word texel_expand(Case& c,std::mt19937& rng,Word n) {
    const Word sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    texel_tables(m);
    for (Word i=sp-64;i<sp+8;i+=4) m.put(i,rng());

    // Visit the entire table, the signed selector bounds, then rotate
    // through each clamp branch before the harness stops rejecting PCs.
    Word format=n<27 ? n : n<124 ? 19+(n-27)%3 : (n-124)%26;
    if (format==25) format=0x8000;
    if (format==26) format=0xffff;
    c.abi.gp[2]=(rng()&0xffff0000u)|format;
    if (n>=128) {
        // Redirect a hole to an allowed target, another to a canonical
        // target outside this switch, and a third to an unknown address.
        if (format==4) {
            m.put(0x138bbc+4*format,0x1388f6);
            format=19;
        } else if (format==5 || format==7) {
            m.put(0x138bbc+4*format,format==5 ? 0x1d4a9u : ~0u);
        }
    }
    c.policy=n>=128 && (n/26)%5==0 ? ~0u : n;

    constexpr Word strides[]{1,1,1,2,0,0,2,0,2,2,4,4,0,0,0,0,0,1,1,16,12,6,2,2};
    const Word stride=format<std::size(strides) ? strides[format] : 0;
    // Use wrapped indices, unaligned inputs crossing a page, and inputs
    // whose last channels overlap the first writes to the stack frame.
    const Word input=n%7==3 ? sp-40 : row+0xffc+n%4;
    c.abi.gp[0]=rng();
    c.abi.gp[1]=input-stride*c.abi.gp[0];
    for (Word i=0;i<16;i+=4) m.put(input+i,rng());
    if (n<128 && format>=19 && format<=21) {
        constexpr Word floats[]{
            0xbf800000,0x3b800000,0x3f800000,0x3c23d70a,
            0,0x80000000,1,0x80000001,0x7f800000,0xff800000,
            0x7fc12345,0xff812345,0x7f7fffff
        };
        // 138360 takes the exponent from bits 0..4, the mantissa from
        // 5..14 and the sign from bit 15. Include both clamp limits.
        constexpr Word packed[]{0x8000,0x0000,0x000f,0x001f,0x7fff,0xffff,0x0008};
        const Word variant=n/3;
        if (format==21) {
            for (Word i=0;i<3;++i) m.put(input+2*i,packed[(variant+i)%std::size(packed)],2);
        } else {
            for (Word i=0;i<stride/4;++i) m.put(input+4*i,floats[(variant+i)%std::size(floats)]);
        }
    }
    if (format==17) return 0x474da8+4*m.get(input,1);
    if (format<19 || format>21) return n%2 ? input : 0x138bbc;
    const Word misses[]{0x4500b8,0x46a0d0,input,input+stride-1,sp,0x138bbc};
    return misses[n%std::size(misses)];
}
