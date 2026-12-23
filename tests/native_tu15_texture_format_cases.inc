// The two byte selectors and their corresponding TU1.5 jump tables.
void texture_format_tables(Memory& m) {
    constexpr Word layout[]{
        0,0,0,0,1,1,0,0, 1,1,1,0,0,0,0,0, 0,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1, 1,1,1,1,1,0,1,0, 1,1,1,1,1,0,0,0, 0,0
    };
    constexpr Word targets[]{
        0x1d4cc,0x1d4d3,0x1d4e8,0x1d4ef,0x1d4e1,0x1d4fd,0x1d4f6,
        0x1d519,0x1d504,0x1d50b,0x1d512,0x1d4c5,0x1d4da,0x1d522
    };
    constexpr Word formats[]{0,1,2,13,3,4,5,6,13,13,13,7,8,13,9,10,13,13,13,13,13,13,13,13,13,11,12};
    m.put(0x1d524,0x1d4a9);
    m.put(0x1d528,0x1d4ac);
    for (Word i=0;i<std::size(layout);++i) m.put(0x1d52c+i,layout[i],1);
    for (Word i=0;i<std::size(targets);++i) m.put(0x1d560+4*i,targets[i]);
    for (Word i=0;i<std::size(formats);++i) m.put(0x1d598+i,formats[i],1);
}

Word texture_decode(Case& c, std::mt19937& rng, Word n) {
    const Word sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    texture_format_tables(m);
    m.put(sp,rng());
    m.put(output,rng());
    m.put(row,rng());
    c.abi.gp[0]=output;
    c.abi.gp[6]=row;
    c.abi.gp[7]=n==66 ? 66 : n==67 ? ~0u : n==68 ? 0x80000000u : n%66;
    c.abi.gp[2]=(rng()&~255u)|(n<66 ? 0u : 0x80u);
    // Revisit the selectors with aliased defaults and redirected entries.
    if (n==78) c.abi.gp[6]=0x1d598+12;
    if (n==82) c.abi.gp[6]=output;
    if (n==86) c.abi.gp[6]=0x1d52c+4;
    if (n==90) c.abi.gp[0]=sp;
    if (n==91) m.put(0x1d560+4*11,0x1d512);
    if (n>=128) {
        // A real target from the wrong switch, a mid-instruction address,
        // and a selector clobbered by the output's initial -1 store.
        switch (n%8) {
        case 1: c.abi.gp[7]=16; m.put(0x1d524,0x1d512); break;
        case 2: c.abi.gp[7]=12; m.put(0x1d580,0x1d4c6); break;
        case 3: c.abi.gp[7]=15; c.abi.gp[0]=0x1d5a7; break;
        case 4: c.abi.gp[7]=15; m.put(0x1d588,~0u); break;
        }
    }
    constexpr Word misses[]{row,output,0x1d524,stack};
    return misses[n%std::size(misses)];
}

Word texture_mip_chain(Case& c, std::mt19937& rng, Word n) {
    constexpr Word formats[]{10,11,14,15,16,1,19,0xffff,0x8000,0xfffe,0x7fff,4};
    constexpr Word counts[]{0,1,2,4,0xffff,0x8000,2,3};
    constexpr Word widths[]{512,17,1,0x7fff,0x8000,0,0xffff,37};
    const Word format=formats[n%std::size(formats)];
    const bool alias_child=n%23==6;
    const Word count=alias_child ? 2 : n%89==23 ? 33 : counts[n%8];
    // A saved EBX may replace the bit depth. The child's saved EDI may
    // replace the format itself before the parent reaches 138F92.
    const Word sp=n%31==1 ? 0x45f290+2*sign_extend(format,2)+4 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word i=sp-48;i<sp+8;i+=4) m.put(i,rng());
    const Word bitmap=alias_child ? sp-48 : row+0xff0+n%8;
    c.abi.gp[0]=bitmap;
    m.put(bitmap+4,n<128 ? widths[n%8] : rng(),2);
    m.put(bitmap+6,n<128 ? widths[(n+3)%8] : rng(),2);
    m.put(bitmap+8,n%4 ? 1 : 0x7f,1);
    m.put(bitmap+10,n%5 ? 0 : 2,2);
    m.put(bitmap+12,format,2);
    m.put(bitmap+14,n%3 ? 2 : 0,2);
    m.put(bitmap+20,count,2);
    const Word cell=texel_format(m,alias_child ? count : format);
    if (n%19==11) m.write_clear_dword_addr=sp-24;
    if (n>=128 && n%17==2) {
        m.denied_write=sp-24;
        m.writes_before_denial=1;
    }
    const Word misses[]{bitmap+4,bitmap+20,cell,sp,bitmap+12};
    return misses[n%std::size(misses)];
}

Word texture_resource_type(Case& c, std::mt19937& rng, Word n) {
    const Word sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    m.put(sp,rng());
    constexpr Word flags[]{0,0x10,0x20,0x30,0x04,0x24,0xf0,0xf4};
    const Word type=n%8;
    // Separate pages let a missing +12 word fault after the common read.
    const Word header=n%17==7 ? sp : n%11==4 ? 0xfffffff8u : row+0xff5+n%4;
    c.abi.gp[1]=header;
    m.put(header,(rng()&~0x70000u)|(type<<16));
    if (type==4 || type==5)
        m.put(header+12,(rng()&~0xf4u)|flags[(n/8)%std::size(flags)]);
    return (type==4 || type==5) && n%3 ? header+12 : header;
}
