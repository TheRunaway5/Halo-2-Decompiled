#!/usr/bin/env python3
"""Lower authenticated complete contact CFGs to directly compiled C++ paths.

No binary blob, opcode fetch or production emulator is emitted. Each original
instruction is lowered at generation time to explicit integer/SSE/x87 arithmetic,
memory ownership, a C++ label/branch, or a statically bound native callee.
Unknown operations fail generation; required external owners remain explicit.
"""
import argparse, hashlib, json, os, struct
from pathlib import Path
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from functions import Function, _descend, _merge_tables
PIN=NEW_PIN


REGS={}
for index,(full,word,lo,hi) in enumerate((('eax','ax','al','ah'),('ecx','cx','cl','ch'),
    ('edx','dx','dl','dh'),('ebx','bx','bl','bh'),('esp','sp',None,None),('ebp','bp',None,None),
    ('esi','si',None,None),('edi','di',None,None))):
    for name,n,shift in ((full,4,0),(word,2,0),(lo,1,0),(hi,1,8)):
        if name:REGS[name]=(index,n,shift)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def generate(a,paired,process_heap=False,*,complete_listings=False,
             runtime_header=None,runtime_function=None,extra_instruction=None,
             extra_preamble='',instruction_guard=None,extra_instruction_factory=None,
             code_override=None,preserve_selected_addresses=False,retained_selected_addresses=(),
             install_flight_property_query=False,install_codec_copy_rows=False,install_contact_predicate=False,
             install_object_record_ratio=False,install_node_function_progress=False,install_object_function_query=False,install_object_ratio_caller=False,install_object_function_scalar=False,install_indexed_datum_gate=False,
             install_object_component_tick=False,route_sound_duration=False,route_sound_promotion=False):
    assert paired['image']=='English TU1.5' and paired['original_sha256']==NEW_PIN
    assert sha(NEW_DEFAULT)==NEW_PIN
    complete_listings=True
    ENTRIES=tuple(sorted(int(x,16) for x in paired['entries']))
    # These are explicit native resource boundaries of this composition. Their
    # callers must reach required_owner rather than an uninitialized Xbox CRT
    # exit table or Xbox file handle implementation.
    assert not set(ENTRIES)&{0x32b0b4,0x125870,0x1a3b70}
    old,new=Xbe(NEW_DEFAULT),Xbe(NEW_DEFAULT);code=code_override or _Code(old,'.text')
    instruction_map={int(k,16):v for k,v in paired['instruction_map'].items()}
    addresses={int(k,16):v for k,v in paired['address_map'].items()}
    for p,q in instruction_map.items():
        assert p not in addresses or addresses[p]==q
        addresses[p]=q
    used_addresses=set(retained_selected_addresses);branches={};lowered={};externals={}
    assert used_addresses<=addresses.keys()
    def imm(p):
        p&=0xffffffff
        if p in addresses:
            used_addresses.add(p)
            if addresses[p]==p and not preserve_selected_addresses:return f'0x{p:x}u'
            return f'selected(0x{p:x}u,s.image)'
        return f'0x{p:x}u'
    def name(i,op):return i.reg_name(op.reg)
    def addr(i,op):
        assert op.type==3
        assert not op.mem.segment or i.reg_name(op.mem.segment)=='fs'
        parts=[imm(op.mem.disp)]
        if op.mem.segment:parts.append('s.fs_base')
        if op.mem.base:
            register=i.reg_name(op.mem.base);assert register in REGS and REGS[register][1]==4
            parts.append(f's.gp[{REGS[register][0]}]')
        if op.mem.index:
            register=i.reg_name(op.mem.index);assert register in REGS and REGS[register][1]==4
            parts.append(f's.gp[{REGS[register][0]}]*{op.mem.scale}u')
        return '('+'+'.join(parts)+')'
    def get(i,op):
        if op.type==2:return imm(op.imm)
        if op.type==3:
            assert op.size<=4,(hex(i.address),i.mnemonic,op.size)
            return f'r(s.memory,{addr(i,op)},{op.size})'
        assert op.type==1;register=name(i,op)
        if register.startswith('mm'):return f's.mmx({int(register[2:])})'
        if register.startswith('xmm'):return f's.xmm[{int(register[3:])}]'
        if register.startswith('st('):return f's.fp.st({int(register[3:-1])})'
        index,n,shift=REGS[register];return f's.reg({index},{n},{shift})'
    def put(i,op,value):
        if op.type==3:
            assert op.size<=4
            return f'w(s.memory,s.observe,0x{i.address:x}u,{addr(i,op)},{op.size},{value});'
        assert op.type==1;register=name(i,op)
        if register.startswith('mm'):return f's.set_mmx({int(register[2:])},{value});'
        if register.startswith('xmm'):return f's.xmm[{int(register[3:])}]={value};'
        if register.startswith('st('):return f's.fp.st({int(register[3:-1])})={value};'
        index,n,shift=REGS[register];return f's.set({index},{value},{n},{shift});'
    def xv(i,op):
        if op.type!=3:return get(i,op)
        # A scalar SSE source owns four bytes. A vector load here would read
        # unrelated memory and can fault beyond the original operand extent.
        assert op.size in (4,16),(hex(i.address),i.mnemonic,op.size)
        return f'_mm_set_ss(f({get(i,op)}))' if op.size==4 else f'v(s.memory,{addr(i,op)})'
    def xf(i,op):
        if op.type!=3:return get(i,op)
        assert op.size in (4,8,10),(hex(i.address),i.mnemonic,op.size)
        if op.size==10:return f'native_extended_load(s.memory,{addr(i,op)})'
        if op.size==8:
            return f'static_cast<long double>(std::bit_cast<double>(native_read64(s.memory,{addr(i,op)})))'
        return f'ext(f({get(i,op)}))'
    if extra_instruction_factory:
        assert extra_instruction is None
        extra_instruction=extra_instruction_factory(get=get,put=put,addr=addr,xf=xf)
    def emit(i):
        op=list(i.operands);mn=i.mnemonic;p=i.address;next=p+i.size
        if extra_instruction:
            extended=extra_instruction(i)
            if extended is not None:return extended
        if mn=='nop':return ';'
        if mn=='xchg':
            # The original CRT stack probe swaps ESP/EAX. Register XCHG
            # reads both old operands and preserves every status flag.
            assert len(op)==2 and all(q.type==1 and q.size==4 for q in op)
            assert all(name(i,q) in ('eax','ecx','edx','ebx','esp','ebp','esi','edi') for q in op)
            return ('{const auto left='+get(i,op[0])+';const auto right='+get(i,op[1])+';'
                    +put(i,op[0],'right')+put(i,op[1],'left')+'}')
        if mn=='movq':
            assert all(q.size==8 for q in op)
            value=f'native_read64(s.memory,{addr(i,op[1])})' if op[1].type==3 else get(i,op[1])
            if op[0].type==3:return f'w(s.memory,s.observe,0x{p:x}u,{addr(i,op[0])},8,{value});'
            return put(i,op[0],value)
        if mn=='pxor' and op[0].type==1 and name(i,op[0]).startswith('mm'):
            assert all(q.size==8 for q in op)
            # XOR with itself defines all64 bits even when the incoming MMX
            # register has only partially known lanes from its x87 alias.
            if op[1].type==1 and op[0].reg==op[1].reg:
                return put(i,op[0],'std::uint64_t{0}')
            source=f'native_read64(s.memory,{addr(i,op[1])})' if op[1].type==3 else get(i,op[1])
            return put(i,op[0],f'({get(i,op[0])}^{source})')
        if mn=='movd':
            if op[0].type==1 and name(i,op[0]).startswith('mm'):
                assert op[1].size==4
                return put(i,op[0],f'std::uint64_t({get(i,op[1])})')
            assert op[1].type==1 and name(i,op[1]).startswith('mm') and op[0].size==4
            return put(i,op[0],f's.mmx_low_dword({int(name(i,op[1])[2:])})')
        if mn=='punpcklbw':
            assert op[0].type==1 and name(i,op[0]).startswith('mm')
            # This form consumes only the low four source bytes.
            source=(get(i,op[1]) if op[1].type==3 else
                    f's.mmx_low_dword({int(name(i,op[1])[2:])})')
            assert op[1].type!=3 or op[1].size==4
            return put(i,op[0],f'native_unpack_low_bytes(s.mmx_low_dword({int(name(i,op[0])[2:])}),{source})')
        if mn=='cvtps2pi':
            assert op[0].type==1 and name(i,op[0]).startswith('mm') and op[1].type==1
            return put(i,op[0],f'native_convert_float_pair({get(i,op[1])})')
        if mn=='pshufw':
            assert op[2].type==2 and op[1].type==1 and name(i,op[1]).startswith('mm')
            return put(i,op[0],f'native_shuffle_mmx_words({get(i,op[1])},{op[2].imm}u)')
        if mn in ('psubw','pmulhw'):
            assert op[0].type==1 and name(i,op[0]).startswith('mm')
            source=f'native_read64(s.memory,{addr(i,op[1])})' if op[1].type==3 else get(i,op[1])
            return put(i,op[0],f'native_mmx_word_math({get(i,op[0])},{source},{str(mn=="pmulhw").lower()})')
        if mn in ('psllw','psraw'):
            assert op[0].type==1 and name(i,op[0]).startswith('mm') and op[1].type==2
            return put(i,op[0],f'native_shift_mmx_words({get(i,op[0])},{op[1].imm}u,{str(mn=="psraw").lower()})')
        if mn=='packuswb':
            assert op[0].type==1 and name(i,op[0]).startswith('mm')
            source=f'native_read64(s.memory,{addr(i,op[1])})' if op[1].type==3 else get(i,op[1])
            return put(i,op[0],f'native_pack_mmx_unsigned_bytes({get(i,op[0])},{source})')
        if mn in ('pcmpgtw','paddw','pand'):
            assert op[0].type==1 and name(i,op[0]).startswith('mm')
            assert all(q.size==8 for q in op)
            source=(f'native_read64(s.memory,{addr(i,op[1])})'
                    if op[1].type==3 else get(i,op[1]))
            if mn=='pand':return put(i,op[0],f'({get(i,op[0])}&{source})')
            return put(i,op[0],f'native_mmx_words({get(i,op[0])},{source},{str(mn=="pcmpgtw").lower()})')
        if mn in ('punpcklwd','punpckhwd'):
            assert all(q.type==1 and name(i,q).startswith('mm') for q in op)
            return f's.unpack_mmx_words({int(name(i,op[0])[2:])},{int(name(i,op[1])[2:])},{str(mn=="punpckhwd").lower()});'
        if mn=='psrad':
            assert op[0].type==1 and name(i,op[0]).startswith('mm')
            return f's.shift_mmx_dwords({int(name(i,op[0])[2:])},{get(i,op[1])});'
        if mn=='cvtpi2ps':
            return put(i,op[0],f'native_convert_mmx_dwords({get(i,op[0])},{get(i,op[1])})')
        if mn=='emms':return 's.emms();'
        if mn=='stmxcsr':return put(i,op[0],'_mm_getcsr()')
        if mn=='ldmxcsr':return f'_mm_setcsr({get(i,op[0])});'
        if mn=='wait':return 'asm volatile("fwait");'
        if mn=='sahf':return '{const auto ah=s.gp[0]>>8u;s.flags.cf=ah&1u;s.flags.pf=ah&4u;s.flags.af=ah&16u;s.flags.zf=ah&64u;s.flags.sf=ah&128u;}'
        if mn=='fnstcw':return put(i,op[0],'native_control_word()')
        if mn=='fldcw':return f'native_load_control_word(std::uint16_t({get(i,op[0])}));'
        if mn in ('prefetchnta','prefetcht0'):return ';' # Cache hints; no architectural load or fault.
        if mn=='bsf':
            return '{const auto value='+get(i,op[1])+';s.flags.zf=!value;if(value){'+put(i,op[0],'std::countr_zero(value)')+'}}'
        if mn=='bsr':
            return '{const auto value='+get(i,op[1])+';s.flags.zf=!value;if(value){'+put(i,op[0],'31u-std::countl_zero(value)')+'}}'
        if mn=='adc':
            n=op[0].size
            return ('{const auto a='+get(i,op[0])+',b='+get(i,op[1])+f',mask=Flags::mask({n});'
                    'const auto full=std::uint64_t(a&mask)+(b&mask)+unsigned(s.flags.cf);'
                    'const auto x=std::uint32_t(full)&mask;s.flags.cf=full>mask;'
                    f's.flags.of=((~(a^b)&(a^x))&(1u<<({n}*8u-1u)))!=0;'
                    f's.flags.af=((a^b^x)&16u)!=0;s.flags.result(x,{n});'+put(i,op[0],'x')+'}')
        if mn=='lea':return put(i,op[0],addr(i,op[1]))
        if mn in ('mov','movzx','movsx'):
            value=get(i,op[1])
            if mn=='movsx':value=f'sign_extend({value},{op[1].size})'
            return put(i,op[0],value)
        if mn=='movaps':
            if op[0].type==3:return f'vw(s.memory,s.observe,0x{p:x}u,{addr(i,op[0])},{xv(i,op[1])});'
            return put(i,op[0],xv(i,op[1]))
        if mn in ('movlps','movhps'):
            offset=0 if mn=='movlps' else 8
            if op[0].type==3:
                return f'native_store_half(s,0x{p:x}u,{addr(i,op[0])},{get(i,op[1])},{offset});'
            assert op[1].type==3 and op[1].size==8
            return put(i,op[0],f'native_load_half(s.memory,{addr(i,op[1])},{get(i,op[0])},{offset})')
        if mn=='movss':
            if op[0].type==3:return f'w(s.memory,s.observe,0x{p:x}u,{addr(i,op[0])},4,u(_mm_cvtss_f32({get(i,op[1])})));'
            if op[1].type==3:return put(i,op[0],f'_mm_set_ss(f({get(i,op[1])}))')
            return put(i,op[0],f'_mm_move_ss({get(i,op[0])},{get(i,op[1])})')
        if mn in ('movhlps','movlhps'):
            intrinsic='_mm_movehl_ps' if mn=='movhlps' else '_mm_movelh_ps'
            return put(i,op[0],f'{intrinsic}({get(i,op[0])},{get(i,op[1])})')
        if mn=='cmpneqss':
            return put(i,op[0],f'_mm_cmpneq_ss({get(i,op[0])},{xv(i,op[1])})')
        if mn=='cmpltss':
            return put(i,op[0],f'_mm_cmplt_ss({get(i,op[0])},{xv(i,op[1])})')
        if mn in ('addps','subps','mulps','addss','subss','mulss','xorps','andps','maxps','minps','cmpltps','cmpleps','divss'):
            intrinsic={'addps':'_mm_add_ps','subps':'_mm_sub_ps','mulps':'_mm_mul_ps','addss':'_mm_add_ss','subss':'_mm_sub_ss','mulss':'_mm_mul_ss','xorps':'_mm_xor_ps','andps':'_mm_and_ps','maxps':'_mm_max_ps','minps':'_mm_min_ps','cmpltps':'_mm_cmplt_ps','cmpleps':'_mm_cmple_ps','divss':'_mm_div_ss'}[mn]
            return put(i,op[0],f'{intrinsic}({get(i,op[0])},{xv(i,op[1])})')
        if mn=='cvtsi2ss':return put(i,op[0],f'_mm_cvtsi32_ss({get(i,op[0])},si({get(i,op[1])}))')
        if mn=='cvttss2si':return put(i,op[0],f'std::uint32_t(_mm_cvttss_si32({xv(i,op[1])}))')
        if mn=='movmskps':return put(i,op[0],f'std::uint32_t(_mm_movemask_ps({get(i,op[1])}))')
        if mn=='sqrtss':return put(i,op[0],f'_mm_move_ss({get(i,op[0])},_mm_sqrt_ss({xv(i,op[1])}))')
        if mn=='rsqrtss':
            return put(i,op[0],f'_mm_move_ss({get(i,op[0])},_mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(source_estimate(s,u(_mm_cvtss_f32({xv(i,op[1])})))))))')
        if mn=='rsqrtps':return put(i,op[0],f'native_estimate_vector(s,{xv(i,op[1])})')
        if mn=='rcpss':
            # Explicit native CPU estimate policy, like the retained owner's
            # RSQRTSS binding. Xbox estimate-bit equivalence is not inferred.
            return put(i,op[0],f'_mm_move_ss({get(i,op[0])},_mm_rcp_ss({xv(i,op[1])}))')
        if mn=='shufps':return put(i,op[0],f'_mm_shuffle_ps({get(i,op[0])},{get(i,op[1])},{op[2].imm})')
        if mn in ('add','sub','cmp','test','xor','and','or','sbb'):
            x,y=get(i,op[0]),get(i,op[1]);n=op[0].size
            if mn=='sbb':value=f's.flags.borrow({x},{y},{n})'
            elif mn in ('add','sub','cmp'):value=f's.flags.{"plus" if mn=="add" else "minus"}({x},{y},{n})'
            else:value=f's.flags.logic(({x}){ {"test":"&","and":"&","xor":"^","or":"|"}[mn]}({y}),{n})'
            return value+';' if mn in ('cmp','test') else put(i,op[0],value)
        if mn in ('inc','dec'):return put(i,op[0],f's.flags.increment({get(i,op[0])},{op[0].size},{str(mn=="dec").lower()})')
        if mn=='shl':return put(i,op[0],f's.flags.shift({get(i,op[0])},{get(i,op[1])},{op[0].size})')
        if mn in ('shld','shrd'):
            assert op[0].size==op[1].size==4
            left=mn=='shld'
            value='(a<<count)|(b>>(32u-count))' if left else '(a>>count)|(b<<(32u-count))'
            carry='(a>>(32u-count))&1u' if left else '(a>>(count-1u))&1u'
            overflow='((x>>31u)!=s.flags.cf)' if left else '((a^x)>>31u)!=0'
            return ('{const auto a='+get(i,op[0])+',b='+get(i,op[1])+';const auto count=('+get(i,op[2])+')&31u;'
                'if(count){const auto x='+value+';s.flags.cf='+carry+';if(count==1)s.flags.of='+overflow+';'
                's.flags.af=false;s.flags.result(x,4);'+put(i,op[0],'x')+'}}')
        if mn in ('shr','sar'):return put(i,op[0],f's.flags.right({get(i,op[0])},{get(i,op[1])},{op[0].size},{str(mn=="sar").lower()})')
        if mn=='rol':
            # The original CRT classifier uses ROL CH,1. This retained
            # count-one form changes only CF/OF; SZP and AF stay unchanged.
            assert op[1].type==2 and op[1].imm==1 and op[0].size in (1,2,4)
            width=op[0].size*8
            return ('{const auto x='+get(i,op[0])+f';const auto result=((x<<1u)|(x>>{width-1}u))&0x{(1<<width)-1:x}u;'
                f's.flags.cf=(x>>{width-1}u)&1u;s.flags.of=((result>>{width-1}u)&1u)!=s.flags.cf;'
                +put(i,op[0],'result')+'}')
        if mn=='rcr':
            width=op[0].size*8
            return ('{auto x='+get(i,op[0])+f';auto count=({get(i,op[1])}&31u)%{width+1}u;'
                f'if(count){{const auto original_count=count;while(count--){{const auto carry=x&1u;'
                f'x=(x>>1u)|(std::uint32_t(s.flags.cf)<<{width-1}u);s.flags.cf=carry;}}'
                f'if(original_count==1)s.flags.of=((x>>{width-1}u)^(x>>{width-2}u))&1u;'
                +put(i,op[0],'x')+'}}')
        if mn=='neg':return put(i,op[0],f's.flags.minus(0,{get(i,op[0])},{op[0].size})')
        if mn=='not':return put(i,op[0],f'~({get(i,op[0])})')
        if mn=='mul':
            assert op[0].size==4
            return '{const auto x=std::uint64_t(s.gp[0])*'+get(i,op[0])+';s.gp[0]=std::uint32_t(x);s.gp[2]=std::uint32_t(x>>32u);s.flags.cf=s.flags.of=s.gp[2]!=0;}'
        if mn=='imul' and len(op)==1:
            # F6 /5 multiplies signed AL into AX and preserves EDX and the
            # upper EAX word. The DSP decoder consumes AL, so a returned-byte
            # comparison alone can miss a wrong 32-bit register side effect.
            if op[0].size==1:
                return ('{const auto x=std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(s.gp[0])))*'
                    f'std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t({get(i,op[0])})));'
                    's.set(0,std::uint32_t(x),2,0);s.flags.cf=s.flags.of=x!='
                    'std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x)));}')
            # Other widths require their own original-instruction controls;
            # never silently widen a not-yet-supported source operation.
            assert op[0].size==4
            return f'{{const auto x=std::int64_t(si(s.gp[0]))*si({get(i,op[0])});s.gp[0]=std::uint32_t(x);s.gp[2]=std::uint32_t(std::uint64_t(x)>>32u);s.flags.cf=s.flags.of=x!=std::int64_t(si(s.gp[0]));}}'
        if mn=='imul':return put(i,op[0],f's.flags.product({get(i,op[-2])},{get(i,op[-1])})')
        if mn in ('div','idiv'):return f's.quotient({get(i,op[0])},{str(mn=="idiv").lower()});'
        if mn=='cdq':return 's.gp[2]=si(s.gp[0])<0?0xffffffffu:0u;'
        if mn=='push':return f's.push(0x{p:x}u,{get(i,op[0])});'
        if mn=='pop':return put(i,op[0],'s.pop()')
        if mn=='leave':return 's.gp[4]=s.gp[5];s.gp[5]=s.pop();'
        if mn=='std':return 's.other_flags|=1024u;'
        if mn=='cld':return 's.other_flags&=~1024u;'
        if mn=='ret':return f's.pop();s.gp[4]+={op[0].imm if op else 0}u;return;'
        if mn=='rdtsc':return 'if(!s.services.timestamp_counter)throw std::runtime_error("Required original contact RDTSC owner unavailable");{const auto x=s.services.timestamp_counter();s.gp[0]=std::uint32_t(x);s.gp[2]=std::uint32_t(x>>32u);}'
        if mn=='repne scasb':
            return f'while(s.gp[1]){{s.flags.minus(s.reg(0,1,0),r(s.memory,s.gp[7],1),1);const auto delta=(s.other_flags&1024u)?0xffffffffu:1u;s.gp[7]+=delta;--s.gp[1];if(s.flags.zf)break;if(s.services.instruction)s.services.instruction(0x{p:x}u);}}'
        if mn in ('rep stosd','rep stosw','rep stosb'):
            width={'rep stosd':4,'rep stosw':2,'rep stosb':1}[mn]
            return f'while(s.gp[1]){{w(s.memory,s.observe,0x{p:x}u,s.gp[7],{width},s.gp[0]);const auto delta=(s.other_flags&1024u)?{0x100000000-width}u:{width}u;s.gp[7]+=delta;--s.gp[1];if(s.services.instruction)s.services.instruction(0x{p:x}u);}}'
        if mn in ('stosd','stosw','stosb'):
            width={'stosd':4,'stosw':2,'stosb':1}[mn]
            return f'{{w(s.memory,s.observe,0x{p:x}u,s.gp[7],{width},s.gp[0]);const auto delta=(s.other_flags&1024u)?{0x100000000-width}u:{width}u;s.gp[7]+=delta;}}'
        if mn in ('rep movsd','rep movsb'):
            width=4 if mn=='rep movsd' else 1
            return f'while(s.gp[1]){{const auto x=r(s.memory,s.gp[6],{width});w(s.memory,s.observe,0x{p:x}u,s.gp[7],{width},x);const auto delta=(s.other_flags&1024u)?{0x100000000-width}u:{width}u;s.gp[6]+=delta;s.gp[7]+=delta;--s.gp[1];if(s.services.instruction)s.services.instruction(0x{p:x}u);}}'
        if mn in ('movsd','movsw','movsb'):
            assert len(op)==2 and all(v.type==3 for v in op)
            width={'movsd':4,'movsw':2,'movsb':1}[mn]
            return f'{{const auto x=r(s.memory,s.gp[6],{width});w(s.memory,s.observe,0x{p:x}u,s.gp[7],{width},x);const auto delta=(s.other_flags&1024u)?{0x100000000-width}u:{width}u;s.gp[6]+=delta;s.gp[7]+=delta;}}'
        if mn in ('repe cmpsd','repe cmpsw','repe cmpsb'):
            width={'repe cmpsd':4,'repe cmpsw':2,'repe cmpsb':1}[mn]
            return f'while(s.gp[1]){{s.flags.minus(r(s.memory,s.gp[6],{width}),r(s.memory,s.gp[7],{width}),{width});const auto delta=(s.other_flags&1024u)?{0x100000000-width}u:{width}u;s.gp[6]+=delta;s.gp[7]+=delta;--s.gp[1];if(!s.flags.zf)break;if(s.services.instruction)s.services.instruction(0x{p:x}u);}}'
        if mn in ('comiss','ucomiss'):return f's.flags.scalar_compare({get(i,op[0])},{xv(i,op[1])},{str(mn=="ucomiss").lower()});'
        if mn=='lahf':return 's.set(0,s.flags.bits()|2u,1,8);'
        if mn=='xlatb':return 's.set(0,r(s.memory,s.gp[3]+s.reg(0,1),1),1);'
        if mn.startswith('set'):
            condition={'e':'s.flags.zf','ne':'!s.flags.zf',
                'g':'!s.flags.zf&&(s.flags.sf==s.flags.of)',
                'ge':'s.flags.sf==s.flags.of','l':'s.flags.sf!=s.flags.of',
                'le':'s.flags.zf||(s.flags.sf!=s.flags.of)',
                'a':'!s.flags.cf&&!s.flags.zf','ae':'!s.flags.cf',
                'b':'s.flags.cf','be':'s.flags.cf||s.flags.zf',
                's':'s.flags.sf','ns':'!s.flags.sf','o':'s.flags.of',
                'no':'!s.flags.of','p':'s.flags.pf','np':'!s.flags.pf'}[mn[3:]]
            return put(i,op[0],condition)
        if mn.startswith('cmov'):
            condition={'e':'s.flags.zf','ne':'!s.flags.zf',
                'g':'!s.flags.zf&&(s.flags.sf==s.flags.of)',
                'ge':'s.flags.sf==s.flags.of','l':'s.flags.sf!=s.flags.of',
                'le':'s.flags.zf||(s.flags.sf!=s.flags.of)',
                'a':'!s.flags.cf&&!s.flags.zf','ae':'!s.flags.cf',
                'b':'s.flags.cf','be':'s.flags.cf||s.flags.zf',
                's':'s.flags.sf','ns':'!s.flags.sf','o':'s.flags.of',
                'no':'!s.flags.of','p':'s.flags.pf','np':'!s.flags.pf'}[mn[4:]]
            # CMOV reads the source even when the condition is false.
            return '{const auto x='+get(i,op[1])+';if('+condition+'){'+put(i,op[0],'x')+'}}'
        if mn=='call':
            used_addresses.add(next)
            if p in (0x10098f,0x100a19,0x100c1c,0x101fd1,0x179520):
                assert op[0].type==2 and op[0].imm==0x178e30
                return (f'{{const auto observed=source_begin_projectile_contact_effect_tu15(s.memory,s.gp[5],s.gp[4],0x{p:x}u);'
                    f's.push(0x{p:x}u,{imm(next)});s.required(0x{p:x}u,{get(i,op[0])},false);'
                    'if(observed)source_complete_projectile_contact_effect_tu15(s.memory,*observed,s.gp[0]);}')
            if p==0x1d94ce:
                # Keep the actual point-impulse ABI observable after this
                # virtual target becomes internal. The live owner executes
                # the complete selected callee and can retain read-only
                # pre/post motion bytes for original-code comparisons.
                assert i.bytes.hex()=='ff5060'
                target=get(i,op[0]);externals[f'{p:08x}']=dict(target=i.op_str,full_guest_abi=True)
                return '{const auto target='+target+f';s.push(0x{p:x}u,{imm(next)});s.required(0x{p:x}u,target,false);'+'}'
            if p in (0xd1fbf,0x101db8,0x183e17,0x18cefc,0x10517f,0x107c40,0x17db3b,0x17db6d,0x1185f3,0xd5506,0x1714ac,0x179063,
                     0x182b17,0x182b26,0xbe892,0xbe941,0xb959c,0xb9757,0xba295,0x10f8b6,0x11dd5a,
                     0xbb808,0xecb2b,0xed006,0xee80e,0xf0bca,0x1dc29f,0x16b1ad,0x16b78b,0x16940b,0x16b7f5,
                     0xc100f,0xc3810,0xc2135,0xc2353):
                # Preserve native publication even when the complete callee
                # becomes internal to this composition. The required owner
                # observes the real ABI and runs the original callee itself.
                # 182B17/182B26 are 181DA0's decal bitmap residency queries:
                # an MCC World substitutes its projected 116-byte frame row.
                # BE892/BE941 are BE850's node rebuild calls (BF0C0/BFF20),
                # and every BF050 caller except its own child recursion (B959C,
                # B9757, BA295, 10F8B6, 11DD5A, BB808, ECB2B, ED006, EE80E,
                # F0BCA, 1DC29F): the live World runs the native object
                # factory owners. 16B1AD/16B78B/16940B (16AD45) and 16B7F5
                # (169863) run the native first-person rebuild and state.
                # C100F/C3810/C2135 (C4D30) and C2353 (C2CB0) run the light
                # natives (tools/regenerate_light_caller_boundaries_tu15.py).
                expected={0xd1fbf:0xd13d0,0x101db8:0x178e30,0x183e17:0x439c0,0x18cefc:0x223b20,
                          0x10517f:0x108a70,0x107c40:0x108a70,0x17db3b:0xc2380,0x17db6d:0xc2380,
                          0x1185f3:0x13a030,0xd5506:0x13a030,0x1714ac:0x3bca0,0x179063:0x17c6e0,
                          0x182b17:0x12f800,0x182b26:0x12f910,0xbe892:0xbf0c0,0xbe941:0xbff20,
                          0xb959c:0xbf050,0xb9757:0xbf050,0xba295:0xbf050,0x10f8b6:0xbf050,0x11dd5a:0xbf050,
                          0xbb808:0xbf050,0xecb2b:0xbf050,0xed006:0xbf050,0xee80e:0xbf050,0xf0bca:0xbf050,0x1dc29f:0xbf050,
                          0x16b1ad:0x16ad45,0x16b78b:0x16ad45,0x16940b:0x16ad45,0x16b7f5:0x169863,
                          0xc100f:0xc4d30,0xc3810:0xc4d30,0xc2135:0xc4d30,0xc2353:0xc2cb0}[p]
                assert op[0].type==2 and op[0].imm==expected
                target=get(i,op[0]);externals[f'{p:08x}']=dict(target=i.op_str,full_guest_abi=True)
                return f's.push(0x{p:x}u,{imm(next)});s.required(0x{p:x}u,{target},false);'
            if op[0].type==2 and addresses.get(op[0].imm)==0x15ddc0:
                # Publish the actual winner/NONE ABI even when this complete
                # round-end body is also local to the generated composition.
                # The live required owner runs it and observes its real return.
                target=get(i,op[0]);externals[f'{p:08x}']=dict(target=i.op_str,full_guest_abi=True)
                return f's.push(0x{p:x}u,{imm(next)});s.required(0x{p:x}u,{target},false);'
            if op[0].type==2 and addresses.get(op[0].imm) in (0x1a8740,0x1a87a0):
                # A completed native multiplayer event is also consumed by
                # remote presentation. Preserve this real CALL boundary when
                # the full callee is internal; the live owner executes the
                # original body and observes its unchanged event exactly once.
                target=get(i,op[0]);externals[f'{p:08x}']=dict(target=i.op_str,full_guest_abi=True)
                return f's.push(0x{p:x}u,{imm(next)});s.required(0x{p:x}u,{target},false);'
            if op[0].type==2 and op[0].imm in ENTRIES:
                return f's.push(0x{p:x}u,{imm(next)});run_{op[0].imm:x}(s);'
            target=get(i,op[0]);externals[f'{p:08x}']=dict(target=i.op_str,full_guest_abi=True)
            return '{const auto target='+target+f';s.push(0x{p:x}u,{imm(next)});dispatch(s,target,0x{p:x}u,false);'+'}'
        if mn=='jmp' and op[0].type==2:
            target=op[0].imm
            if target in current_sites:return f'goto L{target:x};'
            if target in ENTRIES:return f'run_{target:x}(s);return;'
            externals[f'{p:08x}']=dict(target=i.op_str,tail=True,full_guest_abi=True)
            return f'dispatch(s,{imm(target)},0x{p:x}u,true);return;'
        if mn.startswith('j') and mn!='jmp':
            condition={'je':'s.flags.zf','jne':'!s.flags.zf','jp':'s.flags.pf','ja':'!s.flags.cf&&!s.flags.zf',
                'jle':'s.flags.zf||(s.flags.sf!=s.flags.of)','jl':'s.flags.sf!=s.flags.of',
                'jge':'s.flags.sf==s.flags.of','js':'s.flags.sf','jns':'!s.flags.sf','jnp':'!s.flags.pf','jg':'!s.flags.zf&&(s.flags.sf==s.flags.of)','jbe':'s.flags.cf||s.flags.zf','jae':'!s.flags.cf','jb':'s.flags.cf'}[mn]
            target=op[0].imm
            if target in current_sites:return f'if({condition})goto L{target:x};'
            if target in ENTRIES:return f'if({condition}){{run_{target:x}(s);return;}}'
            externals[f'{p:08x}']=dict(target=i.op_str,tail=True,conditional=True,full_guest_abi=True)
            return f'if({condition}){{dispatch(s,{imm(target)},0x{p:x}u,true);return;}}'
        if mn=='jmp':
            assert op[0].type==3
            table=op[0].mem.disp
            if table not in tables:return f'dispatch(s,{get(i,op[0])},0x{p:x}u,true);return;'
            targets=table_targets(table,old)
            new_targets=table_targets(table,new,True)
            for x,y in zip(targets,new_targets):assert (x==y==0) or instruction_map[x]==y
            branches.update({x:instruction_map[x] for x in targets if x})
            if 0 in targets:branches[0]=0
            return 'switch(canonical_branch('+get(i,op[0])+',s.image)){'+''.join(f'case 0x{x:x}u:goto L{x:x};' if x else f'case 0:s.required(0x{p:x}u,0u,true);return;' for x in sorted(set(targets)))+'default:throw std::runtime_error("Required original solver dispatch target unavailable");}'
        if mn=='fistp':
            if op[0].size==8:
                assert op[0].type==3
                return f'w(s.memory,s.observe,0x{p:x}u,{addr(i,op[0])},8,native_integer_spill64(s.fp.st(0),s.fp.status));s.fp.pop();'
            return put(i,op[0],'integer_spill(s.fp.st(0),s.fp.status)')+'s.fp.pop();'
        if mn=='fild':
            if op[0].size==8:
                assert op[0].type==3
                return f's.fp.push(static_cast<long double>(std::bit_cast<std::int64_t>(native_read64(s.memory,{addr(i,op[0])}))));s.fp.status&=~0x200u;'
            return f's.fp.push(static_cast<long double>(si({get(i,op[0])})));s.fp.status&=~0x200u;'
        if mn=='fimul':
            assert len(op)==1 and op[0].type==3 and op[0].size==4
            return ('{std::uint16_t status;s.fp.st(0)=native_integer_multiply(s.fp.st(0),'
                f'si({get(i,op[0])}),status);s.fp.status=(s.fp.status&~0x200u)|(status&0x23fu);}}')
        if mn=='fchs':return 's.fp.st(0)=-s.fp.st(0);s.fp.status&=~0x200u;'
        if mn in ('fldz','fld1'):return f's.fp.push({"0.L" if mn=="fldz" else "1.L"});s.fp.status&=~0x200u;'
        if mn=='fld':return f's.fp.push({xf(i,op[0])});s.fp.status&=~0x200u;'
        if mn in ('fst','fstp'):
            value='s.fp.st(0)'
            if op[0].type==3 and op[0].size==8:
                return f'w(s.memory,s.observe,0x{p:x}u,{addr(i,op[0])},8,native_double_spill({value},s.fp.status));'+('s.fp.pop();' if mn=='fstp' else '')
            if op[0].type==3:
                assert op[0].size==4
                value=f'native_single_spill({value},s.fp.status)'
            # Register stores do not round and clear C1. Memory stores above
            # retain their actual rounding result instead.
            return put(i,op[0],value)+('s.fp.status&=~0x200u;' if op[0].type==1 else '')+('s.fp.pop();' if mn=='fstp' else '')
        if mn=='fxch':
            # Capstone includes implicit ST(0) before the encoded ST(i).
            assert len(op)==2 and name(i,op[0])=='st(0)'
            return f'std::swap(s.fp.st(0),{get(i,op[1])});s.fp.status&=~0x200u;'
        if mn=='fcompi':return f's.compare_and_pop({get(i,op[0])});'
        if mn=='fucompi':return f's.unordered_compare_and_pop({get(i,op[0])});'
        if mn=='fldpi':return 's.fp.push(native_fldpi());s.fp.status&=~0x200u;'
        if mn=='fldl2e':return 's.fp.push(native_fldl2e());s.fp.status&=~0x200u;'
        if mn=='fldlg2':return 's.fp.push(native_fldlg2());s.fp.status&=~0x200u;'
        if mn=='fnstsw':return put(i,op[0],'s.fp.word()')
        if mn=='fxam':
            # FXAM also reads the sign of an empty physical register. That
            # dead register value is outside the retained logical ABI.
            return ('if(!s.fp.count)throw std::runtime_error("Required original TU1.5 FXAM empty physical register owner unavailable");'
                's.fp.status=(s.fp.status&~0x4700u)|native_fxam(s.fp.st(0));')
        if mn in ('fcom','fcomp','fcompp','fucompp'):
            value='s.fp.st(1)' if mn in ('fcompp','fucompp') else xf(i,op[0])
            return f's.fp.comparison({value},{ {"fcom":0,"fcomp":1,"fcompp":2,"fucompp":2}[mn]});'
        if mn=='fabs':return 's.fp.st(0)=std::fabs(s.fp.st(0));s.fp.status&=~0x200u;'
        if mn=='fsqrt':return 's.fp.st(0)=root(s.fp.st(0));'
        if mn=='fpatan':return 's.fp.st(1)=native_fpatan(s.fp.st(1),s.fp.st(0));s.fp.pop();'
        if mn=='fptan':
            return '{std::uint16_t status;s.fp.st(0)=native_fptan(s.fp.st(0),status);if(!(status&0x400u))s.fp.push(1.L);s.fp.status=(s.fp.status&~0x600u)|(status&0x600u);}'
        if mn=='fyl2x':return '{std::uint16_t status;s.fp.st(1)=native_fyl2x(s.fp.st(1),s.fp.st(0),status);s.fp.pop();s.fp.status=(s.fp.status&~0x200u)|(status&0x200u);}'
        if mn=='f2xm1':return '{std::uint16_t status;s.fp.st(0)=native_f2xm1(s.fp.st(0),status);s.fp.status=(s.fp.status&~0x200u)|(status&0x200u);}'
        if mn=='fscale':return '{std::uint16_t status;s.fp.st(0)=native_fscale(s.fp.st(0),s.fp.st(1),status);s.fp.status=(s.fp.status&~0x200u)|(status&0x200u);}'
        if mn in ('fnsave','frstor'):
            # The ABI retains live logical registers, TOP, SW and CW, but not
            # FIP/FDP or dead physical register bytes. Never serialize a host
            # environment as if it were that missing original CPU state.
            # Keep this path explicitly unavailable until that owner exists.
            return f'throw std::runtime_error("Required original TU1.5 {mn.upper()} full x87 environment owner unavailable at {p:08x}");'
        if mn=='frndint':return '{std::uint16_t status;s.fp.st(0)=native_frndint(s.fp.st(0),status);s.fp.status=(s.fp.status&~0x200u)|(status&0x200u);}'
        if mn in ('fsin','fcos'):
            return '{std::uint16_t status;s.fp.st(0)=native_'+mn+'(s.fp.st(0),status);s.fp.status=(s.fp.status&~0x600u)|(status&0x600u);}'
        if p==0x21f65e:
            # Capstone's Intel spelling for DE F9 is FDIVP. The native
            # helper uses GAS's AT&T spelling for that same pop division.
            assert i.bytes.hex()=='def9' and mn=='fdivp'
            return '{std::uint16_t actual;s.fp.st(1)=native_sound_duration_divide(s.fp.st(1),s.fp.st(0),actual);s.fp.status=(s.fp.status&~0x200u)|(actual&0x200u);}s.fp.pop();'
        if mn in ('fadd','fmul','fsub','fsubr','fdiv','fdivr','fdivp','fdivrp','fsubp','fsubrp','fmulp','faddp'):
            operation='add' if 'add' in mn else 'mul' if 'mul' in mn else 'sub' if 'sub' in mn else 'divide'
            popping=mn.endswith('p');reverse=mn in ('fdivr','fdivrp','fsubr','fsubrp')
            if not popping and len(op)==2:
                # DC register forms write ST(i), preserving ST(0). Source
                #134A08/134A0A multiply separate packed-color lanes this way.
                assert all(q.type==1 and name(i,q).startswith('st(') for q in op)
                x,y=get(i,op[0]),get(i,op[1])
                if reverse:x,y=y,x
                return put(i,op[0],f'{operation}({x},{y})')
            x,y=(get(i,op[0]),'s.fp.st(0)') if popping else ('s.fp.st(0)',xf(i,op[0]))
            if reverse:x,y=y,x
            value=f'{operation}({x},{y})'
            return (put(i,op[0],value)+'s.fp.pop();') if popping else 's.fp.st(0)='+value+';'
        raise AssertionError((hex(p),mn,i.op_str))
    tables={q['disc']:q for row in paired['routines'] for q in row['tables']}
    def table_targets(table,image,later=False):
        row=tables[table]
        indices=row.get('indices',list(range(row.get('count',0))))
        base=addresses[table] if later else table
        return tuple(struct.unpack('<I',image.read(base+index*4,4))[0] for index in indices)
    bodies=[]
    for entry in ENTRIES:
        sites=paired['body_sites'][f'{entry:08x}'] if complete_listings else _trace(code,entry,set(ENTRIES)).code
        ins=[code.at(p) for p in sorted(sites)]
        current_sites={i.address for i in ins}
        targets={i.operands[0].imm for i in ins if i.mnemonic.startswith('j') and i.operands[0].type==2}
        for i in ins:
            if i.mnemonic=='jmp' and i.operands[0].type==3:
                table=i.operands[0].mem.disp
                if table not in tables:continue
                targets.update(table_targets(table,old))
        lines=[f'static void run_{entry:x}(WorldState &s) {{']
        if entry==0x3ddc0:
            lines.append('if(source_has_presented_model_pose_tu15(s.memory))source_validate_presented_model_frame_tu15(s.memory,r(s.memory,s.gp[4]+4u,4),r(s.memory,0x4c6854u,4));')
        if entry==0xd91d0:
            lines.append('SourcePhysicsEntryObservation area_diagnostic(s.memory,0xd91d0u,[&]{return s.save();});')
        if entry==0xd9a30:
            lines.append('SourcePhysicsEntryObservation object_damage_diagnostic(s.memory,0xd9a30u,[&]{return s.save();});')
        if entry==0x21f590:
            assert hashlib.sha256(b''.join(bytes(i.bytes) for i in ins)).hexdigest()== \
                '6cab0fba83a56a36f6f934ef61eb96eb2105140cee8ac5c9039574ed918810f7'
            lines.append('// The original signed indices address fixed 3/3/5 operand arrays.\n// Extended MCC formats need an authenticated timing owner; truthful PCM\n// playback duration alone does not prove original TU1.5 gameplay timing.\nif(r(s.memory,s.gp[6]+3u,1)>2u || r(s.memory,s.gp[6]+4u,1)>2u ||\n   r(s.memory,s.gp[6]+5u,1)>4u)\n    throw MccSoundLayoutRequirement(MccSoundLayoutNeed::NativeCodecDuration,\n        "Extended MCC sound duration requires an authenticated native timing owner");\n')
        if entry==0xbaf10:
            lines.append('SourceObjectAttachmentScopeTu15 attachment_scope(s.memory);')
        if entry==0xfdeb0:
            lines.append('SourceProjectileUpdateScope projectile_scope(s.memory,r(s.memory,s.gp[4]+4u,4));')
        if entry==0x1d5320:
            lines.append('SourceWeaponAnimationQueryScopeTu15 weapon_query_scope(s.memory,r(s.memory,s.gp[4],4),s.gp[0]);')
        if entry==0x1d3d30:
            lines.append('SourceWeaponAnimationQueryScopeTu15 weapon_query_scope(s.memory,r(s.memory,s.gp[4],4),r(s.memory,s.gp[4]+8u,4));')
        if entry==0x116570:
            lines.append('SourceWeaponAnimationQueryScopeTu15 weapon_body_request_scope(s.memory,r(s.memory,s.gp[4],4),r(s.memory,s.gp[4]+8u,4));')
        if entry==0x16b736:
            lines.append('SourceFirstPersonActionObserverTu15::entry(s.memory,s.save(),s.services);')
        from object_function_symbols_tu15 import OBJECT_FUNCTION_SYMBOLS
        for i in ins:
            translated=emit(i);lowered[f'{i.address:08x}']=dict(mnemonic=i.mnemonic,source_bytes=i.bytes.hex())
            if i.address in OBJECT_FUNCTION_SYMBOLS:
                # Compare the same named input in this World's immutable
                # Cache namespace, including two folded SUB distances. Keep
                # the complete original callback, flags, state and returns.
                symbol=OBJECT_FUNCTION_SYMBOLS[i.address][0]
                assert i.mnemonic in ('cmp','sub','mov') and i.operands[-1].type==2
                assert i.operands[-1].imm&0xffffffff==symbol
                value=get(i,i.operands[-1]);assert translated.count(value)==1
                translated=translated.replace(value,
                    f'source_object_function_compiled_symbol_tu15(s.memory,0x{i.address:x}u,'+value+')')
            if entry==0x1102a0 and i.address in (0x1102e9,0x110314):
                # Only these two compiled unit-speech names enter the actual
                # World's immutable Cache namespace. The whole original
                # 1E5360 graph lookup, channel and12weight producers stay raw.
                symbol={0x1102e9:0x08000145,0x110314:0x0c00024d}[i.address]
                assert i.mnemonic=='push' and i.operands[0].type==2 and i.operands[0].imm==symbol
                value=get(i,i.operands[0]);assert translated.count(value)==1
                translated=translated.replace(value,
                    f'source_unit_speech_channel_symbol_tu15(s.memory,0x{i.address:x}u,'+value+')')
            if entry==0x17b1f0 and i.address in (0x17b232,0x17b2ec,0x17b35d):
                # Compiled symbol identity is an input namespace, not an
                # authored marker value. Retain the complete original branch,
                # flags and observations while selecting its same named MCC
                # literal from the actual World's immutable Cache lease.
                symbol={0x17b232:0x030000d9,0x17b2ec:0x0700054e,0x17b35d:0x0400054f}[i.address]
                assert i.mnemonic=='cmp' and i.operands[-1].type==2 and i.operands[-1].imm==symbol
                literal=f'selected(0x{symbol:x}u,s.image)'
                if literal not in translated:literal=f'0x{symbol:x}u'
                assert translated.count(literal)==1
                translated=translated.replace(literal,f'source_effect_compiled_symbol_tu15(s.memory,{literal})')
            if entry==0x100e70 and i.address in (0x100ea4,0x100eb0,0x100eb7,0x100f04,0x100f0b):
                # Complete original projectile builtin callback. Compare the
                # same named Cache symbol; preserve all source arithmetic,
                # authored inputs, aliases and callback return paths.
                symbol={0x100ea4:0x0f000563,0x100eb0:0x06000564,0x100eb7:0x0e000562,
                        0x100f04:0x11000566,0x100f0b:0x12000565}[i.address]
                assert i.mnemonic=='cmp' and i.operands[-1].type==2 and i.operands[-1].imm==symbol
                value=get(i,i.operands[-1]);assert translated.count(value)==1
                translated=translated.replace(value,
                    f'source_projectile_function_symbol_tu15(s.memory,0x{i.address:x}u,'+value+')')
            if entry==0x101bc0 and i.address in (0x101cad,0x101cc5):
                # Complete original explosion request construction: adapt only
                # the two compiled seed names through this World's Cache lease.
                # Coordinates, direction, count, allocation and tags stay raw.
                symbol=0x0700054c if i.address==0x101cad else 0x08000550
                assert i.mnemonic=='mov' and i.operands[-1].type==2 and i.operands[-1].imm==symbol
                value=get(i,i.operands[-1]);assert translated.count(value)==1
                translated=translated.replace(value,
                    f'source_projectile_explosion_location_symbol_tu15(s.memory,0x{i.address:x}u,'+value+')')
            if i.address in (0x15cbc2,0x15ccb9,0x15ccce):
                # These three original stores publish compiled gauss or
                # multiplayer names. The immutable MCC Cache lease supplies
                # their same named identifiers; authored values stay untouched.
                symbol=0x05000694 if i.address==0x15cbc2 else 0x0b00078b
                assert i.mnemonic=='mov' and i.operands[-1].type==2 and i.operands[-1].imm==symbol
                literal=f'0x{symbol:x}u'
                assert translated.count(literal)==1
                translated=translated.replace(literal,
                    f'source_vehicle_compiled_symbol_tu15(s.memory,0x{i.address:x}u,{literal})')
            if entry==0x16b31b and i.address==0x16b3f1:
                # The three complete melee callers pass compiled activities
                # into this graph query. Preserve their canonical stack input
                # and action state; adapt only this pushed lookup key after
                # the World's actual Cache has qualified the named namespace.
                assert i.bytes.hex()=='ff7508'
                value=get(i,i.operands[0])
                assert translated.count(value)==1
                translated=translated.replace(value,
                    'source_weapon_animation_query_symbol_tu15(s.memory,r(s.memory,s.gp[5]+4u,4),'+value+')')
            if ((entry==0x1123b0 and i.address==0x112401) or
                (entry==0x112420 and i.address==0x1125db)):
                # Canonical dual must survive1D45A0's semantic exception.
                # Qualify only these early equip availability searches; the
                # setter's1124E8 scope is bound at the1D5320 entry above.
                target=0x1d46a0 if i.address==0x112401 else 0x1d34e0
                assert i.mnemonic=='call' and i.operands[0].type==2 and i.operands[0].imm==target
                key='r(s.memory,s.gp[4]+4u,4)' if i.address==0x112401 else 's.gp[1]'
                translated=('{SourceWeaponAnimationQueryScopeTu15 body_equip_lookup_scope(s.memory,'+
                    f'0x{i.address+i.size:x}u,'+key+');'+translated+'}')
            if entry==0x115af0 and i.address in (
                    0x115ccf,0x115ce8,0x115d0c,0x115d2a,0x115d68,0x115d83,
                    0x115cd4,0x115ced,0x115d11,0x115d2f):
                # This owner retains canonical class/flags and stores the
                # returned packed overlays for114750's actual body sampler.
                # Qualify only copied lookup operands, including EBX after
                # the original115CB8 dual-class comparison.
                assert i.mnemonic=='mov'
                if i.address==0x115cd4:assert i.bytes.hex()=='8bcb'
                else:
                    expected=(0x0b00054a if i.address in (0x115ccf,0x115ce8) else
                        0x0400054b if i.address in (0x115ced,0x115d11,0x115d2f) else 0x0400060b)
                    assert i.operands[-1].type==2 and i.operands[-1].imm==expected
                value=get(i,i.operands[-1]);assert translated.count(value)==1
                translated=translated.replace(value,
                    f'source_weapon_animation_body_query_symbol_tu15(s.memory,0x{i.address:x}u,'+value+')')
            if entry==0x1e3420 and i.address==0x1e34a3:
                #1D5320 retains canonical activity/state. Only this copied
                # action-record search key uses its qualified FP query scope.
                assert i.bytes.hex()=='57'
                value=get(i,i.operands[0])
                assert translated.count(value)==1
                translated=translated.replace(value,
                    'source_weapon_animation_scoped_query_symbol_tu15(s.memory,'+value+')')
            if entry==0x2a0100 and i.address==0x2a019a:
                # The FP playback/timing owners retain canonical dual class
                # for original channel flags and override policy. Only this
                # copied class-record search key enters the MCC namespace.
                assert i.bytes.hex()=='51'
                value=get(i,i.operands[0]);assert translated.count(value)==1
                translated=translated.replace(value,
                    'source_weapon_animation_scoped_class_symbol_tu15(s.memory,'+value+')')
            if entry==0x16ad45 and i.address in (0x16b0d1,0x16b0e5,0x16b108,0x16b128):
                #169432's original dual/any class remains in the FP manager
                # and scratch. Only these four cached channel searches may
                # resolve its copied class key against the MCC graph names.
                target=0x1d37d0 if i.address==0x16b0d1 else 0x1d3c80
                assert i.mnemonic=='call' and i.operands[0].type==2 and i.operands[0].imm==target
                translated=('{SourceWeaponAnimationQueryScopeTu15 fp_extra_lookup_scope(s.memory,'+
                    f'0x{i.address+i.size:x}u,s.gp[7]);'+translated+'}')
            if entry==0x116570 and i.address in (0x11664f,0x1166df):
                # The first owner searches an overlay; its failure falls
                # through111B10 to1D5320. Preserve canonical request/state,
                # and qualify only these matching native lookup scopes.
                target=0x1d37d0 if i.address==0x11664f else 0x111b10
                assert i.mnemonic=='call' and i.operands[0].type==2 and i.operands[0].imm==target
                caller=0x116654 if i.address==0x11664f else 0x1166e4
                activity='s.gp[7]' if i.address==0x11664f else 'r(s.memory,s.gp[4]+16u,4)'
                translated=('{SourceWeaponAnimationQueryScopeTu15 weapon_body_lookup_scope(s.memory,'+
                    f'0x{caller:x}u,'+activity+');'+translated+'}')
            if entry==0x1e3f30 and i.address==0x1e3fb3:
                assert i.bytes.hex()=='57'
                value=get(i,i.operands[0]);assert translated.count(value)==1
                translated=translated.replace(value,
                    'source_weapon_animation_scoped_overlay_symbol_tu15(s.memory,'+value+')')
            if route_sound_duration and entry==0x21f6b0 and i.address==0x21f6f3:
                # Original 21F6B0 pushes SampleSize and pitch row, then calls
                # its duration leaf. Live MCC needs its World-owned original
                # timing operands through required_owner.
                assert i.mnemonic=='call' and i.operands[0].type==2 and i.operands[0].imm==0x21f590
                expected=f's.push(0x21f6f3u,{imm(0x21f6f8)});run_21f590(s);'
                assert translated==expected
                translated=(f's.push(0x21f6f3u,{imm(0x21f6f8)});'
                            f'if(s.image==SourcePhysicsContactImage::TitleUpdate15 && s.services.required_owner)'
                            f'{{s.required(0x21f6f3u,{imm(0x21f590)},false);}}'
                            f'else run_21f590(s);')
            if route_sound_promotion and entry==0x223b20 and i.address in (0x223bfe,0x223c98):
                # Both submit paths use the same retained World promotion owner.
                assert i.mnemonic=='call' and i.operands[0].type==2 and i.operands[0].imm==0x1299d0
                frame=f's.push(0x{i.address:x}u,{imm(i.address+i.size)});'
                assert translated==frame+'run_1299d0(s);'
                translated=(frame+'if(s.image==SourcePhysicsContactImage::TitleUpdate15 && s.services.required_owner)'
                            f'{{s.required(0x{i.address:x}u,{imm(0x1299d0)},false);}}else run_1299d0(s);')
            if entry==0xbaf10 and i.address==0xbaf5f:
                translated='attachment_scope.inputs(s.gp[2],s.gp[1],s.gp[5],s.gp[7]);'+translated
            if entry==0xbaf10 and i.address==0xbb1ef:
                assert translated=='s.pop();s.gp[4]+=12u;return;'
                translated='attachment_scope.complete(s.pop());s.gp[4]+=12u;return;'
            label=f'L{i.address:x}: ' if i.address in targets else ''
            guard=instruction_guard(i) if instruction_guard else ''
            lines.append(f'{label}{guard}if(s.services.instruction){{s.services.instruction(0x{i.address:x}u);}} {translated}')
        lines.append('throw std::runtime_error("Original solver fell outside authenticated CFG");\n}')
        bodies.append('\n'.join(lines))
    used_addresses.update(ENTRIES)
    assert used_addresses<=set(addresses),(used_addresses-set(addresses))
    addresses.update({int(k,16):v for k,v in paired['entries'].items()})
    used_addresses.update(ENTRIES)
    assert used_addresses<=set(addresses),(used_addresses-set(addresses))
    preamble='''// Generated by tools/generate_physics_live_support_tu15.py.
// Complete authenticated bodies compile to native arithmetic and static calls.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/physics_live_support_tu15.hpp"
#include "halo2/mcc_sound_tag_layout.hpp"
#include "halo2/source_projectile_effect_observer.hpp"
#include "halo2/source_object_attachment_tu15.hpp"
namespace halo2 {
namespace {
using namespace physics_world_runtime_detail;
// Source296180 interleaves unknown dead MMX words, then PSRAD16 discards
// every unknown bit before conversion. Track those bits without inventing a
// dead physical register value or requiring an irrelevant captured register.
struct LiveState : physics_world_runtime_detail::WorldState {
    using physics_world_runtime_detail::WorldState::WorldState;
    void unordered_compare_and_pop(long double other) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto value=fp.st(0);unsigned char carry,zero,parity;
        // FUCOMIP retains extended operands and its unordered-NaN semantics.
        asm volatile("fldt %4\\n\\tfldt %3\\n\\tfucomip %%st(1),%%st\\n\\tsetb %0\\n\\tsete %1\\n\\tsetp %2\\n\\tfstp %%st(0)"
            :"=qm"(carry),"=qm"(zero),"=qm"(parity):"m"(value),"m"(other):"cc","st");
        flags.cf=carry;flags.zf=zero;flags.pf=parity;flags.af=flags.sf=flags.of=false;
        fp.pop();
#else
        throw std::runtime_error("Original world unordered comparison backend unavailable");
#endif
    }
    std::array<std::uint64_t,8> partial_known{};
    std::uint8_t partial_valid{};
    std::pair<std::uint64_t,std::uint64_t> partial(unsigned index) {
        if(!active_mmx)partial_valid=0;
        begin_mmx();std::uint64_t value=0;
        for(unsigned i=0;i<8;++i)value|=std::uint64_t(std::to_integer<unsigned>(active_mmx->physical[index][i]))<<(i*8u);
        const auto known=(active_mmx->known_mask&(1u<<index))?~std::uint64_t{}:
            (partial_valid&(1u<<index))?partial_known[index]:0u;
        return {value,known};
    }
    void set_partial(unsigned index,std::uint64_t value,std::uint64_t known) {
        physics_world_runtime_detail::WorldState::set_mmx(index,value);
        partial_valid|=std::uint8_t(1u<<index);partial_known[index]=known;
        if(known!=~std::uint64_t{})active_mmx->known_mask&=std::uint8_t(~(1u<<index));
    }
    void set_mmx(unsigned index,std::uint64_t value) {set_partial(index,value,~std::uint64_t{});}
    std::uint32_t mmx_low_dword(unsigned index) {
        const auto [value,known]=partial(index);
        if(std::uint32_t(known)!=0xffffffffu)
            throw std::runtime_error("Required original MMX low dword unavailable");
        return std::uint32_t(value);
    }
    void unpack_mmx_words(unsigned destination,unsigned source,bool high) {
        const auto [a,ak]=partial(destination);const auto [b,bk]=partial(source);
        std::uint64_t value=0,known=0;
        for(unsigned i=0;i<2;++i) {
            const auto in=(i+(high?2u:0u))*16u,out=i*32u;
            value|=((a>>in)&65535u)<<out;value|=((b>>in)&65535u)<<(out+16u);
            known|=((ak>>in)&65535u)<<out;known|=((bk>>in)&65535u)<<(out+16u);
        }
        set_partial(destination,value,known);
    }
    void shift_mmx_dwords(unsigned destination,unsigned count) {
        const auto [a,ak]=partial(destination);std::uint64_t value=0,known=0;
        const auto shift=std::min(count,31u);
        for(unsigned i=0;i<2;++i) {
            const auto bits=std::uint32_t(a>>(i*32u)),mask=std::uint32_t(ak>>(i*32u));
            const auto result=std::uint32_t(std::bit_cast<std::int32_t>(bits)>>shift);
            auto result_mask=mask>>shift;
            if(shift && (mask&0x80000000u))result_mask|=0xffffffffu<<(32u-shift);
            value|=std::uint64_t(result)<<(i*32u);known|=std::uint64_t(result_mask)<<(i*32u);
        }
        set_partial(destination,value,known);
    }
    void emms() {physics_world_runtime_detail::WorldState::emms();partial_valid=0;}
};
using WorldState=LiveState;
long double native_fldpi() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double value;asm volatile("fldpi":"=t"(value));return value;
#else
    throw std::runtime_error("Original x87 pi constant backend unavailable");
#endif
}
long double native_fldl2e() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double value;asm volatile("fldl2e":"=t"(value));return value;
#else
    throw std::runtime_error("Required original x87 FLDL2E native implementation unavailable");
#endif
}
long double native_fldlg2() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double value;asm volatile("fldlg2":"=t"(value));return value;
#else
    throw std::runtime_error("Required original x87 FLDLG2 native implementation unavailable");
#endif
}
long double native_extended_load(M &memory,std::uint32_t address) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::array<std::byte,10> bytes;memory.read(address,bytes);
    long double value;asm volatile("fldt %1":"=t"(value):"m"(bytes));return value;
#else
    throw std::runtime_error("Original extended x87 memory load backend unavailable");
#endif
}
std::uint64_t native_mmx_words(std::uint64_t a,std::uint64_t b,bool compare) {
    std::uint64_t result=0;
    for(unsigned lane=0;lane<4;++lane) {
        const auto x=std::uint16_t(a>>(lane*16u)),y=std::uint16_t(b>>(lane*16u));
        const auto word=compare?
            std::uint16_t(std::bit_cast<std::int16_t>(x)>std::bit_cast<std::int16_t>(y)?65535u:0u):
            std::uint16_t(unsigned(x)+unsigned(y));
        result|=std::uint64_t(word)<<(lane*16u);
    }
    return result;
}
std::uint64_t native_unpack_low_bytes(std::uint32_t a,std::uint32_t b) {
    std::uint64_t result{};
    for(unsigned lane=0;lane<4;++lane)
        result|=std::uint64_t(((a>>(lane*8u))&255u)|(((b>>(lane*8u))&255u)<<8u))<<(lane*16u);
    return result;
}
std::uint64_t native_convert_float_pair(__m128 value) {
    // CVTPS2PI consumes two floats. Zero the other two before using SSE2 so
    // their unconsumed bits cannot produce extra MXCSR exceptions.
    const auto converted=_mm_cvtps_epi32(_mm_movelh_ps(value,_mm_setzero_ps()));
    const auto words=std::bit_cast<std::array<std::uint32_t,4>>(converted);
    return std::uint64_t(words[0])|(std::uint64_t(words[1])<<32u);
}
std::uint64_t native_shuffle_mmx_words(std::uint64_t value,unsigned order) {
    std::uint64_t result{};
    for(unsigned lane=0;lane<4;++lane)
        result|=((value>>(((order>>(lane*2u))&3u)*16u))&65535u)<<(lane*16u);
    return result;
}
std::uint64_t native_mmx_word_math(std::uint64_t a,std::uint64_t b,bool high_product) {
    std::uint64_t result{};
    for(unsigned lane=0;lane<4;++lane) {
        const auto x=std::uint16_t(a>>(lane*16u)),y=std::uint16_t(b>>(lane*16u));
        const auto value=high_product?
            std::uint16_t(std::bit_cast<std::uint32_t>(
                std::int32_t(std::bit_cast<std::int16_t>(x))*std::int32_t(std::bit_cast<std::int16_t>(y)))>>16u):
            std::uint16_t(unsigned(x)-unsigned(y));
        result|=std::uint64_t(value)<<(lane*16u);
    }
    return result;
}
std::uint64_t native_shift_mmx_words(std::uint64_t value,unsigned count,bool arithmetic) {
    std::uint64_t result{};
    for(unsigned lane=0;lane<4;++lane) {
        const auto word=std::uint16_t(value>>(lane*16u));
        const auto shifted=arithmetic?std::uint16_t(std::int32_t(std::bit_cast<std::int16_t>(word))>>std::min(count,15u)):
            count>=16u?std::uint16_t(0):std::uint16_t(unsigned(word)<<count);
        result|=std::uint64_t(shifted)<<(lane*16u);
    }
    return result;
}
std::uint64_t native_pack_mmx_unsigned_bytes(std::uint64_t a,std::uint64_t b) {
    std::uint64_t result{};
    for(unsigned lane=0;lane<8;++lane) {
        const auto word=std::bit_cast<std::int16_t>(std::uint16_t((lane<4?a:b)>>((lane&3u)*16u)));
        result|=std::uint64_t(std::clamp(int(word),0,255))<<(lane*8u);
    }
    return result;
}
__m128 native_convert_mmx_dwords(__m128 previous,std::uint64_t bits) {
    const auto converted=_mm_cvtepi32_ps(_mm_set_epi32(0,0,
        std::bit_cast<std::int32_t>(std::uint32_t(bits>>32u)),
        std::bit_cast<std::int32_t>(std::uint32_t(bits))));
    return _mm_movelh_ps(converted,_mm_movehl_ps(previous,previous));
}
std::uint64_t native_read64(const M &memory,std::uint32_t address) {
    std::array<std::byte,8> bytes;memory.read(address,bytes);std::uint64_t result=0;
    for(unsigned i=0;i<8;++i)result|=std::uint64_t(std::to_integer<unsigned>(bytes[i]))<<(i*8u);
    return result;
}
std::uint64_t native_integer_spill64(long double x,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::int64_t result;std::uint16_t actual;
    asm volatile("fldt %2\\n\\tfistpq %0\\n\\tfnstsw %1"
        :"=m"(result),"=m"(actual):"m"(x):"st");
    status=(status&~0x200u)|(actual&0x200u);
    return std::bit_cast<std::uint64_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FISTP64 backend unavailable");
#endif
}
std::uint32_t native_single_spill(long double x,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;std::uint16_t actual;
    asm volatile("fldt %2\\n\\tfstps %0\\n\\tfnstsw %1"
        :"=m"(result),"=m"(actual):"m"(x):"st");
    status=(status&~0x200u)|(actual&0x200u);
    return std::bit_cast<std::uint32_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}
std::uint64_t native_double_spill(long double x,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    double result;std::uint16_t actual;
    asm volatile("fldt %2\\n\\tfstpl %0\\n\\tfnstsw %1"
        :"=m"(result),"=m"(actual):"m"(x):"st");
    status=(status&~0x200u)|(actual&0x200u);
    return std::bit_cast<std::uint64_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FSTP64 backend unavailable");
#endif
}
std::uint16_t native_control_word() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::uint16_t word;asm volatile("fnstcw %0":"=m"(word));return word;
#else
    throw std::runtime_error("Required TU1.5 FNSTCW backend unavailable");
#endif
}
void native_load_control_word(std::uint16_t word) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fldcw %0"::"m"(word):"memory");
#else
    throw std::runtime_error("Required TU1.5 FLDCW backend unavailable");
#endif
}
__m128 native_load_half(M &memory,std::uint32_t address,__m128 value,unsigned offset) {
    std::array<std::byte,16> bytes;std::memcpy(bytes.data(),&value,16);
    memory.read(address,std::span(bytes).subspan(offset,8));
    std::memcpy(&value,bytes.data(),16);return value;
}
void native_store_half(WorldState &s,std::uint32_t instruction,std::uint32_t address,__m128 value,unsigned offset) {
    std::uint64_t bits;
    std::memcpy(&bits,reinterpret_cast<const std::byte*>(&value)+offset,8);
    w(s.memory,s.observe,instruction,address,8,bits);
}
std::uint16_t native_fxam(const long double &value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::uint16_t status;
    // Use the actual 80-bit operand, including unsupported encodings. Intel
    // SDM Vol.2A FXAM owns only C0/C1/C2/C3 and raises no FP exceptions.
    asm volatile("fldt %1\\n\\tfxam\\n\\tfnstsw %0\\n\\tfstp %%st(0)"
        :"=m"(status):"m"(value):"st");
    return status&0x4700u;
#else
    throw std::runtime_error("Required TU1.5 FXAM backend unavailable");
#endif
}
long double native_fpatan(long double y,long double x) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fpatan":"=t"(result):"0"(x),"u"(y):"st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 FPATAN backend unavailable");
#endif
}
long double native_sound_duration_divide(long double numerator,long double denominator,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fldt %2\\n\\tfldt %3\\n\\tfdivrp %%st,%%st(1)\\n\\tfnstsw %1\\n\\tfstpt %0"
        :"=m"(result),"=m"(status):"m"(numerator),"m"(denominator):"st","st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 sound FDIVRP backend unavailable");
#endif
}
long double native_integer_multiply(long double x,std::int32_t integer,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // Original FIMUL m32int: signed memory operand, retained precision/rounding
    // control, and C1 captured before the compiler spills the extended result.
    long double result;
    asm volatile("fimull %3\\n\\tfnstsw %1":"=t"(result),"=m"(status):"0"(x),"m"(integer));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FIMUL32 backend unavailable");
#endif
}
// Intel SDM Vol.2: execute the original transcendental instruction under the
// retained CW and capture C1 before the compiler spills the extended result.
long double native_fyl2x(long double y,long double x,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fyl2x\\n\\tfnstsw %1":"=t"(result),"=m"(status):"0"(x),"u"(y):"st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 FYL2X backend unavailable");
#endif
}
long double native_f2xm1(long double x,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("f2xm1\\n\\tfnstsw %1":"=t"(result),"=m"(status):"0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 F2XM1 backend unavailable");
#endif
}
long double native_fscale(long double x,long double exponent,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fldt %3\\n\\tfldt %2\\n\\tfscale\\n\\tfnstsw %1\\n\\tfstpt %0\\n\\tfstp %%st(0)"
        :"=m"(result),"=m"(status):"m"(x),"m"(exponent):"st","st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 FSCALE backend unavailable");
#endif
}
long double native_frndint(long double x,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("frndint\\n\\tfnstsw %1":"=t"(result),"=m"(status):"0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FRNDINT backend unavailable");
#endif
}
long double native_fcos(long double x,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fcos\\n\\tfnstsw %1":"=t"(result),"=m"(status):"0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FCOS backend unavailable");
#endif
}
long double native_fptan(long double x,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    // C2 means range reduction failed and no extra1 was pushed. Balance the
    // actual hardware stack in both cases, retaining the original status.
    asm volatile("fldt %2\\n\\tfptan\\n\\tfnstsw %%ax\\n\\ttestw $0x400,%%ax\\n\\tjnz 1f\\n\\tfstp %%st(0)\\n\\t1: fstpt %1"
        :"=a"(status),"=m"(result):"m"(x):"cc","st","st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 FPTAN backend unavailable");
#endif
}
long double native_fsin(long double x,std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fsin\\n\\tfnstsw %1":"=t"(result),"=m"(status):"0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FSIN backend unavailable");
#endif
}
std::uint32_t source_estimate(WorldState &s,std::uint32_t input) {
    if(!s.services.reciprocal_sqrt)throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
    return s.services.reciprocal_sqrt(input);
}
__m128 native_estimate_vector(WorldState &s,__m128 input) {
    std::array<std::uint32_t,4> bits;std::memcpy(bits.data(),&input,16);
    for(auto &lane:bits)lane=source_estimate(s,lane);
    std::memcpy(&input,bits.data(),16);return input;
}
std::uint32_t sign_extend(std::uint32_t x,unsigned n) {
    if(n==1)return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if(n==2)return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified contact sign-extension width");
}
'''
    preamble+=extra_preamble
    preamble+='std::uint32_t selected(std::uint32_t p,SourcePhysicsContactImage image){if(image==SourcePhysicsContactImage::MapPack11)return p;switch(p){'+''.join(f'case 0x{p:x}u:return 0x{addresses[p]:x}u;' for p in sorted(used_addresses))+'default:throw std::runtime_error("Unbound original contact executable address");}}\n'
    preamble+='std::uint32_t canonical_branch(std::uint32_t p,SourcePhysicsContactImage image){if(image==SourcePhysicsContactImage::MapPack11)return p;switch(p){'+''.join(f'case 0x{q:x}u:return 0x{p:x}u;' for p,q in sorted(branches.items()))+'default:throw std::runtime_error("Unbound TU1.5 contact dispatch target");}}\n'
    preamble+='\n'.join(f'static void run_{p:x}(WorldState &);' for p in ENTRIES)+'\n'
    if not preserve_selected_addresses and all(p in addresses and addresses[p]==p for p in ENTRIES):
        preamble+='static void dispatch(WorldState &s,std::uint32_t target,std::uint32_t site,bool tail){switch(target){'+''.join(f'case 0x{p:x}u:run_{p:x}(s);return;' for p in ENTRIES)+'default:s.required(site,target,tail);return;}}\n'
    else:
        preamble+='static void dispatch(WorldState &s,std::uint32_t target,std::uint32_t site,bool tail){'+''.join(f'if(target==selected(0x{p:x}u,s.image)){{run_{p:x}(s);return;}}' for p in ENTRIES)+'s.required(site,target,tail);}\n'
    ending='''
} // namespace
void source_run_physics_live_support_tu15(M &m,std::uint32_t entry,
    SourcePhysicsContactRuntimeAbi &abi,FP fp,
    const SourcePhysicsContactRuntimeServices &services,const O &observe) {
    constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;
    FpScope scope(fp);LiveState s{m,observe,services,image};s.load(abi);
    try {
        switch(entry) {
'''+''.join(f'case 0x{p:x}u:run_{p:x}(s);break;\n' for p in ENTRIES)+'''
        default:throw std::runtime_error("Required original contact entry unavailable");
        }
    } catch(...) {abi=s.save();throw;}
    abi=s.save();
}
} // namespace halo2
'''
    if process_heap:
        preamble=preamble.replace('tools/generate_physics_live_support_tu15.py',
            'tools/generate_source_process_heap_runtime.py')
        preamble=preamble.replace('#include "physics/runtime/physics_world_runtime_internal.hpp"',
            '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "halo2/source_process_heap_runtime.hpp"')
        ending=ending.replace('source_run_physics_world_runtime','source_run_process_heap_runtime')
    if runtime_header:preamble=preamble.replace('#include "physics/runtime/physics_world_runtime_internal.hpp"',
        '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "'+runtime_header+'"')
    if runtime_function:ending=ending.replace('source_run_physics_world_runtime',runtime_function)
    ending=ending.replace('} // namespace halo2',
        'bool source_physics_live_support_tu15_owns_entry(std::uint32_t p) {switch(p){'+
        ''.join(f'case 0x{p:x}u:' for p in ENTRIES)+'return true;default:return false;}}\n} // namespace halo2')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    if 0xec780 in ENTRIES:
        # Observe the original successful player/driver branch before its
        # Xbox-local-view gate. Native users retain separate input records.
        assert code.at(0xecb98).bytes.hex()=='8b0df4544f00'
        assert code.at(0xecbc6).operands[0].imm==0x18a2a0
        preamble=preamble.replace('#include "physics/runtime/physics_world_runtime_internal.hpp"',
            '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "halo2/source_vehicle_input_tu15.hpp"')
        needle='if(s.services.instruction){s.services.instruction(0xecb98u);}'
        assert sum(body.count(needle) for body in bodies)==1
        bodies=[body.replace(needle,
            'source_vehicle_input_reset_tu15(s.memory,s.gp[6],s.gp[3],r(s.memory,s.gp[4]+0x24u,4)+0x150u);\n'+needle)
            for body in bodies]
    if 0x14f620 in ENTRIES:
        # Actual successful non-NONE unit binding, before the local-view gate.
        preamble='#include "halo2/source_gameplay_fade_phase_tu15.hpp"\n'+preamble
        needle='if(s.services.instruction){s.services.instruction(0x14f755u);}'
        assert sum(body.count(needle) for body in bodies)==1
        bodies=[body.replace(needle,'source_observe_gameplay_fade_tu15(s.memory,2u,s.save());\n'+needle) for body in bodies]
    # The duration instruction has a dedicated x87 helper. Do not inject its
    # unused definition or unrelated declarations into every recovered module:
    # that makes unchanged modules drift whenever this owner is extended.
    body_source='\n\n'.join(bodies)
    if 'SourceObjectAttachmentScopeTu15 ' not in body_source:
        preamble=preamble.replace('#include "halo2/source_object_attachment_tu15.hpp"\n','')
    if 0x3ddc0 in ENTRIES:
        preamble=preamble.replace('#include "physics/runtime/physics_world_runtime_internal.hpp"',
            '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "halo2/source_presented_model_pose_tu15.hpp"')
    if 'SourceFirstPersonActionObserverTu15::entry(' in body_source:
        preamble=preamble.replace('#include "physics/runtime/physics_world_runtime_internal.hpp"',
            '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "halo2/source_first_person_action_tu15.hpp"')
    if 'SourcePhysicsEntryObservation ' in body_source:
        preamble=preamble.replace('#include "physics/runtime/physics_world_runtime_internal.hpp"',
            '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "halo2/source_physics_entry_observation.hpp"')
    if any(name in body_source for name in ('source_effect_compiled_symbol_tu15(',
            'source_projectile_explosion_location_symbol_tu15(', 'source_projectile_function_symbol_tu15(',
            'source_object_function_compiled_symbol_tu15(')):
        preamble=preamble.replace('#include "physics/runtime/physics_world_runtime_internal.hpp"',
            '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "halo2/source_effect_compiled_symbols_tu15.hpp"')
    if 'source_unit_speech_channel_symbol_tu15(' in body_source:
        preamble=preamble.replace('#include "physics/runtime/physics_world_runtime_internal.hpp"',
            '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "halo2/source_unit_speech_channel_symbols_tu15.hpp"')
    if 'source_vehicle_compiled_symbol_tu15(' in body_source:
        preamble=preamble.replace('#include "physics/runtime/physics_world_runtime_internal.hpp"',
            '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "halo2/source_vehicle_compiled_symbols_tu15.hpp"')
    if any(name in body_source for name in ('source_weapon_animation_query_symbol_tu15(',
            'source_weapon_animation_scoped_query_symbol_tu15(',
            'source_weapon_animation_scoped_class_symbol_tu15(',
            'source_weapon_animation_body_query_symbol_tu15(',
            'source_weapon_animation_scoped_overlay_symbol_tu15(',
            'SourceWeaponAnimationQueryScopeTu15')):
        preamble=preamble.replace('#include "physics/runtime/physics_world_runtime_internal.hpp"',
            '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"')
    if 'native_sound_duration_divide(' not in body_source:
        first=preamble.index('long double native_sound_duration_divide(')
        last=preamble.index('long double native_integer_multiply(',first)
        preamble=preamble[:first]+preamble[last:]
    if not any(name in body_source+extra_preamble for name in ('MccSound','project_mcc_sound_')):
        preamble=preamble.replace('#include "halo2/mcc_sound_tag_layout.hpp"\n','')
    generated=preamble+body_source+ending
    if any(entry in ENTRIES for entry in (0xbcfb0,0xbac70,0x3e9b0,0x158290)):
        from renderer_native_replacements import replace_render_ownership_bodies
        generated=replace_render_ownership_bodies(generated,ENTRIES)
    if 0x20e30 in ENTRIES:
        # Retire every local copy, including BA340's object-lens cleanup in
        # live support. A world dispatch hook cannot intercept a local call.
        from renderer_native_replacements import replace_lens_query_slot_body
        generated=replace_lens_query_slot_body(generated)
    from native_weapon_effect_state_bridge_tu15 import install_native_effect_earlier_owners
    generated=install_native_effect_earlier_owners(generated)
    from native_weapon_effect_state_bridge_tu15 import install_native_effect_location_copies
    generated=install_native_effect_location_copies(generated)
    from native_weapon_effect_state_bridge_tu15 import install_native_effect_marker_matrix
    generated=install_native_effect_marker_matrix(generated)
    from native_weapon_effect_state_bridge_tu15 import install_native_effect_marker_parent
    generated=install_native_effect_marker_parent(generated)
    from native_weapon_effect_state_bridge_tu15 import install_native_effect_marker_mode
    generated=install_native_effect_marker_mode(generated)
    from native_weapon_effect_state_bridge_tu15 import install_native_effect_marker_lookup
    generated=install_native_effect_marker_lookup(generated)
    from native_weapon_effect_state_bridge_tu15 import install_native_effect_marker_emission
    generated=install_native_effect_marker_emission(generated)
    from native_weapon_effect_state_bridge_tu15 import install_native_effect_advance
    generated=install_native_effect_advance(generated)
    from native_weapon_effect_state_bridge_tu15 import install_native_effect_random_range
    generated=install_native_effect_random_range(generated)
    from native_weapon_effect_state_bridge_tu15 import install_native_effect_frame
    generated=install_native_effect_frame(generated)
    if 0x18be00 in ENTRIES:
        from native_weapon_effect_integer_bridge_tu15 import install_native_sound_local
        generated=install_native_sound_local(generated)
    if 0x16e860 in ENTRIES:
        from native_datum_initialize_replacements import replace_datum_initialize
        generated=replace_datum_initialize(generated)
    if 0x16e770 in ENTRIES:
        from native_datum_specific_replacements import replace_datum_specific
        generated=replace_datum_specific(generated)
    if 0x16e6a0 in ENTRIES:
        from native_weapon_effect_datum_bridge_tu15 import install_native_effect_datum
        generated=install_native_effect_datum(generated)
    if 0x16e8a0 in ENTRIES:
        from native_datum_delete_replacements import install_native_datum_delete
        generated=install_native_datum_delete(generated)
    if 0x13fe00 in ENTRIES:
        from native_page_window_replacements import install_native_page_window
        generated=install_native_page_window(generated)
    if 0x140310 in ENTRIES:
        from native_page_retire_replacements import install_native_page_retire
        generated=install_native_page_retire(generated)
    if 0x17dce0 in ENTRIES:
        from native_weapon_effect_iterator_bridge_tu15 import install_native_effect_iterator
        generated=install_native_effect_iterator(generated)
    if any(entry in ENTRIES for entry in (0x17b130,0x17dc60)):
        from native_weapon_effect_state_bridge_tu15 import install_native_effect_state
        generated=install_native_effect_state(generated)
    if any(entry in ENTRIES for entry in (0x17b0d0,0x17e5e0)):
        from native_weapon_effect_state_bridge_tu15 import install_native_effect_initialization
        generated=install_native_effect_initialization(generated)
    if any(entry in ENTRIES for entry in (0x17afb0,0x17b960)):
        from native_weapon_effect_state_bridge_tu15 import install_native_effect_allocation
        generated=install_native_effect_allocation(generated)
    if 0xd80a0 in ENTRIES:
        from native_damage_model_kernel_tu15 import install_actual_model_lookup
        generated=install_actual_model_lookup(generated)
    if 0xbc6c0 in ENTRIES:
        from native_damage_region_eligibility_kernel_tu15 import install_object_region_query
        generated=install_object_region_query(generated)
    if all(entry in ENTRIES for entry in (0x15cb60,0x15cc70,0x15cd30,0x15cdf0)):
        from native_vehicle_choice_kernel_tu15 import install_native_vehicle_choice
        generated=install_native_vehicle_choice(generated)
        from native_vehicle_choice_data_replacements import replace_vehicle_choice_data
        generated=replace_vehicle_choice_data(generated)
    if 0x30bd0 in ENTRIES:
        from native_normalize_vector_bridge_tu15 import install_native_normalizer
        generated=install_native_normalizer(generated,'Tu15Literal')
    if 0x14d0e0 in ENTRIES:
        from native_bsp_cluster_replacements import install_native_bsp_cluster_flood
        generated=install_native_bsp_cluster_flood(generated)
    if 0x130980 in ENTRIES:
        from native_geometry_request_replacements import install_native_geometry_request
        generated=install_native_geometry_request(generated)
    if 0x1307c0 in ENTRIES and 0x130980 in ENTRIES:
        from native_geometry_request_replacements import install_geometry_schedule
        generated=install_geometry_schedule(generated)
    if 0x22a680 in ENTRIES:
        from native_geometry_request_replacements import install_native_geometry_publish
        generated=install_native_geometry_publish(generated)
    if any(entry in ENTRIES for entry in (0xbc200,0xbcd80,0x1d8c80,0x1d8d80)):
        from model_light_source_native_replacements import replace_model_light_source
        generated=replace_model_light_source(generated)
    if 0x2c390 in ENTRIES:
        from model_default_lighting_native_replacements import replace_model_default_lighting
        generated=replace_model_default_lighting(generated)
    if 0x3dd00 in ENTRIES:
        from model_color_publish_native_replacements import replace_model_color_publish
        generated=replace_model_color_publish(generated)
    if 0x3ddc0 in ENTRIES:
        from model_light_cache_native_replacements import replace_model_light_cache
        generated=replace_model_light_cache(generated)
    if 0x1232c0 in ENTRIES:
        from native_async_insert_replacements import install_native_async_insert
        generated=install_native_async_insert(generated)
    if 0x1236a0 in ENTRIES:
        from native_async_promote_replacements import install_native_async_promote
        generated=install_native_async_promote(generated)
    if 0x1e5810 in ENTRIES:
        from native_record_search_replacements import replace_record_search
        generated=replace_record_search(generated)
    if 0xbcee0 in ENTRIES:
        from native_object_scan_replacements import replace_object_scan
        generated=replace_object_scan(generated)
    if 0x1e3270 in ENTRIES:
        from native_record_lookup_replacements import replace_record_lookup
        generated=replace_record_lookup(generated)
    if 0x126190 in ENTRIES:
        from native_resource_record_search_replacements import replace_resource_record_search
        generated=replace_resource_record_search(generated)
    if 0x1264e0 in ENTRIES:
        from native_animation_resource_read_replacements import replace_animation_resource_read
        generated=replace_animation_resource_read(generated)
        from native_resource_page_replacements import replace_resource_page
        generated=replace_resource_page(generated)
        from native_resource_maintenance_replacements import replace_resource_maintenance
        generated=replace_resource_maintenance(generated)
    if 0x1262b0 in ENTRIES:
        from native_animation_resource_wait_replacements import replace_animation_resource_wait
        generated=replace_animation_resource_wait(generated)
    if 0x126200 in ENTRIES:
        from native_resource_touch_replacements import replace_resource_touch
        generated=replace_resource_touch(generated)
    if 0x126480 in ENTRIES:
        from native_resource_record_count_replacements import replace_resource_record_count
        generated=replace_resource_record_count(generated)
    if 0x33b590 in ENTRIES:
        from native_millisecond_clock_replacements import replace_millisecond_clock
        generated=replace_millisecond_clock(generated)
    if 0x2dbf74 in ENTRIES:
        from native_kernel_yield_replacements import replace_kernel_yield
        generated=replace_kernel_yield(generated)
    if 0x1e5af0 in ENTRIES:
        from native_node_resource_replacements import replace_node_resource
        generated=replace_node_resource(generated)
    if 0x1e5c80 in ENTRIES:
        from native_node_resource_lifecycle_replacements import replace_node_resource_lifecycle
        generated=replace_node_resource_lifecycle(generated)
    if 0x1e3150 in ENTRIES and 0x1e5c80 in ENTRIES:
        from native_node_descriptor_lookup_replacements import replace_node_descriptor_lookup
        generated=replace_node_descriptor_lookup(generated)
    if 0x1707a0 in ENTRIES:
        from native_model_default_pose_replacements import replace_model_default_pose
        generated=replace_model_default_pose(generated)
    if 0x2a0230 in ENTRIES:
        from native_bsp_surface_2d_replacements import replace_bsp_surface_2d
        generated=replace_bsp_surface_2d(generated)
    if 0x1e6e80 in ENTRIES:
        from native_bsp_surface_polygon_replacements import replace_bsp_surface_polygon
        generated=replace_bsp_surface_polygon(generated)
    if 0x1e6cb0 in ENTRIES:
        from native_bsp_leaf_surface_replacements import replace_bsp_leaf_surface
        generated=replace_bsp_leaf_surface(generated)
    if 0x1e6980 in ENTRIES:
        from native_bsp_segment_replacements import replace_bsp_segment
        generated=replace_bsp_segment(generated)
    if 0x1e68e0 in ENTRIES:
        from native_bsp_segment_setup_replacements import replace_bsp_segment_setup
        generated=replace_bsp_segment_setup(generated)
    if 0x32a660 in ENTRIES:
        from native_stack_probe_replacements import install_native_stack_probe
        generated=install_native_stack_probe(generated)
    if 0xfa5d0 in ENTRIES:
        from native_halfword_bit_query_replacements import replace_halfword_bit_query
        generated=replace_halfword_bit_query(generated)
    if any(entry in ENTRIES for entry in(0x12fcb0,0x4057f0)):
        from native_resource_busy_replacements import install_native_resource_busy
        generated=install_native_resource_busy(generated)
    if 0x13fe50 in ENTRIES:
        from native_page_allocate_replacements import install_native_page_allocate
        generated=install_native_page_allocate(generated)
    if all(entry in ENTRIES for entry in(0xbf0c0,0xbfb90,0xb8780,0xb87b0)):
        from native_object_node_rebuild_replacements import install_native_object_nodes
        generated=install_native_object_nodes(generated)
    if all(entry in ENTRIES for entry in(0x184690,0x1770c0,0x1772c0,0x167ef0)):
        from native_sphere_frustum_replacements import replace_sphere_frustum
        generated=replace_sphere_frustum(generated)
        from native_cluster_frustum_replacements import replace_cluster_frustum
        generated=replace_cluster_frustum(generated)
    if 0x166c00 in ENTRIES:
        from native_bsp_queue_find_replacements import replace_bsp_queue_find
        generated=replace_bsp_queue_find(generated)
    if 0x171070 in ENTRIES:
        from native_fog_membership_replacements import replace_fog_membership
        generated=replace_fog_membership(generated)
    if 0x136e10 in ENTRIES:
        from native_visibility_association_replacements import replace_visibility_association
        generated=replace_visibility_association(generated)
    if 0x135970 in ENTRIES:
        from native_geometry_visibility_replacements import replace_geometry_visibility
        generated=replace_geometry_visibility(generated)
    if 0x136ea0 in ENTRIES:
        from native_bsp_admission_replacements import replace_bsp_admission
        generated=replace_bsp_admission(generated)
    if 0x135b60 in ENTRIES:
        from native_object_admission_replacements import replace_object_admission
        generated=replace_object_admission(generated)
    if 0x44e80 in ENTRIES or 0x2e79a0 in ENTRIES or 0x2e7c40 in ENTRIES:
        from native_projection_query_replacements import replace_projection_query
        generated=replace_projection_query(generated)
    if 0x24dec0 in ENTRIES:
        from native_instanced_ray_child_replacements import replace_instanced_ray_child
        generated=replace_instanced_ray_child(generated)
    if 0x2e8dd0 in ENTRIES:
        from native_sphere_ray_cast_replacements import replace_sphere_ray_cast
        generated=replace_sphere_ray_cast(generated)
    if 0x16b810 in ENTRIES:
        from native_camera_instance_admission_replacements import replace_camera_instance_admission
        generated=replace_camera_instance_admission(generated)
    if 0x186e30 in ENTRIES:
        from native_camera_instance_bitmap_replacements import replace_camera_instance_bitmap
        generated=replace_camera_instance_bitmap(generated)
    if 0x16b9a0 in ENTRIES:
        from native_camera_collision_publication_replacements import replace_camera_collision_publication
        generated=replace_camera_collision_publication(generated)
    if 0x120fa0 in ENTRIES:
        from native_segment_sphere_replacements import replace_segment_sphere
        generated=replace_segment_sphere(generated)
    if 0x16c000 in ENTRIES:
        from native_camera_instance_query_replacements import replace_camera_instance_query
        generated=replace_camera_instance_query(generated)
    if 0x30d1a0 in ENTRIES:
        from native_simplex_face_refine_replacements import replace_simplex_face_refine
        generated=replace_simplex_face_refine(generated)
    if all(entry in ENTRIES for entry in(0x24def0,0x24df20,0x16c000)):
        from native_instanced_ray_callback_replacements import replace_instanced_ray_callbacks
        generated=replace_instanced_ray_callbacks(generated)
    if 0x144090 in ENTRIES:
        from native_affine_inverse_replacements import replace_affine_inverse
        generated=replace_affine_inverse(generated)
    if 0x312620 in ENTRIES:
        from native_closest_segments_replacements import replace_closest_segments
        generated=replace_closest_segments(generated)
    if 0x1e11b0 in ENTRIES:
        from native_model_marker_lookup_replacements import replace_model_marker_lookup
        generated=replace_model_marker_lookup(generated,defer_sandbox=True)
    if 0xfc510 in ENTRIES:
        from native_object_parent_mode_replacements import replace_object_parent_mode
        generated=replace_object_parent_mode(generated)
    if 0x30dc10 in ENTRIES:
        from native_simplex_boundary_replacements import replace_simplex_boundary
        generated=replace_simplex_boundary(generated)
    if 0xbacd0 in ENTRIES:
        from native_marker_owner_replacements import replace_marker_owner
        generated=replace_marker_owner(generated)
    if 0x313290 in ENTRIES and paired['entries'].get('00313290')==0x313290:
        from native_solver_hull_append_replacements import replace_solver_hull_append
        generated=replace_solver_hull_append(generated)
    if 0x2e8d20 in ENTRIES and paired['entries'].get('002e8d20')==0x2e8d20:
        from native_zero_shape_support_replacements import replace_zero_shape_support
        generated=replace_zero_shape_support(generated)
    if 0x306790 in ENTRIES and paired['entries'].get('00306790')==0x306790:
        from native_box_shape_support_replacements import replace_box_shape_support
        generated=replace_box_shape_support(generated)
    if 0x296180 in ENTRIES and paired['entries'].get('00296180')==0x296180:
        from native_packed_rotation_replacements import replace_packed_rotation
        generated=replace_packed_rotation(generated)
    if 0x313390 in ENTRIES and paired['entries'].get('00313390')==0x313390:
        from native_solver_hull_support_pair_replacements import replace_solver_hull_support_pair
        generated=replace_solver_hull_support_pair(generated)
    if 0x313470 in ENTRIES and paired['entries'].get('00313470')==0x313470:
        from native_solver_hull_edge_replacements import replace_solver_hull_edge
        generated=replace_solver_hull_edge(generated)
    if {0x313290,0x313390,0x313560}<=set(ENTRIES) and all(paired['entries'].get(f'{entry:08x}')==entry for entry in(0x313290,0x313390,0x313560)):
        from native_solver_hull_initialize_replacements import replace_solver_hull_initialize
        generated=replace_solver_hull_initialize(generated)
    if {0x313290,0x313390,0x3136a0}<=set(ENTRIES) and all(paired['entries'].get(f'{entry:08x}')==entry for entry in(0x313290,0x313390,0x3136a0)):
        from native_solver_hull_line_replacements import replace_solver_hull_line
        generated=replace_solver_hull_line(generated)
    if 0x313300 in ENTRIES and paired['entries'].get('00313300')==0x313300:
        from native_solver_hull_sample_replacements import replace_solver_hull_sample
        generated=replace_solver_hull_sample(generated)
    if 0x3131b0 in ENTRIES and paired['entries'].get('003131b0')==0x3131b0:
        from native_solver_hull_minimum_replacements import replace_solver_hull_minimum
        generated=replace_solver_hull_minimum(generated)
    if 0x314870 in ENTRIES and paired['entries'].get('00314870')==0x314870:
        from native_solver_hull_clear_replacements import replace_solver_hull_clear
        generated=replace_solver_hull_clear(generated)
    if 0x3147d0 in ENTRIES and paired['entries'].get('003147d0')==0x3147d0:
        from native_solver_hull_clip_replacements import replace_solver_hull_clip
        generated=replace_solver_hull_clip(generated)
    if {0x296180,0x2961f0}<=set(ENTRIES) and all(paired['entries'].get(f'{entry:08x}')==entry for entry in(0x296180,0x2961f0)):
        from native_codec_translation_replacements import replace_codec_translation
        generated=replace_codec_translation(generated)
    if 0x296220 in ENTRIES and paired['entries'].get('00296220')==0x296220:
        from native_codec_scale_replacements import replace_codec_scale
        generated=replace_codec_scale(generated,defer_sandbox=True)
    if 0x10de40 in ENTRIES and paired['entries'].get('0010de40')==0x10de40:
        from native_object_type_query_replacements import replace_object_type_query
        generated=replace_object_type_query(generated)
    if {0x296180,0x296240}<=set(ENTRIES) and all(paired['entries'].get(f'{entry:08x}')==entry for entry in(0x296180,0x296240)):
        from native_codec_rotation_interpolation_replacements import replace_codec_rotation_interpolation
        generated=replace_codec_rotation_interpolation(generated)
    if {0x296180,0x2962f0}<=set(ENTRIES) and all(paired['entries'].get(f'{entry:08x}')==entry for entry in(0x296180,0x2962f0)):
        from native_codec_translation_interpolation_replacements import replace_codec_translation_interpolation
        generated=replace_codec_translation_interpolation(generated)
    if {0x296180,0x296620}<=set(ENTRIES) and all(paired['entries'].get(f'{entry:08x}')==entry for entry in(0x296180,0x296620)):
        from native_codec_scale_interpolation_replacements import replace_codec_scale_interpolation
        generated=replace_codec_scale_interpolation(generated)
    if install_flight_property_query:
        if paired['entries'].get('000e0900')!=0xe0900:
            raise ValueError('Primary flight property query is absent from the authenticated entry list')
        from native_flight_property_query_replacements import replace_flight_property_query
        generated=replace_flight_property_query(generated)
    if install_object_record_ratio:
        if paired['entries'].get('00107140')!=0x107140:
            raise ValueError('Primary object record ratio is absent from the authenticated entry list')
        from native_object_record_ratio_replacements import replace_object_record_ratio
        generated=replace_object_record_ratio(generated)
    if install_node_function_progress:
        if paired['entries'].get('000d3950')!=0xd3950:
            raise ValueError('Primary node function progress is absent from the authenticated entry list')
        from native_node_function_progress_replacements import replace_node_function_progress
        generated=replace_node_function_progress(generated)
    if install_object_function_query:
        if paired['entries'].get('000c9070')!=0xc9070:
            raise ValueError('Primary C9070 is absent from the authenticated entry list')
        from native_object_function_query_replacements import replace_object_function_query
        generated=replace_object_function_query(generated)
    if install_object_ratio_caller:
        if not install_object_record_ratio or paired['entries'].get('001046c0')!=0x1046c0:
            raise ValueError('Primary 1046C0 and its actual record child must be authenticated')
        from native_object_ratio_caller_replacements import replace_object_ratio_caller
        generated=replace_object_ratio_caller(generated)
    if install_object_function_scalar:
        if paired['entries'].get('000bcb70')!=0xbcb70:
            raise ValueError('Primary BCB70 is absent from the authenticated entry list')
        from native_object_function_scalar_replacements import replace_object_function_scalar
        generated=replace_object_function_scalar(generated)
    if install_indexed_datum_gate:
        if paired['entries'].get('0003eb10')!=0x3eb10:
            raise ValueError('Primary 3EB10 is absent from the authenticated entry list')
        from native_indexed_datum_gate_replacements import replace_indexed_datum_gate
        generated=replace_indexed_datum_gate(generated)
    if install_codec_copy_rows:
        if any(paired['entries'].get(f'{entry:08x}')!=entry for entry in (0x2963d0,0x296410)):
            raise ValueError('Primary codec copy group is absent from the authenticated entry list')
        from native_codec_copy_replacements import replace_codec_copy
        generated=replace_codec_copy(generated)
    if install_contact_predicate:
        if paired['entries'].get('00303800')!=0x303800:
            raise ValueError('Primary contact predicate is absent from the authenticated entry list')
        from native_contact_predicate_replacements import install as install_contact_predicate_owner
        generated=install_contact_predicate_owner(generated)
    if install_object_component_tick:
        from native_object_component_tick_replacements import replace_object_component_tick
        generated=replace_object_component_tick(generated)
    temporary=a.output.with_name('.'+a.output.name+f'.{os.getpid()}.tmp')
    try:
        temporary.write_text(generated)
        temporary.replace(a.output)
    finally:
        temporary.unlink(missing_ok=True)
    report=dict(schema=1,generator_sha256=sha(Path(__file__)),correspondence_sha256=sha(a.correspondence),
        additional_entries_sha256=sha(a.additional_entries),
        original_sha256=PIN,later_original_sha256=NEW_PIN,generated_cpp_sha256=sha(a.output),
        complete_native_entries=[f'{p:08x}' for p in ENTRIES if not any(
            code.at(q).mnemonic in ('fnsave','frstor') for q in paired['body_sites'][f'{p:08x}'])],
        full_x87_environment_required={p:row for p,row in lowered.items() if row['mnemonic'] in ('fnsave','frstor')},
        lowered_instructions=lowered,
        selected_addresses={f'{p:08x}':addresses[p] for p in sorted(used_addresses)},
        external_owners=externals,dispatch_targets={f'{p:08x}':q for p,q in sorted(branches.items())},
        production_opcode_decoder=False,production_original_code_execution=False,
        native_model_lookup=(dict(entry='d80a0',kernel_sha256=sha(ROOT/'src/gameplay/objects/source_damage_model_native_tu15_internal.hpp'),
            original_execution_and_runtime_admission_required=True)if 0xd80a0 in ENTRIES else None))
    a.manifest.parent.mkdir(parents=True,exist_ok=True);a.manifest.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
    print(json.dumps(dict(instructions=len(lowered),generated_cpp_sha256=sha(a.output),manifest_sha256=sha(a.manifest))))
