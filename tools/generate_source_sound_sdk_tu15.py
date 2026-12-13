#!/usr/bin/env python3
"""Compile authenticated whole TU1.5 SDK factory/accounting CPU bodies.

Native synchronization/storage/settings/hardware remain reached required owners.
No original positive settings/device/DSP result or free-counter value is supplied.
"""
import argparse,json,re
from hashlib import sha256
from pathlib import Path
from types import SimpleNamespace
from oracle_smg_firing_1_1 import Xbe,_Code,_trace
from research_mp_sandbox_update_functions import NEW_DEFAULT,NEW_PIN
from generate_physics_live_support_tu15 import generate,sha
CORE=(0x387877,0x383f7e,0x38780a,0x383d5f,0x387a32,0x38796c,0x384212,0x3876d1,0x386d4a,0x3841f0,0x37da9a,0x2e101c,0x33c29d,0x387baa,0x387bb5,0x38a988,0x38a993)
BOOT_MODE_BODY_SHA256 = {
    '8cda2f576ccf6491d4cce2b5e744fd5c7b7c89532c264459167a577fc87a79c8',  # checked-in resolver form
    'c54b21dcab619e0b93b2313567a9531661a051c1e29c1f9462d384ea7323ddc9',  # current generator form
}

def install_boot_mode_reader(source):
    match = re.search(r'^static void run_33c29d\(WorldState &s\) \{.*?^}', source, re.M | re.S)
    if match is None or sha256(match[0].replace('WorldState &s', 'STATE &s', 1).encode()).hexdigest() not in BOOT_MODE_BODY_SHA256:
        raise ValueError('TU1.5 boot-mode reader body changed')
    if source.count('s.required(0x37dabau,0x33c29du,false);') != 1 or source.count('case 0x33c29du:run_33c29d(s);break;') != 1:
        raise ValueError('TU1.5 boot-mode reader route changed')
    include = '#include "halo2/source_sound_sdk_tu15.hpp"\n'
    if source.count(include) != 1:
        raise ValueError('TU1.5 sound SDK header changed')
    replacement = '''static void run_33c29d(WorldState &s) {
    halo2::native_sound_sdk_get_speaker_config_detail::read_boot_mode(s);
}'''
    source = source[:match.start()] + replacement + source[match.end():]
    return source.replace(include, include + '#include "audio/native_tu15_sound_sdk_get_speaker_config.hpp"\n', 1)

class Code:
 def __init__(self,image):self.text=_Code(image,'.text');self.sound=_Code(image,'DSOUND')
 def inside(self,p):return self.text.inside(p)or self.sound.inside(p)
 def at(self,p):return(self.sound if self.sound.lo<=p<self.sound.hi else self.text).at(p)
