// Supply the cache surface through the same owner as the original model
// and gameplay callers. The child's private multisample field is not read.
// Both outer sampling cases can use a resident texture or a returned row.
void texture_source(Memory& m,Word texture,Word n) {
    texture_format_tables(m);
    texture_layout_table(m);
    for (Word i=0;i<24;++i) texel_format(m,i);
    const Word format=n%32;
    m.put(texture,0x40000);
    m.put(texture+4,0x13245678u+4*n);
    m.put(texture+12,(6u<<20)|(5u<<24)|(1u<<16)|(format<<8));
    m.put(texture+16,n&32 ? 0x0101f03fu : 0);
}

Word texture_view(Case& c,std::mt19937& rng,Word n) {
    const Word sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.policy=n>=128 && n%37==0 ? ~0u : n;
    auto& m=c.memory;
    for (Word p=sp-192;p<sp+48;p+=4) m.put(p,rng());
    const Word texture=row+0x100+n%4;
    const Word dest=output+0x100+(n&3);
    texture_source(m,texture,n);
    // With the retail tables every layout marked linear at 1D4A9 returns
    // an unsupported format. Redirect one byte for the valid format 25
    // to exercise the alternate flag write at 1D35B as well.
    if (n%64==25) m.put(0x1d52c+25-16,0,1);
    for (Word p=dest-112;p<dest+116;p+=4) m.put(p,rng());
    c.abi.eflags=(c.abi.eflags&~0x400u)|(n%8==6 ? 0x400u : 0);
    m.put(sp+4,texture);
    m.put(sp+8,dest);
    // The descriptor can alias the surface. The texture child must see
    // the writes that precede it. Probe malformed overlaps separately.
    if (n%64==36) m.put(sp+8,texture);
    if (n>=128 && n%19==3) m.put(sp+8,sp-0x28u);
    constexpr Word misses[]={row,output,0x1d524,0x40db30,0x45f290,stack};
    return misses[n%std::size(misses)];
}