# Actual TU1.5 bodies selected from calls reached by fresh live construction.
# No TU1.1 image or procedure executes during recovery or generation.
ENTRIES=(0x2e0c80,0x2ddeb9,0x2dd367,0x2dd524,
         0xb87f0,0xd6d70,0x10d990,0xc1fd0,0x1268e0,0x191040,0x1d2e70,0x29ff80,
         0x1183f0,0x1190f0,0xc5a70,0x10b510,0x16e3d0,
         0x32ba80,0x32d258,0x32d1fd,0x32d221,0x32d1ca,
         0x1255c0,0x21b630,0x2e10a0,0x2e1040,0x381370,0x383970,
         0x149050,0x1490b0,0x1f3830,0x1f4700,0x1f4760,
         0xb8a00,0xb8be0,0xb9960,0xb9b70,0x1caf40,0x14dfe0,
         0xd6dd0,0xc2070,0x118430,0x119130,0xc5ab0,0x10b590,0x10cae0,
         0xc1cf0,0xc20d0,0x10da10,
         0x10daf0,0x10d950,0x10db40,0x10dc30,0x10dca0,0x10e440,
         0x2e1c0,0xba570,0xba630,0xba850,0xba8c0,0xbaba0,0xbbd50,
         0xbc400,0xbc570,0xbc5c0,0xbe2b0,0xbe330,0xbe3b0,0xbf050,
         0xc0200,0xc0270,0xc06c0,0xc0910,0xc0f60,0xc1540,0xc19d0,
         0xd80a0,0x179610,0x1cc4d0,0x1d3180,0x1d3270,0x1d3350,0x1d3380,
         0xde9e0,0x1789f0,0x178ab0,0x176c80,0x1cb200,0x10e3b0,0x10e410,
         0xc6440,0xdea60,0xc0790,0xc6850,0xc68b0,0xdea70,
         0xe0a10,0x111940,0x1175a0,0x111b10,0xbbe00,0xbaf10,
         0x1910a0,0x191130,0x191350,0x1913f0,0x191480,0x191220,0x1912e0,0x33b590,
         0x1d5320,0x1d0250,0x1d0290,0x14e0b0,
         0x14ebe0,0x14e9e0,0x14e7b0,0x15ab10,0x14eb10,0x14f620,
         0x159f80,0x159ff0,0x3825d0,
         # Actual15A43B reaches the complete base engine team-admission
         # callback during Team Slayer reset. Retain its AL-only return and
         # callee stack cleanup through the same instruction lowerer.
         0x25bb50,0x15a2c0,0x15a1a0,0x154ef0,0x1cb030,
         # Actual12054/12818 constructors,191A57/191A89 activation,
         # resource-stage table45F944 rows6/7, and selector191CF4.
         0x125c90,0x125eb0,0x125d40,0x1303c0,0x130500,0x130600,
         0x191ca0,0x13fc50,0x2db4ca,
         0x153070,0x152e80,0x152e00,0x152d60,0xe8a30,0xe65a0,
         0xc93d0,0x30bd0,0x122b60,0xcdcf0,0xc92c0,
         0x13b6f0,0xb8f40,0xb9090,0xb9180,
         # Actual D7B48 authored placement factory and 15C89A/15C8A2
         # complete deactivation/deletion calls, authenticated below.
         0xc1120,0xd75a0,0x120920,0xd7fb0,0x1346c0,
         0xb1840,0x10dbc0,0xc1080,0xb1a70,0xba3e0,0xba490,
         0x168ba3,0x168bc5,
         # Actual observer174654/174933/174A44 visibility and full segment
         # owners. The located world/body state is shared with game physics.
         0x3f4f0,0x171440,0x16c620,
         # Reached from actual10DB94's source type callback during visible
         # multiplayer scenario construction (live-integration-v5).
         0x20fe50,0x18b5c0,
         # Original1918D9 map preparation; includes literal11F02A push0
         # for physical models and the original vehicle shape preparation.
         0x11ef70,0x125790,0x11f060,0x165b30,0x20d810,0x21a580,
         0x1613b0,0x1a8b50,
         # Actual startup row3 random-stream construction, including the
         # original CRT rand/time consumers. Kernel time and current native
         # thread backing are explicit platform inputs of the live owner.
         0x148d40,0x32bbae,0x32c075,0x330179,0x332383,0x32ae00,0x33a4d3,0x2dc124,
         # Complete authored netgame equipment factory: source vehicles,
         # weapons and variant-selected collection members share this owner.
         0x15d4f0,0x171120,0x12ebe0,0x12ecf0,0x17e640,0x17e700,
         # Actual127F48/128012/12801F/12802C/12803E sound-storage owners.
         # Xbox DirectSound device activation remains a separate boundary.
         0x21efe0,0x11f5e0,0x220550,0x220ad0,0x223ea0,0x2247b0,
         0x3835f0,0x383c90,0x3233e0,0x3233d0,0x14fec0,
         # TU1.5 seated camera:15850D selects245EA0;189FD0 resolves the
         # actual parent/seat camera block.1888A0 constructs the input bank;
         # 18A0C0 owns binding its unit.381710..381770 are the four real
         # static observer default writers, not serialized BSS defaults.
         0x245ea0,0x189fd0,0x245c70,0x2455f0,0x158340,
         0x1888a0,0x18a0c0,0x381710,0x381730,0x381750,0x381770,
         0x3d260,0x2b480,0x2b520,0x186cb0,0x186d30,
         # Remaining literal BA3E0 deactivation notifications. All eight
         # original table words and the indexed CALL reader are checked below.
         0x2118a0,0x17e250,
         # BA490's complete light, physical, observer and header retirement
         # owners; authenticated direct call sites are retained below.
         0xc0e90,0x1cc390,0x10dca0,0xbe330,
         #13AB49 advances retained effect instances after object retirement.
         0x179cd0,0x17c370,0x17c5c0)

