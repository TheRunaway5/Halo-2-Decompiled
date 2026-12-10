#!/usr/bin/env python3
"""Generate authenticated TU1.5 entry/site bindings for phantom/world composition."""
import argparse,csv,json
from oracle_smg_firing_1_1 import Xbe,_Code,_trace
from research_mp_sandbox_update_functions import NEW_DEFAULT,NEW_PIN
from generate_phantom_force_tu15_20261011 import REGS
import struct
from pathlib import Path
from research_phantom_world_tu15_20261011 import ROOT,sha
def lower_bodies(report):
 assert sha(NEW_DEFAULT)==NEW_PIN
 image=Xbe(NEW_DEFAULT);code=_Code(image,'.text');entries={r['entry'] for r in report['tu15_new_owners']}
 starts={int(r['address'],16) for r in csv.DictReader((ROOT/'analysis/multiplayer/title-update-1.5/decompiled/functions.tsv').open(),delimiter='\t')}
 def addr(i,op):
  assert op.type==3 and not op.mem.segment
  parts=[f'0x{op.mem.disp&0xffffffff:x}u']
  if op.mem.base:parts.append(f's.gp[{REGS[i.reg_name(op.mem.base)][0]}]')
  if op.mem.index:parts.append(f's.gp[{REGS[i.reg_name(op.mem.index)][0]}]*{op.mem.scale}u')
  return '('+'+'.join(parts)+')'
 def get(i,op):
  if op.type==2:return f'0x{op.imm&0xffffffff:x}u'
  if op.type==3:return f'r(s.memory,{addr(i,op)},{op.size})'
  name=i.reg_name(op.reg)
  if name.startswith('xmm'):return f's.xmm[{name[3:]}]'
  if name.startswith('st('):return f's.fp.st({name[3:-1]})'
  index,n,shift=REGS[name];return f's.reg({index},{n},{shift})'
 def put(i,op,value):
  if op.type==3:return f'w(s.memory,s.observe,0x{i.address:x}u,{addr(i,op)},{op.size},{value});'
  name=i.reg_name(op.reg)
  if name.startswith('xmm'):return f's.xmm[{name[3:]}]={value};'
  if name.startswith('st('):return f's.fp.st({name[3:-1]})={value};'
  index,n,shift=REGS[name];return f's.set({index},{value},{n},{shift});'
 def scalar(i,op):return f'_mm_set_ss(f({get(i,op)}))' if op.type==3 else get(i,op)
 def xf(i,op):
  if op.type==1:return get(i,op)
  assert op.type==3 and op.size==4
  return f'ext(f({get(i,op)}))'
 def emit(i):
  op=i.operands;mn=i.mnemonic
  if mn=='push':return f's.push(0x{i.address:x}u,{get(i,op[0])});'
  if mn=='pop':return put(i,op[0],'s.pop()')
  if mn=='ret':return f's.pop();s.gp[4]+={op[0].imm if op else 0}u;return;'
  if mn in ('mov','movzx','movsx'):
   value=get(i,op[1])
   if mn=='movsx':value=f'sign_extend({value},{op[1].size})'
   return put(i,op[0],value)
  if mn=='lea':return put(i,op[0],addr(i,op[1]))
  if mn=='imul' and len(op)==1:return f'{{const auto x=std::int64_t(si(s.gp[0]))*si({get(i,op[0])});s.gp[0]=std::uint32_t(x);s.gp[2]=std::uint32_t(std::uint64_t(x)>>32u);s.flags.cf=s.flags.of=x!=std::int64_t(si(s.gp[0]));}}'
  if mn=='imul':return put(i,op[0],f's.flags.product({get(i,op[-2])},{get(i,op[-1])})')
  if mn=='nop':return ';'
  if mn in ('shr','sar'):return put(i,op[0],f's.flags.right({get(i,op[0])},{get(i,op[1])},{op[0].size},{str(mn=="sar").lower()})')
  if mn=='not':return put(i,op[0],f'~({get(i,op[0])})')
  if mn=='neg':return put(i,op[0],f's.flags.minus(0,{get(i,op[0])},{op[0].size})')
  if mn=='sbb':return put(i,op[0],f's.flags.borrow({get(i,op[0])},{get(i,op[1])},{op[0].size})')
  if mn in ('inc','dec'):return put(i,op[0],f's.flags.increment({get(i,op[0])},{op[0].size},{str(mn=="dec").lower()})')
  if mn=='shl':return put(i,op[0],f's.flags.shift({get(i,op[0])},{get(i,op[1])},{op[0].size})')
  if mn in ('and','test','xor','or'):
   value=f's.flags.logic(({get(i,op[0])}){dict(xor="^",or_="|").get(mn if mn!="or" else "or_","&")}({get(i,op[1])}),{op[0].size})'
   return value+';' if mn=='test' else put(i,op[0],value)
  if mn in ('add','sub','cmp'):
   value=f's.flags.{"plus" if mn=="add" else "minus"}({get(i,op[0])},{get(i,op[1])},{op[0].size})'
   return value+';' if mn=='cmp' else put(i,op[0],value)
  if mn in ('addps','mulps'):return put(i,op[0],f'{dict(addps="_mm_add_ps",mulps="_mm_mul_ps")[mn]}({get(i,op[0])},{get(i,op[1])})')
  if mn=='shufps':return put(i,op[0],f'_mm_shuffle_ps({get(i,op[0])},{get(i,op[1])},{op[2].imm})')
  if mn=='xorps':return put(i,op[0],f'_mm_xor_ps({get(i,op[0])},{get(i,op[1])})')
  if mn=='movaps':
   if op[0].type==3:return f'vw(s.memory,s.observe,0x{i.address:x}u,{addr(i,op[0])},{get(i,op[1])});'
   return put(i,op[0],f'v(s.memory,{addr(i,op[1])})' if op[1].type==3 else get(i,op[1]))
  if mn=='movss':
   if op[0].type==3:return put(i,op[0],f'u(_mm_cvtss_f32({get(i,op[1])}))')
   return put(i,op[0],scalar(i,op[1]) if op[1].type==3 else f'_mm_move_ss({get(i,op[0])},{get(i,op[1])})')
  if mn in ('subss','addss','mulss','divss'):return put(i,op[0],f'{dict(subss="_mm_sub_ss",addss="_mm_add_ss",mulss="_mm_mul_ss",divss="_mm_div_ss")[mn]}({get(i,op[0])},{scalar(i,op[1])})')
  if mn=='cvtsi2ss':return put(i,op[0],f'_mm_cvtsi32_ss({get(i,op[0])},si({get(i,op[1])}))')
  if mn=='fld':return f's.fp.push({xf(i,op[0])});s.fp.status&=~0x200u;'
  if mn=='fabs':return 's.fp.st(0)=std::fabs(s.fp.st(0));'
  if mn=='fsqrt':return 's.fp.st(0)=root(s.fp.st(0));'
  if mn=='fcompi':return f's.compare_and_pop({get(i,op[0])});'
  if mn=='fstp':
   value='s.fp.st(0)' if op[0].type==1 else 'u(spill(s.fp.st(0)))'
   return put(i,op[0],value)+'s.fp.pop();'
  if mn in ('fmul','fadd'):return f's.fp.st(0)={dict(fmul="mul",fadd="add")[mn]}(s.fp.st(0),{xf(i,op[0])});'
  if mn=='faddp':return put(i,op[0],f'add({get(i,op[0])},s.fp.st(0))')+'s.fp.pop();'
  if mn=='cvttss2si':return put(i,op[0],f'std::uint32_t(_mm_cvttss_si32({scalar(i,op[1])}))')
  if mn=='fistp':return put(i,op[0],'integer_spill_observed(s)')+'s.fp.pop();'
  if mn in ('sete','setne'):return put(i,op[0],'s.flags.zf' if mn=='sete' else '!s.flags.zf')
  if mn in ('cmovg','cmovle'):
   condition='!s.flags.zf&&(s.flags.sf==s.flags.of)' if mn=='cmovg' else 's.flags.zf||(s.flags.sf!=s.flags.of)'
   return '{const auto x='+get(i,op[1])+';if('+condition+'){'+put(i,op[0],'x')+'}}'
  if mn in ('rep stosd','rep stosb','rep movsd'):
   width=1 if mn=='rep stosb' else 4
   if mn=='rep movsd':value='r(s.memory,s.gp[6],4)';increment='s.gp[6]+=delta;'
   else:value='s.gp[0]';increment=''
   return f'while(s.gp[1]){{const auto x={value};w(s.memory,s.observe,0x{i.address:x}u,s.gp[7],{width},x);const auto delta=(s.other_flags&1024u)?{(0x100000000-width)}u:{width}u;s.gp[7]+=delta;{increment}--s.gp[1];if(s.services.instruction)s.services.instruction(0x{i.address:x}u);}}'
  if mn in ('comiss','ucomiss'):return f's.flags.scalar_compare({get(i,op[0])},{scalar(i,op[1])},{str(mn=="ucomiss").lower()});'
  if mn=='lahf':return 's.set(0,s.flags.bits()|2u,1,8);'
  if mn in ('je','jne','jbe','jge','jl','jle','jg','ja','jae','jb','jns','js','jp','jnp'):
   condition={'jp':'s.flags.pf','jnp':'!s.flags.pf','js':'s.flags.sf','jb':'s.flags.cf','jns':'!s.flags.sf','ja':'!s.flags.cf&&!s.flags.zf','jae':'!s.flags.cf','je':'s.flags.zf','jne':'!s.flags.zf','jbe':'s.flags.cf||s.flags.zf','jge':'s.flags.sf==s.flags.of','jl':'s.flags.sf!=s.flags.of','jle':'s.flags.zf||(s.flags.sf!=s.flags.of)','jg':'!s.flags.zf&&(s.flags.sf==s.flags.of)'}[mn]
   return f'if({condition})goto L{op[0].imm:x};'
  if mn=='jmp' and op[0].type==3:
   table=op[0].mem.disp;assert table in tables
   targets=struct.unpack('<'+'I'*tables[table],image.read(table,4*tables[table]));assert set(targets)<=current_sites
   return 'switch('+get(i,op[0])+'){'+''.join(f'case 0x{x:x}u:goto L{x:x};' for x in sorted(set(targets)))+'default:throw std::runtime_error("Required TU1.5 phantom world dispatch target unavailable");}'
  if mn=='jmp':
   assert op[0].type==2;target=op[0].imm
   if target in current_sites:return f'goto L{target:x};'
   if target in entries:return f'run_{target:x}(s);return;'
   return f's.required(0x{i.address:x}u,0x{target:x}u,true);return;'
  if mn=='call':
   if op[0].type==2 and op[0].imm in entries:
    return f's.push(0x{i.address:x}u,0x{i.address+i.size:x}u);run_{op[0].imm:x}(s);'
   return '{const auto target='+get(i,op[0])+f';s.push(0x{i.address:x}u,0x{i.address+i.size:x}u);s.required(0x{i.address:x}u,target,false);'+'}'
  raise AssertionError((hex(i.address),mn,i.op_str))
 tables={t['address']:t['count'] for row in report['tu15_new_owners'] for t in row['tables'] if t['width']==4}
 for row in report['tu15_new_owners']:
  for t in row['tables']:assert image.read(t['address'],t['width']*t['count']).hex()==t['raw_hex']
 bodies=[]
 for entry in sorted(entries):
  body=[code.at(p) for p in sorted(_trace(code,entry,starts).code)]
  current_sites={i.address for i in body}
  targets={i.operands[0].imm for i in body if i.mnemonic.startswith('j') and i.operands[0].type==2 and i.operands[0].imm in current_sites}
  for i in body:
   if i.mnemonic=='jmp' and i.operands[0].type==3:
    table=i.operands[0].mem.disp;targets.update(struct.unpack('<'+'I'*tables[table],image.read(table,4*tables[table])))
  lines=[]
  for i in body:
   label=f'L{i.address:x}: ' if i.address in targets else ''
   lines.append(label+f'if(s.services.instruction)s.services.instruction(0x{i.address:x}u); '+emit(i))
  bodies.append(f'void run_{entry:x}(MathState &s) {{\n'+'\n'.join(lines)+'\nthrow std::runtime_error("TU1.5 phantom world fell outside authenticated CFG");\n}')

 return ''.join(f'void run_{e:x}(MathState &);\n' for e in sorted(entries))+'\n\n'.join(bodies)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--research',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--manifest',type=Path,required=True);a=p.parse_args()
 r=json.loads(a.research.read_text());assert r['extension_tool_sha256']==sha(ROOT/'tools/research_phantom_world_tu15_20261011.py')
 def table(name,rows):
  return f'constexpr std::array<Binding,{len(rows)}> {name}={{{{\n'+''.join(f'{{0x{p:x}u,0x{q:x}u}},\n' for p,q in sorted(rows))+'}};\n'
 text='''// Generated static source address bindings; no original code or decoder.
#include "halo2/physics_phantom_world_tu15.hpp"
#include "halo2/physics_world_runtime.hpp"
#include "physics/runtime/native_tu15_body_destruction_frame.hpp"
#include "physics/runtime/native_tu15_lazy_heap_abi.hpp"
#include "physics/runtime/native_tu15_main_heap_abi.hpp"
#include "physics/runtime/native_tu15_raw_allocator_abi.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
namespace halo2 {
namespace {
using namespace physics_vehicle_motion_math_detail;
std::uint32_t sign_extend(std::uint32_t x,unsigned n) {
 if(n==1)return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
 if(n==2)return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
 throw std::runtime_error("Unverified TU1.5 sign-extension width");
}
using Binding=PhysicsInstructionRemapTu15::Binding;
'''
 text+=lower_bodies(r)+'\n'
 for name,key in (('vehicle_sites','vehicle_instruction_ids'),('world_sites','world_instruction_ids')):
  text+=table(name,[(int(p,16),q) for p,q in r[key].items()])
 for name,key in (('vehicle_entries','vehicle_entry_ids'),('world_entries','world_entry_ids')):
  text+=table(name,[(q,int(p,16)) for p,q in r[key].items()])
 text+=table('new_entries',[(p['entry'],p['entry']) for p in r['tu15_new_owners']])
 text+='''template<std::size_t N> const Binding *find(const std::array<Binding,N> &bank,std::uint32_t key) {
 const auto i=std::lower_bound(bank.begin(),bank.end(),key,[](const auto &row,auto p){return row.key<p;});
 return i!=bank.end()&&i->key==key?&*i:nullptr;
}
template<std::size_t N> std::uint32_t site(const std::array<Binding,N> &bank,std::uint32_t key) {
 const auto p=find(bank,key);if(!p)throw std::runtime_error("Unbound TU1.5 phantom/world source observation");return p->value;
}
struct Composition {
 SourcePhysicsFactoryFloatingPoint &fp;
 const SourcePhysicsContactRuntimeServices &services;
 const SourcePhysicsContactRecordObserver &observe;
 void required(SourcePhysicsContactMemory &m,const SourcePhysicsContactRuntimeCall &call,SourcePhysicsContactRuntimeAbi &abi) {
  if(owns_native_entry(call.target) && native(m,call.target,abi))return;
  if(const auto p=find(vehicle_entries,call.target)){vehicle(m,p->value,abi);return;}
  if(const auto p=find(world_entries,call.target)){world(m,p->value,abi);return;}
  if(!services.required_owner)throw std::runtime_error("Required original contact runtime callee unavailable");
  services.required_owner(m,call,abi,observe);
 }
 template<std::size_t N> SourcePhysicsContactRuntimeServices bound(const std::array<Binding,N> &sites, bool selected = false) {
  auto result=services;
  if(!selected)result.instruction=PhysicsInstructionRemapTu15{&services,sites};
  result.required_owner=[&,bank=&sites](auto &m,const auto &call,auto &abi,const auto &){
   auto actual=call;actual.instruction=site(*bank,call.instruction);required(m,actual,abi);
  };
  return result;
 }
 template<std::size_t N> SourcePhysicsContactRecordObserver observer(const std::array<Binding,N> &sites) {
  if(!observe)return {};
  return [&,bank=&sites](const auto &store){auto actual=store;actual.instruction=site(*bank,store.instruction);observe(actual);};
 }
 static bool owns_native_entry(std::uint32_t entry) {
  return native_tu15_body_destruction_frame::owns(entry)||find(new_entries,entry)||
     entry==native_tu15_default_heap_entry||
     entry==native_main_heap_detail::raw_allocate_entry||entry==native_main_heap_detail::raw_release_entry||
     entry==native_raw_allocator_detail::allocation_entry||entry==native_raw_allocator_detail::tagged_allocation_entry;
 }
 bool native(SourcePhysicsContactMemory &m,std::uint32_t entry,SourcePhysicsContactRuntimeAbi &abi) {
  auto native_services=services;
  native_services.required_owner=[&](auto &memory,const auto &call,auto &state,const auto &){required(memory,call,state);};
  FpScope scope(fp);MathState s{m,observe,native_services,SourcePhysicsContactImage::TitleUpdate15};s.load(abi);
  const auto child=[](auto &state,auto target,auto site,bool tail){state.required(site,target,tail);};
  try {switch(entry) {
'''+''.join(f'case 0x{p["entry"]:x}u:run_{p["entry"]:x}(s);break;\n' for p in r['tu15_new_owners'])+'''
   case native_raw_allocator_detail::allocation_entry:
    if(!native_raw_allocator_detail::allocate(s,child))return false;
    break;
   case native_raw_allocator_detail::tagged_allocation_entry:
    if(!native_raw_allocator_detail::allocate_tagged(s,child))return false;
    break;
   case native_main_heap_detail::raw_allocate_entry:
    native_main_heap_detail::allocate_raw(s,child);break;
   case native_tu15_default_heap_entry:
    if(!native_lazy_heap_detail::run_initialized(s))return false;
    break;
   case native_main_heap_detail::raw_release_entry:
    native_main_heap_detail::release_raw(s,child);break;
   default:native_tu15_body_destruction_frame::run(s,entry);break;
  }}catch(...) {abi=s.save();fp={control_word(),_mm_getcsr()};throw;}
  abi=s.save();fp={control_word(),_mm_getcsr()};return true;
 }
 void vehicle(SourcePhysicsContactMemory &m,std::uint32_t entry,SourcePhysicsContactRuntimeAbi &abi) {
  source_run_physics_phantom_force_tu15_runtime(m,entry,abi,fp,bound(vehicle_sites),observer(vehicle_sites));
 }
 void world(SourcePhysicsContactMemory &m,std::uint32_t entry,SourcePhysicsContactRuntimeAbi &abi) {
  // Activation, array growth, motion snapshots and heap operations use native TU1.5 PCs.
  // Required-owner call sites still use the World's canonical dispatch ABI.
  try {
   if(entry==0x3131c0u || entry==0x2df780u || entry==0x1d29a0u || entry==0x22e420u ||
      entry==0x22e380u || entry==0x22e1d0u || entry==0x22e950u || entry==0x148a10u) {
    source_run_physics_world_runtime_selected_observations(m,entry,abi,
        SourcePhysicsContactImage::TitleUpdate15,fp,bound(world_sites,true),observe);
   } else {
    source_run_physics_world_runtime(m,entry,abi,
        SourcePhysicsContactImage::TitleUpdate15,fp,bound(world_sites),observer(world_sites));
   }
  }
  catch(...) {if(abi.floating_point)fp=*abi.floating_point;throw;}
  if(abi.floating_point)fp=*abi.floating_point;
 }
};
} // namespace
void source_run_physics_phantom_world_tu15_runtime(SourcePhysicsContactMemory &m,std::uint32_t entry,
 SourcePhysicsContactRuntimeAbi &abi,SourcePhysicsFactoryFloatingPoint &fp,
 const SourcePhysicsContactRuntimeServices &services,const SourcePhysicsContactRecordObserver &observe) {
 Composition composition{fp,services,observe};
 if(Composition::owns_native_entry(entry) && composition.native(m,entry,abi))return;
 if(const auto p=find(vehicle_entries,entry)){composition.vehicle(m,p->value,abi);return;}
 if(const auto p=find(world_entries,entry)){composition.world(m,p->value,abi);return;}
 throw std::runtime_error("Required TU1.5 phantom/world entry unavailable");
}
} // namespace halo2
'''
 from native_phantom_island_replacements import install
 text,native_islands=install(text,text)
 if native_islands!=['1d9ec0']:raise ValueError('Unpinned TU1.5 phantom component island query')
 a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(text)
 a.manifest.parent.mkdir(parents=True,exist_ok=True);a.manifest.write_text(json.dumps(dict(schema=1,parity_target='English TU1.5 only',
  generator_sha256=sha(__file__),research_sha256=sha(a.research),generated_cpp_sha256=sha(a.output),
  vehicle_sites=len(r['vehicle_instruction_ids']),world_sites=len(r['world_instruction_ids']),
  source_observations_normalized_per_owner=True,new_physics_implementations=True,new_bodies=len(r['tu15_new_owners']),new_sites=len(r['new_sites']),production_opcode_decoder=False,
  production_original_code_execution=False,older_image_executed=False),sort_keys=True,indent=2)+'\n')
 print(json.dumps(dict(generated_cpp_sha256=sha(a.output),manifest_sha256=sha(a.manifest))))
if __name__=='__main__':main()
