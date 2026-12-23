// Verified 66-byte format prefix from the TU1.5 XBE at 40DB30..40DB71.
void texture_layout_table(Memory& m) {
    constexpr std::uint8_t layout[]{
        0x09,0x09,0x11,0x91,0x11,0x91,0xa1,0xa1,0x00,0x00,0x00,0x09,0x04,0x00,0x08,0x08,
        0x12,0x92,0xa2,0x8a,0x00,0x00,0x12,0x92,0x00,0x09,0x11,0x0a,0x92,0x12,0xa2,0x0a,
        0x12,0x00,0x00,0x00,0x12,0x12,0x00,0x11,0x11,0x11,0x61,0x61,0x51,0x51,0x62,0x62,
        0x52,0x52,0x11,0x21,0x00,0x12,0x00,0x12,0x11,0x11,0x21,0x21,0x21,0x12,0x12,0x22,
        0x22,0x22
    };
    for (Word i=0;i<std::size(layout);++i) m.put(0x40db30+i,layout[i],1);
}

Word texture_address(Case& c,std::mt19937& rng,Word n) {
    constexpr Word blocks[]{12,14,15,13,0,6,17,63};
    const Word format=n<66 ? n : n<128 ? blocks[n%8] : rng()&255;
    const Word cell=0x40db30+format;
    // The EBP push can replace the selected table byte before the lookup.
    const Word sp=n%47==6 ? cell+32 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word i=sp-64;i<sp+112;i+=4) m.put(i,rng());
    texture_layout_table(m);
    if (format>=66) m.put(cell,rng(),1);

    // The format is read again after the bits-per-pixel spill. Include
    // descriptors that alias this spill and others crossing a page.
    const Word texture=n%23==8 ? sp-40 : row+0xff2+n%4;
    const Word linear=n%11==0 ? (n%22 ? 0xffffffffu : 0x01001001u) : 0;
    const Word width=n<128 ? n%16 : rng()&15;
    const Word height=n<128 ? (n*3)%16 : rng()&15;
    const Word depth=n<128 ? n%5 : rng()&15;
    const Word levels=n<128 ? n%6 : rng()&15;
    m.put(texture+4,n%4 ? rng() : 0x7ffffff0u);
    m.put(texture+12,(depth<<28)|(height<<24)|(width<<20)|(levels<<16)|(format<<8)|(rng()&255));
    m.put(texture+16,linear);
    m.put(sp+4,texture);
    m.put(sp+8,n%4 ? (n%3==0 ? ~0u : 1u) : 0u);
    m.put(sp+12,n%4 ? n%6 : 0);

    // In the model caller at 1D39F, both indices are zero and all five
    // output pointers are stack locals. Also overlap outputs, saved
    // registers and the descriptor that is reloaded after the first write.
    constexpr Word caller[]{100,64,60,56,104};
    for (Word i=0;i<5;++i) {
        const Word dest=n%4 ? output+4*i : sp+caller[i];
        m.put(sp+16+4*i,dest);
        m.put(dest,rng());
    }
    if (n%13==3) m.put(sp+28,texture+16);
    if (n%13==4) {
        // Caller-local cases put every other result on the stack.
        if (n%4==0) m.put(output,0x90128436u);
        m.put(sp+32,output);
    }
    if (n%13==5) m.put(sp+16,sp-40);
    if (n%13==6) m.put(sp+20,sp-36);
    if (n%13==7) m.put(sp+28,sp+4);
    if (n%19==9) m.write_clear_dword_addr=sp-28;
    if (n>=128 && n%17==7) {
        // Reject the read-modify-write after its counter was initialized.
        m.denied_write=n&1 ? sp+8 : sp-8;
        m.writes_before_denial=n&1 ? 1 : 2;
    }
    const Word misses[]{texture,cell,sp,output,texture+16};
    return misses[n%std::size(misses)];
}