def emit_sdk(a,entries):
 assert sha(NEW_DEFAULT)==NEW_PIN
 x=Xbe(NEW_DEFAULT);code=Code(x)
 for row,entry in ((0x46d7e4,0x387baa),(0x46d7e8,0x387bb5),(0x46d7ec,0x38a988),(0x46d7f0,0x38a993)):
  assert int.from_bytes(x.read(row,4),'little')==entry
 a.directory.mkdir(parents=True,exist_ok=True);sites={};instructions={};addresses={};routines=[]
 for entry in entries:
  body=_trace(code.sound if code.sound.lo<=entry<code.sound.hi else code.text,entry,set(entries));assert body.code and all(width==4 for _,width,_ in body.tables),(hex(entry),body)
  sites[f'{entry:08x}']=sorted(body.code);routines.append(dict(entry=entry,tables=[dict(disc=q,count=n)for q,_,n in body.tables],byte_tables=[]));listing=[]
  for pc in sorted(body.code):
   i=code.at(pc);assert bytes(i.bytes)==x.read(pc,i.size);listing.append(f'{pc:08x} {i.bytes.hex()} {i.mnemonic} {i.op_str}\n');instructions[f'{pc:08x}']=pc;addresses[pc]=pc;addresses[pc+i.size]=pc+i.size
   for o in i.operands:
    if o.type==2:addresses[o.imm&0xffffffff]=o.imm&0xffffffff
    elif o.type==3:addresses[o.mem.disp&0xffffffff]=o.mem.disp&0xffffffff
  (a.directory/f'{entry:08x}.asm').write_text(''.join(listing))
 correspondence=dict(image='English TU1.5',original_sha256=NEW_PIN,entries={f'{e:08x}':e for e in entries},body_sites=sites,instruction_map=instructions,address_map={f'{p:08x}':v for p,v in addresses.items()},routines=routines)
 path=a.directory/'bodies.json';path.write_text(json.dumps(correspondence,indent=2,sort_keys=True)+'\n')
 def sdk_boundary(i):
  mapping={0x388758:0x38a33a,0x38939b:0x38a37c}
  if i.address in mapping:
   site=i.address;target=mapping[site]
   assert i.mnemonic=='call' and i.operands[0].type==2 and i.operands[0].imm==target and i.size==5
   return (f's.push(0x{site:x}u,0x{site+5:x}u);'
           f'if(static_cast<LiveState &>(s).route_mapping_pool_to_owner)s.required(0x{site:x}u,0x{target:x}u,false);'
           f'else run_{target:x}(s);')
  if i.address!=0x37daba:return None
  assert i.mnemonic=='call'and i.operands[0].type==2 and i.operands[0].imm==0x33c29d and i.size==5
  # Preserve the full actual ABI at the data-dependent reader. Its complete
  # original body remains available, but no current boot-mode input is invented.
  return 's.push(0x37dabau,0x37dabfu);s.required(0x37dabau,0x33c29du,false);'
 generate(SimpleNamespace(output=a.output,manifest=a.directory/'generation.json',correspondence=path,additional_entries=Path(__file__)),correspondence,code_override=code,extra_instruction=sdk_boundary)
 s=a.output.read_text().replace('tools/generate_physics_live_support_tu15.py','tools/generate_source_sound_sdk_tu15.py').replace('halo2/physics_live_support_tu15.hpp','halo2/source_sound_sdk_tu15.hpp').replace('source_run_physics_live_support_tu15','source_run_sound_sdk_tu15').replace('source_physics_live_support_tu15_owns_entry','source_sound_sdk_tu15_owns_entry')
 s=s.replace('    using physics_world_runtime_detail::WorldState::WorldState;','    using physics_world_runtime_detail::WorldState::WorldState;\n    bool route_mapping_pool_to_owner{};',1)
 signature='const SourcePhysicsContactRuntimeServices &services,const O &observe) {'
 assert s.count(signature)==1
 s=s.replace(signature,'const SourcePhysicsContactRuntimeServices &services,const O &observe,bool route_mapping_pool_to_owner) {')
 loader='LiveState s{m,observe,services,image};s.load(abi);'
 assert s.count(loader)==1
 s=s.replace(loader,loader+'s.route_mapping_pool_to_owner=route_mapping_pool_to_owner;')
 sdk_entry='void source_run_sound_sdk_tu15(M &m,std::uint32_t entry,'
 assert s.count(sdk_entry)==1
 s=s.replace(sdk_entry,'static void run_sound_sdk(M &m,std::uint32_t entry,')
 lookup='bool source_sound_sdk_tu15_owns_entry('
 assert s.count(lookup)==1
 wrappers='''void source_run_sound_sdk_tu15(M &m,std::uint32_t entry,
    SourcePhysicsContactRuntimeAbi &abi,FP fp,
    const SourcePhysicsContactRuntimeServices &services,const O &observe) {
    run_sound_sdk(m,entry,abi,fp,services,observe,false);
}
void source_run_sound_sdk_native_mapping_tu15(M &m,std::uint32_t entry,
    SourcePhysicsContactRuntimeAbi &abi,FP fp,
    const SourcePhysicsContactRuntimeServices &services,const O &observe) {
    run_sound_sdk(m,entry,abi,fp,services,observe,true);
}
'''
 s=s.replace(lookup,wrappers+lookup)
 a.output.write_text(install_boot_mode_reader(s))
 return dict(bodies=len(entries),instructions=len(instructions))
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,default=Path('src/audio/source_sound_sdk_tu15_generated.cpp'));p.add_argument('--directory',type=Path,required=True);a=p.parse_args()
 paired_path=Path('analysis/multiplayer/integration/sound-capabilities-native/paired-v2/report.json')
 paired=json.loads(paired_path.read_text())
 entries=sorted(set(CORE)|{int(row['u5'],16)for row in paired['owners']});assert len(paired['owners'])==27
 counts=emit_sdk(a,entries)
 report=json.loads((a.directory/'generation.json').read_text());report.update(generated_cpp_sha256=sha(a.output),sdk_generator_sha256=sha(Path(__file__)),core_entries=list(CORE),required_platform_data_call=dict(instruction=0x37daba,target=0x33c29d,complete_reader_available=True,current_native_value_supplied=False),accounting_correspondence_sha256=sha(paired_path));(a.directory/'generation.json').write_text(json.dumps(report,indent=2,sort_keys=True)+'\n');print(json.dumps(counts))
if __name__=='__main__':main()
