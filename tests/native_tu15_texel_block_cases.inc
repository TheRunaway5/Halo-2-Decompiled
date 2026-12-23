// Shared unaligned 16-byte block with alpha first and color at +8.
// Keep the saved frame and the entire forward/backward REP range writable.
struct TexelCase {
    Word sp,block,dst,x,y;
};

TexelCase texel_block(Case& c,std::mt19937& rng,Word n) {
    const Word sp=stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    for (Word i=sp-128;i<sp+96;i+=4) m.put(i,rng());
    const Word block=n%29==20 ? sp-16 : row+0x100+n%4;
    const Word dst=n%23==17 ? block : n%23==18 ? sp-4 : output+0x100+n%4;
    for (Word i=0;i<128;i+=4) m.put(output+0xc0+i,rng());
    for (Word i=0;i<16;i+=4) m.put(block+i,rng());
    if (n<128) {
        // Both orders and ties. Each row pair visits all eight alpha
        // selectors, in opposite order. Rotate the two-bit color indices.
        m.put(block,n%19==7 ? 0x4242 : n&8 ? 0x0bf7 : 0xf70b,2);
        m.put(block+2,0xfac688,3);
        m.put(block+5,0x053977,3);
        m.put(block+8,n%17==3 ? 0x7bef7befu : n&4 ? 0x07d5f851u : 0xf85107d5u);
        m.put(block+12,0xe4e4e4e4u^((n/16)%4)*0x55555555u);
    }
    Word x=n%4, y=n/4%4;
    if (n>=64 && n%3==0) {
        constexpr Word edges[]={0u,0x8000u,0x7fffu,0xffffffffu,0x43210002u,0xffff0001u};
        x=rng();
        y=n<128 ? edges[n/3%std::size(edges)] : rng();
    }
    return {sp,block,dst,x,y};
}

Word texel_rgb565(Case& c,std::mt19937& rng,Word n) {
    const auto t=texel_block(c,rng,n);
    constexpr Word values[]={0,0xffff,0xf800,0x07e0,0x001f,0x8410,0x0821};
    const Word src=n%17==10 ? t.sp-4 : t.block+8;
    c.memory.put(src,n<std::size(values) ? values[n] : rng(),2);
    c.abi.gp[0]=src;
    c.memory.put(t.sp+4,n%13==6 ? src : t.dst);
    return n%2 ? src : t.dst;
}

Word texel_color(Case& c,std::mt19937& rng,Word n) {
    const auto t=texel_block(c,rng,n);
    // Case 14 in exercise_observed rejects every occurrence of 22A8F6,
    // including the callback with ECX exhausted.
    const bool clear=n%16==2 || n%16==14;
    if (clear) c.abi.eflags=(c.abi.eflags&~0x400u)|(n%16==14 ? 0x400u : 0);
    c.abi.gp[0]=t.dst;
    c.memory.put(t.sp+4,clear ? 0 : t.block+8);
    c.memory.put(t.sp+8,t.x);
    c.memory.put(t.sp+12,t.y);
    return clear || n%2 ? t.dst : t.block;
}

Word texel_dxt3(Case& c,std::mt19937& rng,Word n) {
    const auto t=texel_block(c,rng,n);
    const Word alpha=t.block+2*sign_extend(t.y&0xffff,2);
    if (t.y>3) c.memory.put(alpha,rng(),2);
    c.abi.gp[3]=t.x;
    c.abi.gp[6]=t.y;
    c.abi.gp[7]=t.dst;
    c.memory.put(t.sp+4,t.block);
    return n%3==0 ? alpha : n%3==1 ? t.block : t.dst;
}

Word texel_dxt5(Case& c,std::mt19937& rng,Word n) {
    const auto t=texel_block(c,rng,n);
    c.abi.gp[3]=t.block;
    c.memory.put(t.sp+4,t.dst);
    c.memory.put(t.sp+8,t.x);
    c.memory.put(t.sp+12,t.y);
    return n%2 ? t.block : t.dst;
}