# Reached by whole F9270's original engine-function branches F9621/F963C.
# This seven-instruction bit query reads the caller's actual vehicle header.
ENTRIES=(*ENTRIES,0xfa5d0)
def complete_body(code, entry):
    # The formatter's jump at 32D27E crosses an immediate ending in CC.
    # That byte belongs to the preceding instruction, not function padding.
    # Recover its entire CFG through the actual epilogue RET at 32D9BE.
    # The following eight original switch pointers are data, not code.
    if entry != 0x32d258:
        return _trace(code, entry, set(ENTRIES))
    end = 0x32d9bf
    assert code.at(end-1).mnemonic == 'ret'
    fn = Function(entry, entry)
    _descend(code, entry, fn, fn.code, [entry],
             lambda p: entry <= p < end,
             lambda p: not (entry <= p < end), set())
    _merge_tables(fn)
    assert fn.tables == [(0x32d9bf, 4, 8)]
    assert not fn.tail_jumps
    assert all(entry <= p < end for p in fn.code)
    return fn
def main():
    global ENTRIES
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--output',type=Path,required=True);ap.add_argument('--manifest',type=Path,required=True)
    ap.add_argument('--additional-entries',type=Path,default=Path(__file__).with_name('physics_live_support_tu15_entries.json'))
    a=ap.parse_args();assert sha(NEW_DEFAULT)==NEW_PIN
    assert Xbe(NEW_DEFAULT).read(0x25bb50,5)==bytes.fromhex('b001c20400')
    team_reset=_Code(Xbe(NEW_DEFAULT),'.text').at(0x15a4ab)
    assert team_reset.bytes.hex()=='e810feffff' and team_reset.operands[0].imm==0x15a2c0
    assert Xbe(NEW_DEFAULT).read(0x15a4b0,5)==bytes.fromhex('e8ebfcffff')
    assert Xbe(NEW_DEFAULT).read(0x15a253,5)==bytes.fromhex('e898acffff')
    assert struct.unpack('<I',Xbe(NEW_DEFAULT).read(0x468be8+0x68,4))[0]==0x1cb030
    additions=json.loads(a.additional_entries.read_text())
    assert additions['image_sha256']==NEW_PIN
    ENTRIES=tuple(sorted(set(ENTRIES)|{int(r['target'],16) for r in additions['entries']}))
    original=Xbe(NEW_DEFAULT);code=_Code(original,'.text')
    assert code.at(0x101db8).bytes.hex()=='e873700700'
    camera_selection=code.at(0x15850d)
    assert camera_selection.bytes.hex()=='baa05e2400'
    for entry,destination in ((0x381710,0x55d6e4),(0x381730,0x55d6e8),
                              (0x381750,0x55d6ec),(0x381770,0x55d6f0)):
        assert original.read(entry+8,9)==bytes.fromhex('f30f1105')+struct.pack('<I',destination)+b'\xc3'
    assert struct.unpack('<I',original.read(0x44b548,4))[0]==0x18b5c0
    assert struct.unpack('<I',original.read(0x44af3c,4))[0]==0x148d40
    assert struct.unpack('<I',original.read(0x44b308,4))[0]==0x1f4700
    assert struct.unpack('<I',original.read(0x44b310,4))[0]==0x1f4760
    assert struct.unpack('<II',original.read(0x473a00,8))==(0x1183f0,0x118430)
    assert struct.unpack('<I',original.read(0x44b44c,4))[0]==0x17e640
    assert struct.unpack('<I',original.read(0x44b454,4))[0]==0x17e700
    assert struct.unpack('<III',original.read(0x44b398,12))==(0x186cb0,0x31d400,0x186d30)
    assert struct.unpack('<III',original.read(0x44b350,12))==(0x2b480,0x2b5a0,0x2b520)
    assert original.read(0xba407,6)==bytes.fromhex('ff96c44b4700')
    assert struct.unpack('<8I',original.read(0x474bc4,32))==(0xbd8b0,0xc36a0,
        0x1d21e0,0x155820,0x1693ed,0x1611e0,0x2118a0,0x17e250)
    assert struct.unpack('<I',original.read(0x46d7c8,4))[0]==0x3835f0
    for site,target in ((0xd7b48,0xc1120),(0x15c89a,0xba3e0),(0x15c8a2,0xba490),
                        (0xba4e7,0xc0e90),(0xba53f,0x1cc390),
                        (0xba554,0x10dca0),(0xba55a,0xbe330),
                        (0x1410ac,0x168ba3),(0x1410c2,0x168bc5),
                        (0xc1182,0xd75a0),(0xd76bc,0x120920),(0xd76c3,0xd7fb0),(0xd7706,0x1346c0),
                        (0xc119a,0xb1840),(0xc11b6,0x10dbc0),(0xc11c9,0xc1080),(0xc11cf,0xb1a70),
                        (0x174654,0x3f4f0),(0x3f539,0x171440),
                        (0x1918d9,0x11ef70),(0x11f02c,0x1f2c70),
                        (0x152098,0x1613b0),(0x161401,0x1a8b50),
                        (0x15dbca,0x15d4f0),
                        (0x11ea20,0x171120),
                        (0x1281d,0x12ebe0),(0x191aaf,0x12ecf0),
                        (0x13aaff,0x14fec0),
                        (0x13ab49,0x179cd0),
                        (0x127f48,0x21efe0),(0x127f9b,0x11f5e0),
                        (0x128012,0x220550),(0x12801f,0x220ad0),
                        (0x12802c,0x223ea0),(0x12803e,0x2247b0),
                        (0x174933,0x16c620),(0x174a44,0x16c620)):
        i=code.at(site)
        assert i.mnemonic=='call' and i.operands[0].type==2 and i.operands[0].imm==target
    for row in additions['entries']:
        if 'source_table' in row:
            # Startup callbacks have a literal table owner, rather than a
            # direct CALL instruction. Authenticate the complete pointer.
            slot=int(row['source_table'],16)
            raw=original.read(slot,4)
            assert raw.hex()==row['source_pointer_hex']
            assert struct.unpack('<I',raw)[0]==int(row['target'],16)
            continue
        site=int(row.get('source_site',row.get('reached_site')),16)
        instruction=code.at(site)
        assert instruction.bytes.hex()==row['source_instruction_hex']
        assert instruction.mnemonic=='call' or instruction.mnemonic.startswith('j')
        if instruction.operands[0].type==2:
            assert instruction.operands[0].imm==int(row['target'],16)
        if dispatch:=row.get('source_dispatch'):
            # Literal TU1.5 unit-action descriptors retain the original four
            # callback ABIs. Registration proves bytes and the matching reader;
            # it does not assert that an unvisited action has executed.
            offset=dispatch['callback_offset']
            readers={0:(0xe8e57,0xe8e67),4:(0xe8dca,0xe8dde),
                     8:(0xe8ed1,0xe8ee1),12:(0xe8f31,0xe8f41)}
            reader,call=readers[offset]
            index=dispatch['index'];assert 0<=index<60
            bank=int(dispatch['bank'],16);assert bank==0x473d28
            slot=int(dispatch['pointer_slot'],16);assert slot==bank+index*4
            descriptor=int(dispatch['descriptor'],16)
            assert struct.unpack('<I',original.read(slot,4))[0]==descriptor
            raw=original.read(descriptor,16);assert raw.hex()==dispatch['descriptor_hex']
            assert struct.unpack_from('<I',raw,offset)[0]==int(row['target'],16)
            load=code.at(reader)
            assert reader==int(dispatch['reader'],16) and load.bytes.hex()==dispatch['reader_hex']
            assert load.mnemonic=='mov' and load.operands[1].type==3 and load.operands[1].mem.disp==bank
            assert site==call and instruction.operands[0].type!=2
            if offset:
                callback=code.at(reader+load.size)
                assert callback.mnemonic=='mov' and callback.operands[1].type==3 and callback.operands[1].mem.disp==offset
    entries={f'{p:08x}':p for p in ENTRIES};sites={};instructions={};addresses={};routines=[]
    for entry in ENTRIES:
        body=complete_body(code,entry)
        tables=[dict(disc=p,count=n) for p,width,n in body.tables if width==4]
        assert all(width in (1,4) for _,width,_ in body.tables)
        translations=[dict(address=p,width=width,count=n,raw_hex=original.read(p,width*n).hex())
            for p,width,n in body.tables if width==1]
        sites[f'{entry:08x}']=sorted(body.code);routines.append(dict(entry=entry,tables=tables,byte_tables=translations))
        for p in sorted(body.code):
            i=code.at(p);assert original.read(p,i.size)==bytes(i.bytes)
            instructions[f'{p:08x}']=p;addresses[p]=p;addresses[p+i.size]=p+i.size
            for op in i.operands:
                if op.type==2:addresses[op.imm&0xffffffff]=op.imm&0xffffffff
                if op.type==3:addresses[op.mem.disp&0xffffffff]=op.mem.disp&0xffffffff
    paired=dict(image='English TU1.5',original_sha256=NEW_PIN,complete_bodies=len(ENTRIES),
        entries=entries,body_sites=sites,instruction_map=instructions,
        address_map={f'{p:08x}':q for p,q in addresses.items()},routines=routines)
    a.correspondence=a.manifest.with_name('tu15-bodies.json')
    a.correspondence.parent.mkdir(parents=True,exist_ok=True)
    a.correspondence.write_text(json.dumps(paired,sort_keys=True,indent=2)+'\n')
    generate(a,paired,complete_listings=True,install_flight_property_query=True,install_codec_copy_rows=True,
             install_contact_predicate=True,install_object_record_ratio=True,install_node_function_progress=True,install_object_function_query=True,install_object_ratio_caller=True,install_object_function_scalar=True,install_indexed_datum_gate=True,
             install_object_component_tick=True,route_sound_duration=True,route_sound_promotion=True)
    from bind_native_tu15_heap_growth import install_native_tu15_heap_growth
    a.output.write_text(install_native_tu15_heap_growth(a.output.read_text(),(0x2dd367,0x2dd524,0x2ddeb9,0x2e0c80)))
    report=json.loads(a.manifest.read_text())
    report['generated_cpp_sha256']=sha(a.output)
    a.manifest.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
if __name__=='__main__':main()
