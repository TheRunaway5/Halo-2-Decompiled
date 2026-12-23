// The TU1.5 format table at 45F290. Exercise signed indexing outside the
// ordinary format set with separate fixture cells, including negative bits.
Word texel_format(Memory& m, Word format) {
    constexpr Word bits[]={8,8,8,16,0,0,16,0,16,16,32,32,0,0,4,8,8,8,8,128,96,48,16,16};
    const Word index=sign_extend(format,2);
    const Word address=0x45f290+2*index;
    if (index!=~0u) m.put(address,index<std::size(bits) ? bits[index] : 0xfffd,2);
    return address;
}

Word texel_offset(Case& c, std::mt19937& rng, Word n) {
    constexpr Word levels[]={0,1,2,4,0xffff,0x8000,5,7};
    constexpr Word formats[]={10,14,15,16,0xffff,0xfffe,0x8000,0x7fff,19,4};
    constexpr Word sizes[]={32,1,7,9,0,0xffff,0x7fff,0x8000};
    const Word level=levels[n%std::size(levels)];
    const Word format=formats[n%std::size(formats)];
    // An unaligned frame, a saved EBX overlapping the format table, and a
    // pixels pointer overwritten by the minimum-dimension spill.
    const Word sp=n%32==1 ? 0x45f290+2*format+16 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word i=sp-32;i<sp+12;i+=4) m.put(i,rng());
    const Word bitmap=n%13==3 ? sp-8-0x54 : row;
    c.abi.gp[7]=bitmap;
    c.abi.gp[0]=(rng()&0xffff0000u)|level;
    m.put(bitmap+4,n<128 ? sizes[n%8] : rng(),2);
    m.put(bitmap+6,n<128 ? sizes[(n+3)%8] : rng(),2);
    m.put(bitmap+12,format,2);
    m.put(bitmap+14,n&1 ? 2 : 0,1);
    m.put(bitmap+0x54,n%4 ? rng() : 0xfffffffcu);
    const Word cell=texel_format(m,format);
    if (n%9==0) { m.put(sp+4,0); m.put(sp+8,0); }
    if (n%9==1) { m.put(sp+4,0x8001,2); m.put(sp+8,0x7fff,2); }
    if (n%17==4) m.write_clear_dword_addr=sp-4;
    if (n>=128 && n%17==7) {
        m.denied_write=sp-12;
        m.writes_before_denial=1; // reject the first DEC after its initial spill
    }
    const Word misses[]={bitmap,cell,sp};
    return misses[n%std::size(misses)];
}

Word texel_fetch(Case& c, std::mt19937& rng, Word n) {
    // Linear, swizzled, each block decoder, and unsupported formats.
    constexpr Word modes[]={0,8,2,2,10,2,2,2};
    constexpr Word formats[]={10,11,14,15,16,19,0xffff,0xfffe};
    const Word format=formats[n%8];
    // The diagnostic byte can alias the saved EDI. Establish it through
    // the push so a fallback write is observable in the restored register.
    const Word sp=n%32==12 ? 0x56e1fc+24 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.policy=n>=128 && n%37==0 ? ~0u : n;
    auto& m=c.memory;
    for (Word i=sp-192;i<sp+32;i+=4) m.put(i,rng());
    texel_tables(m);
    const Word cell=texel_format(m,format);
    m.put(0x56e1fc,n&16 ? 1 : 0,1);
    if (n%32==12) c.abi.gp[7]&=~255u;
    Word pixels=row, bytes=0x1000, level=row+32, x=3, y=2, width=64;
    switch ((n/8)%10) {
    case 1: level=pixels-1; break;
    case 2: level=pixels+bytes; break;
    case 3: level=pixels=0xfffffff0u; bytes=32; break;
    case 4: x=0xfffb; y=0xfff9; width=7; level=pixels+0xa0; break;
    case 5: bytes=0; break;
    case 6: x=rng(); y=rng(); width=rng(); break;
    case 7: x=0x8000; y=0x7fff; width=0x8000; break;
    case 8: level=pixels+bytes-1; break;
    case 9: x=12; y=13; width=17; break;
    }
    // DXT fetches only bound the block's start. Prepare the block at the
    // last valid byte as well as the first, including the next page.
    for (Word i=0;i<16;i+=4) {
        m.put(pixels+i,rng());
        m.put(pixels+bytes+i,rng());
        m.put(level+i,rng());
    }
    if (modes[n%8]==0) {
        const Word index=sign_extend(y,2)*sign_extend(width,2)+sign_extend(x,2);
        m.put(level+4*index,rng());
    } else if (modes[n%8]==8) {
        // Both swizzled coordinate words returned by 358C0 fit in a byte.
        m.put(level+4*255,rng());
    }
    c.abi.gp[1]=(rng()&0xffff0000u)|y;
    c.abi.gp[2]=(rng()&0xffff0000u)|width;
    m.put(sp+4,pixels);
    m.put(sp+8,bytes);
    m.put(sp+12,level);
    m.put(sp+16,(rng()&0xffff0000u)|x);
    m.put(sp+20,rng());
    m.put(sp+24,(rng()&0xffff0000u)|format);
    m.put(sp+28,(rng()&~10u)|modes[n%8]);
    const Word misses[]={sp,0x56e1fc,cell,pixels,0x138bbc};
    return misses[n%std::size(misses)];
}
