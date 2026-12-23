// The shadow unit calls 130980 and 40E20 directly. Its dispatcher routes
// the other four children. Hash the actual return word and arguments on
// both routes, including the callback pair and packed key at 40E20.
void decorator_child(WorldState& s,Word target,Word site,Word cleanup) {
    auto hash=mix(entry_hash(s,target),site);
    for (Word offset=0;offset<=cleanup;offset+=4)
        hash=mix(hash,r(s.memory,s.gp[4]+offset,4));
    log_call(hash);
    if ((policy>>8)==site) throw std::runtime_error("Decorator child rejected");
    s.pop();
    s.gp[4]+=cleanup;
    s.gp[1]^=site;
    s.gp[2]^=target;
    s.flags.load(0x8d5);
}

void run_130980(WorldState& s) {
    decorator_child(s,0x130980,0x41743,0);
    s.gp[0]=0x81000000u|Word((policy&255)!=8);
    if ((policy&255)==29) {
        // The set index is acquired again after the cache request.
        const std::array zero{std::byte{0}};
        s.memory.write(s.gp[6],zero);
    }
}

void run_40e20(WorldState& s) {
    decorator_child(s,0x40e20,0x4191b,32);
    s.gp[0]=0xfbd01234u;
}

void dispatch(WorldState& s,Word target,Word site,bool tail) {
    if (tail) throw std::runtime_error("Unexpected decorator tail call");
    const Word path=policy&255;
    if (target==0x130980 && site==0x41743) return run_130980(s);
    if (target==0x40e20 && site==0x4191b) return run_40e20(s);
    if (target==0x3f210 && site==0x417ea) {
        // EAX points at the three controlled expansion results in the frame.
        decorator_child(s,target,site,4);
    } else if (target==0x134d00 && site==0x41878) {
        decorator_child(s,target,site,4);
        s.gp[0]=0x91000000u|Word(path!=16);
    } else if (target==0x167ef0 && site==0x418a1) {
        decorator_child(s,target,site,8);
        s.gp[0]=0xd1000000u|Word(path!=17);
    } else if (target==0x3ea20 && site==0x418bb) {
        decorator_child(s,target,site,0);
        s.fp.push(path==18 ? 48.L : path==19 ? 8.L : path==30 ? 8.L-0x1p-56L : 3.L);
    } else throw std::runtime_error("Unexpected decorator child");
}

Word decorator_producer(Case& c,std::mt19937& rng,Word n) {
    const Word sp=n%17==11 ? (stack&~4095u)+0x71 : stack+n%16;
    random_abi(rng,c,sp);
    c.full_observation=true;
    const Word frame=sp-0x80;
    auto& m=c.memory;
    for (Word at=sp-0xa8;at<=sp+8;at+=4) m.put(at,rng());
    const bool reject=n>=128 && n%13==0;
    const Word path=reject ? 21 : n%32;
    c.policy=path;
    if (reject) {
        constexpr Word calls[]{0x41743,0x417ea,0x41878,0x418a1,0x418bb,0x4191b};
        c.policy|=calls[(n/13)%std::size(calls)]<<8;
    }
    // The first cases walk every rejection and a complete two-cell pass.
    // The second group and cell force both loop backedges and frame reloads.
    const Word cells=path==1 ? 0 : path==2 ? 0x80000000u : path==14 ? 2 : 1;
    const Word groups=path==3 ? 0 : path==4 ? 0x8000 : path==14 ? 2 : 1;
    constexpr Word scenario=directory+0x1000,sets=directory+0x2000;
    constexpr Word cell=row+0xff4,group=row+0x2ff1,cache=row+0x4000;
    constexpr Word tags=root+0x1000,definition=root+0x2000;
    constexpr Word classes=root+0x3000,bitmaps=root+0x5000;
    // The 4189C containment byte aliases the permutation distance index.
    const Word permutations=path==28 ? frame+0xa-40 : root+0x4000;
    m.put(0x4ecc18,directory);
    m.put(directory+0x238,root);
    m.put(0x4c6845,path==0 ? 0 : 0x80,1);
    m.put(0x515f18,cells);
    m.put(0x4ecc20,scenario);
    m.put(root+0x24,cell);
    m.put(root+0x1c,group);
    m.put(root+0x14,cache);
    for (Word i=0;i<2;++i) {
        m.put(0x4d1f20+i*16,i);
        m.put(0x4d1f24+i*16,u(11.f+i));
        m.put(0x4d1f28+i*16,u(-3.f));
        m.put(0x4d1f2c+i*16,u(4.f));
        m.put(cell+i*24+0x12,groups,2);
        m.put(cell+i*24+0x14,i*2);
    }
    for (Word i=0;i<4;++i) {
        const auto rec=group+i*24;
        m.put(rec,path==5 ? 0x80 : 1,1);
        m.put(rec+1,2,1);
        m.put(rec+2,1,1);
        m.put(rec+3,path==19 || path==30 ? 0 : (rng()&255),1);
        m.put(rec+4,path==15 ? 0xffff : path==31 ? 0xfffe : 5,2);
        m.put(rec+6,(n&1) ? 0xfffe : 3,2);
        m.put(rec+0xa,path==7 ? 0xffff : 3,2);
        m.put(rec+0x14,rng());
    }
    m.put(scenario+0x378,path==6 ? 1 : 2);
    m.put(scenario+0x37c,sets);
    m.put(sets+4,0xdead0003);
    m.put(sets+12,path==9 || path==29 ? ~0u : 0xdead0003u);
    m.put(0x4f0414,tags);
    m.put(tags+3*16+8,definition);
    m.put(definition,path==12 ? 3 : 4);
    m.put(definition+4,bitmaps);
    m.put(definition+0x10,path==10 ? 2 : 3);
    m.put(definition+0x14,classes);
    m.put(classes+2*20+4,(n/32+path)%6,1);
    m.put(classes+2*20+0xc,path==11 ? 1 : 2);
    m.put(classes+2*20+0x10,permutations);
    m.put(permutations+40+4,3,1);
    m.put(permutations+40+9,3,1);
    m.put(bitmaps+3*8+4,path==13 ? ~0u : 0xeebe0017u);
    // The two scalar constants are copied from the TU1.5 read-only image.
    m.put(0x46a120,0x40800000);
    m.put(0x46aa28,0x3d008081);
    constexpr Word samples[]{0,0x80000000,1,0x807fffff,0x3f800000,0x7f7fffff,
                             0x7f800000,0xff800000,0x7fc12345,0x7f812345};
    for (Word i=0;i<3;++i)
        m.put(frame+0x44+4*i,n<128 ? samples[(n+i)%std::size(samples)] : rng());
    m.put(0x556e18,output);
    m.put(0x556e34+5,0x81,1);
    m.put(0x556e34-2,0x7e,1);
    m.put(0x534550+12,path==20 ? 0x7fc01234 : u(8.f));
    m.put(0x534550,u(64.f));
    if (path==27) m.write_clear_dword_addr=frame+0x38;
    if (n>=128 && n%37==12) c.abi.x87_depth=7;
    const Word missing[]{0x4ecc18,0x515f18,cell+0x12,group+0x14,sets,definition,
                         classes,permutations+40,bitmaps,0x46a120,0x556e18,0x534550,
                         0x4d1f20,sp-0xa0,0x4c6845,tags,scenario};
    return missing[(n/11)%std::size(missing)];
}
