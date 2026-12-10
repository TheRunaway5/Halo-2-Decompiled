#!/usr/bin/env python3
"""Compare native object-deletion owners with unchanged physical TU1.5.

Full helper/low-pressure returns and genuine first object-service boundaries
are separate. No object collection outcome or old private register image is
supplied. Every compiler/original product belongs to HALO2_TEST_SCRATCH.
"""
import argparse,copy,hashlib,json,os,shutil,struct,subprocess,sys
from pathlib import Path
from capstone import CS_AC_READ,CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM
import validate_native_island_agent_phase_tu15 as physical
from oracle_smg_firing_1_1 import ROOT,Xbe,_Code
from research_mp_sandbox_update_functions import NEW_DEFAULT,NEW_PIN
from generate_physics_live_support_tu15 import complete_body
OWNERS=(0xba570,0xbbd10,0xbbd50,0xbaba0,0xc10c0,0x15dc40,0xbd980,0x10fd90,0x10e4b0,0xb1c90,0x10df30,0xbbbc0,0xe7160,0x10f300,0x2f30f0,0xb9390,0xb7f00,0xd2ec0,0x8d310,0x8d380,0x8eb10,0x8eb60,0x8ed10,0xa3600,0xa36d0,0xaeb20,0xa4ef0,0xa5a90,0xa7190,0xafd40)
OWNERS+= (0x334070,0x335ef0,0x333f40,0x336b00,0x337950,0x338420,0x337aa0,0x339240)
OWNERS+= (0x337780,0x3382d0,0x339a80,0x3393a0,0x3399c0,0x339260)
OWNERS+= (0x3353a0,0x339ad0,0x338f60,0x339840,0x3370d0,0x3397c0,0x339080,0x339150,0x338fb0,
          0x338b80,0x3399a0,0x339b20,0x339d10,0x1ab610)
BACKEND='unchanged-tu15-native-object-deletion-v1'
BASE,POOL,ROWS,OBJECT,STATE,MODE,PLAYERS,TRACK,SCHEDULE,CLOCK,REFS,TAGS,DEPENDENTS=0x1000000,0x1000100,0x1001000,0x1003000,0x1000800,0x1000600,0x1007000,0x1000900,0x1000a00,0x1000b00,0x1000c00,0x1000d00,0x100b000
DATUM=0x12340002
SESSION,SIMULATION,ENTITY_RECORDS=0x1020000,0x1021000,0x1030000
TYPE_DIRECTORY,TYPE_DEFINITIONS=0x474b90,0x473e48
ENTITY_WORLD_VTABLE=0x45ca28
ENTITY_TYPES=0x1040000
def sha(p):return hashlib.file_digest(Path(p).open('rb'),'sha256').hexdigest()
def save(p,v):p.write_text(json.dumps(v,indent=2,sort_keys=True)+'\n')
def network_entity_types(image,code):
 rows=[]
 for index in range(17):
  constructor=code.at(0x85e70+index*7)
  destination,source=constructor.operands
  assert destination.type==X86_OP_MEM and constructor.reg_name(destination.mem.base)=='eax'
  assert destination.mem.disp==4+index*4
  definition=source.imm
  vtable=struct.unpack('<I',image.read(definition,4))[0]
  owner=struct.unpack('<I',image.read(vtable+0x60,4))[0]
  rows.append((definition,vtable,owner))
 assert [owner for _,_,owner in rows]==[0xaeb20]*6+[0xa4ef0,0xa5a90,0xa7190]+[0xafd40]*8
 return rows

def original_allocator_fixture(image,scratch):
 # The game's boot and allocation owners produce all live allocator inputs.
 # Only their pinned XBE text can execute during this isolated setup.
 root=scratch/'original-replication-allocator';root.mkdir()
 arena,wrapper,allocator,size=0x5000000,0x6000000,0x6000100,0x1000000
 text=next(section for section in image.sections if section.name=='.text')
 original_observer,original_boundary=physical.observer_source,physical.boundary
 def setup_observer():
  source=original_observer().replace('count<10000','count<200000')
  original='check(site!=sites.end(),"Original pose escaped authenticated complete bodies");'
  assert source.count(original)==1
  return source.replace(original,f'''if(site==sites.end()){{
    check(pc>={text.va}u&&pc<{text.va+text.rsize}u,"Allocator setup escaped original XBE text");
    request(PTRACE_SINGLESTEP,child.pid); wait();
    check(WIFSTOPPED(status)&&WSTOPSIG(status)==SIGTRAP,"Allocator setup original execution fault");
    continue;
  }}''')
 def bank(address,data):return dict(address=address,before=data.hex())
 def output(banks,address,size):
  for row in banks:
   offset=address-row['address']
   if 0<=offset<=len(row['after'])//2-size:return bytes.fromhex(row['after'][offset*2:(offset+size)*2])
  raise AssertionError(f'setup did not supply {address:x}+{size:x}')
 def word(banks,address):return struct.unpack('<I',output(banks,address,4))[0]
 def invoke(name,entry,registers,arguments,stop,banks):
  case=dict(name=name,entry=entry,receiver=0,entry_registers=registers,arguments=arguments,banks=banks,
            before_fp=[0x27f,0,0x1f80],stop_pc=stop)
  return physical.physical(image,dict(sites=[],boundaries=[],regions=[]),[case],root)[0]
 banks=[bank(arena,b'\xcd'*size),bank(wrapper,b'\xa5'*0x1000)]
 for section in image.sections:
  if section.name in ('.rdata','.data'):
   raw=image.section_bytes(section)
   banks.append(bank(section.va,raw+bytes(section.vsize-len(raw))))
 try:
  physical.observer_source=setup_observer;physical.boundary=lambda case,observed:None
  boot=invoke('original_allocator_boot',0x85a89,dict(esi=arena,ebx=allocator,ebp=wrapper),[0,0,0,0,size],0x85b39,banks)
  assert word(boot['banks'],0x4e5458)==wrapper and word(boot['banks'],wrapper)==allocator
  assert word(boot['banks'],allocator)==0x460a78 and word(boot['banks'],wrapper+0xc)==10
  banks=[dict(address=row['address'],before=row['after'])for row in boot['banks']]
  allocation=invoke('original_allocator_payload',0x85e30,dict(edi=40),[],physical.STOP,banks)
  banks=[dict(address=row['address'],before=row['after'])for row in allocation['banks']]
  peer=invoke('original_allocator_peer_payload',0x85e30,dict(edi=40),[],physical.STOP,copy.deepcopy(banks))
  large=invoke('original_allocator_large_payload',0x85e30,dict(edi=65536),[],physical.STOP,banks)
 finally:
  physical.observer_source,physical.boundary=original_observer,original_boundary
 payload=allocation['boundary_gp'][0]
 result=allocation['banks']
 assert arena+0x1000<=payload<arena+size
 state=word(result,allocator+0xc)
 assert output(result,state+1,1)==b'\x01'
 pool=word(result,state+0x44)
 search=word(result,state+0x50)
 assert arena<=pool<arena+size and arena<=state<arena+size
 def allocator_slices(banks):
  return {address:output(banks,address,width)for address,width in
          ((0x4e5458,4),(wrapper,16),(allocator,0x34),(0x460a64,0x1c),(0x46f220,1),(arena,0x40000))}
 slices=allocator_slices(result)
 large_payload=large['boundary_gp'][0]
 peer_payload=peer['boundary_gp'][0]
 assert arena+0x1000<=large_payload<arena+size and large_payload!=payload
 assert peer_payload==payload+40
 assert word(result,wrapper+4)==1 and word(peer['banks'],wrapper+4)==2
 proof=dict(boot_entry=0x85a89,boot_stop=0x85b39,boot_instructions=boot['original_instructions'],
            allocation_entry=0x85e30,allocation_virtual=0x3343c0,allocation_instructions=allocation['original_instructions'],
            wrapper=wrapper,allocator=allocator,state=state,pool=pool,search_state=search,payload=payload,
            initial_arena_bytes=size,requested_payload_bytes=40,source_supplied_allocator_state=False,
            large_payload=large_payload,large_allocation_instructions=large['original_instructions'],
            peer_payload=peer_payload,peer_allocation_instructions=peer['original_instructions'],
            original_wrapper_live_counts=[1,2])
 return payload,slices,proof,large_payload,allocator_slices(large['banks']),peer_payload,allocator_slices(peer['banks'])

def metadata(image):
 code=_Code(image,'.text');registers={n:i for i,n in enumerate(('eax','ecx','edx','ebx','esp','ebp','esi','edi'))};sites=[];counts=[];pins={}
 assert code.at(0x85838).op_str=='dword ptr [esi + 0x2098], 0x45ca28'
 assert code.at(0x6a0c0).op_str=='edi, [eax + 0x2098]'
 assert code.at(0x6a0cc).op_str=='dword ptr [edi + 0xc], eax'
 assert code.at(0x6a0cf).op_str=='dword ptr [edi + 0x10], ebp'
 assert code.at(0x6a0d4).op_str=='dword ptr [eax], edi'
 assert struct.unpack('<3I',image.read(ENTITY_WORLD_VTABLE+0x28,12))[::2]==(0x8eb10,0x8eb60)
 for entry in OWNERS:
  body=complete_body(code,entry);counts.append(len(body.code));listing=[]
  for pc in sorted(body.code):
   i=code.at(pc);listing.append(f'{pc:x} {i.bytes.hex()} {i.mnemonic} {i.op_str}\n');ops=[]
   for op in i.operands:
    if op.type!=X86_OP_MEM or i.mnemonic=='lea' or i.mnemonic.startswith('prefetch'):continue
    if op.mem.segment:
     assert i.reg_name(op.mem.segment)=='fs'
     continue
    base,index=i.reg_name(op.mem.base),i.reg_name(op.mem.index)
    ops.append(dict(base=registers.get(base,-1),index=registers.get(index,-1),scale=op.mem.scale,displacement=op.mem.disp&0xffffffff,bytes=op.size,read=bool(op.access&CS_AC_READ)or i.mnemonic=='test',write=bool(op.access&CS_AC_WRITE)))
   sites.append(dict(instruction=pc,operands=ops))
  pins[hex(entry)]=hashlib.sha256(''.join(listing).encode()).hexdigest()
 assert counts==[60,19,22,32,29,18,70,27,120,22,31,61,18,45,3,26,36,12,42,84,19,3,67,39,116,19,66,19,4,20,
                 45,49,44,67,136,11,65,7,174,99,32,96,13,56,109,26,24,17,119,23,3,23,14,132,13,42,27,47],counts
 return dict(sites=sites,body_sites=counts,listing_sha256=pins,
             boundaries=[0xc0f60,0xba910,0x1d30a0,0x1ce340,0x1d9f10,0xb7e50,0x1f5620,0xe3e20,0xafd4f,
                         0x334f40,0x339b2f,0x33831a,0x2dc124],regions=[])
def cases(image,allocator_fixture=None):
 rows=[]
 entity_types=network_entity_types(image,_Code(image,'.text'))
 def make(name,entry=0xba570,header=0,flags=0,typ=0,parent=0xffffffff,tracking=0xffff,player=0xff,mode=1,reference=0,schedule=False,enabled=False,ticks=0xffffffff,ancestor_flags=0,tag_flags=0,dependent=False,entity=0xffffffff,network_mode=0,entity_flags=0,acknowledgements=0,notification_slots=0,notification_rows=((1,0,0),),notification_head='target',links=(),active_type=None,active_variant=True,matched_slot=15,nested_datum=0xffffffff,payload_slots=(),peer_live=False,projectile_index=0xffff,projectile_slot=0,controller=0):
  banks={BASE:bytearray(0x12000)}
  for p,n in[(0x4ecbd0,4),(0x4ecc20,4),(0x4f3218,4),(0x4f63b8,4),(0x4eaba0,4),(0x4eabc4,4),(0x51df54,4),(0x51daf4,4),(0x4f0414,4),(0x51daf0,4),(0x46e468,1),(0x52be70,8)]:banks[p]=bytearray(n)
  def put(p,v,width=4):
   lo=next(lo for lo,b in banks.items()if lo<=p and p+width<=lo+len(b));banks[lo][p-lo:p-lo+width]=(v&((1<<(width*8))-1)).to_bytes(width,'little')
  for p,v in[(0x4ecbd0,POOL),(0x4ecc20,STATE),(0x4f3218,MODE),(0x4f63b8,PLAYERS),(0x4eaba0,TRACK),(0x4eabc4,SCHEDULE),(0x51df54,CLOCK),(0x51daf4,REFS),(0x4f0414,TAGS),(0x51daf0,DEPENDENTS),(0x52be70,BASE+0x11000),(0x52be74,controller)]:put(p,v)
  put(POOL+0x44,ROWS);put(POOL+0x24,12);put(POOL+0x38,3);put(POOL+0x48,BASE+0xf00);put(BASE+0xf00,7);put(STATE+0x48,5);put(STATE+0x54,BASE+0x10000);put(MODE+0xc,mode,1);put(CLOCK+8,100);put(TAGS+8,BASE+0xa000);put(BASE+0xa002,tag_flags,1)
  for k in range(3):
   obj=OBJECT+k*0x1000;put(ROWS+k*12,0x1234,2);put(ROWS+k*12+8,obj);put(obj+0x14,0xffffffff);put(obj+0x1c,0xffffffff);put(obj+0x1a,0xffff,2);put(obj+0xac,0xffff,2);put(obj+0xaf,0xff,1);put(obj+0xd4,0xffffffff)
  target=OBJECT+0x2000;put(ROWS+26,header,1);put(ROWS+27,typ,1);put(target+4,flags|(0x4000 if schedule else 0));put(target+0x14,parent);put(target+0xac,tracking,2);put(target+0xaf,player,1);put(target+0xc0,reference,2);put(target+0xd4,entity);put(target+0xaa,typ,1)
  if entity!=0xffffffff:
   banks.update({0x4dc04c:bytearray(4),SESSION:bytearray(12),TYPE_DIRECTORY:bytearray(image.read(TYPE_DIRECTORY,13*4)),
                 TYPE_DEFINITIONS:bytearray(image.read(TYPE_DEFINITIONS,0x474b90-TYPE_DEFINITIONS))})
   put(0x4dc04c,SESSION);put(SESSION+8,network_mode)
   for offset,value in ((0x2a0,0xa5a5a5a5),(0x2a4,0x13572468),(0x2a8,0x8e6d4c2b),(0x2ac,0x12345678)):
    put(target+offset,value)
   put(target+0xd8,0xa5,1)
   if network_mode in (4,5):
    world=SIMULATION+0x2098
    banks.update({world:bytearray(0x14),ENTITY_RECORDS:bytearray(0x44),
                  ENTITY_WORLD_VTABLE:bytearray(image.read(ENTITY_WORLD_VTABLE,0x34))})
    put(SESSION+4,SIMULATION);put(world,ENTITY_WORLD_VTABLE);put(world+0xc,ENTITY_RECORDS)
    put(ENTITY_RECORDS,world);put(ENTITY_RECORDS+0x40,notification_slots)
    active_datum=links[-1] if links else entity
    if active_type is not None:
     definition,vtable,_=entity_types[active_type]
     banks.update({ENTITY_TYPES:bytearray(0x48),definition:bytearray(image.read(definition,4)),
                   vtable+0x60:bytearray(image.read(vtable+0x60,4)),0x56dfa8:bytearray(4)})
     put(world+0x10,ENTITY_TYPES);put(ENTITY_TYPES+4+active_type*4,definition)
     put(PLAYERS+0xc14,2);put(0x56dfa8,int(active_variant))
     if matched_slot is not None:
      put(PLAYERS+0x24,active_datum);put(PLAYERS+0x28,active_datum);put(PLAYERS+0x2c+matched_slot*4,active_datum)
    chain=(entity,*links,0xffffffff)
    for slot in range(15):
     if not notification_slots&(1<<slot):continue
     notification=0x1050000+slot*0x6000
     layout=bytearray(0x5040)
     for i in range(0x400):layout[0x2e+i*0x14:0x30+i*0x14]=b'\xff\xff'
     banks[notification]=layout
     put(ENTITY_RECORDS+4+slot*4,notification);put(notification+0xc,slot);put(notification+0x14,ENTITY_RECORDS)
     for offset in (0x502c,0x5034,0x5038,0x503c):put(notification+offset,0xabcd)
     target_index=entity&0x3ff
     head={'target':target_index,'prior':3,'missing':0xffffffff}[notification_head]
     put(notification+0x5024,head)
     if notification_head=='prior':put(notification+3*0x14+0x2e,target_index,2)
     for n,link in enumerate(chain[:-1]):
      row_state,row_flags,row_payload=notification_rows[n%len(notification_rows)]
      row=notification+(link&0x3ff)*0x14
      put(row+0x24,link);put(row+0x28,row_payload);put(row+0x2c,row_state,2)
      put(row+0x2e,chain[n+1]&0x3ff if chain[n+1]!=0xffffffff else 0xffff,2)
      put(row+0x34,row_flags,2)
    for n,link in enumerate(chain[:-1]):
     index=link&0x3ff;state_entry=world+0x14+index*0x24;status_entry=ENTITY_RECORDS+0x44+index*8
     banks.update({state_entry:bytearray(0x24),status_entry:bytearray(8)})
     put(state_entry,link);put(state_entry+4,active_type if active_type is not None else 0x58d1,2)
     put(state_entry+6,0xa5 if not n or active_type is not None else 0,1)
     put(state_entry+8,nested_datum if n and active_type is not None else 0xb0c0ffee)
     put(state_entry+0xc,0xb1c1f00d);put(state_entry+0x10,0xb2c2d00d)
     if not n and payload_slots:
      payload,allocator_banks=allocator_fixture[:2]
      if peer_live:allocator_banks=allocator_fixture[6]
      banks.update({address:bytearray(contents)for address,contents in allocator_banks.items()})
      for offset,block in zip(payload_slots,(payload,allocator_fixture[5])):
       put(state_entry+offset,block);put(state_entry+offset-4,40)
     put(status_entry,entity_flags|1 if n else entity_flags,1)
     put(status_entry+2,acknowledgements if not n else 0x2300,2)
     put(status_entry+4,chain[n+1])
  put(target+0x1a,projectile_index,2);put(BASE+0x10058,projectile_slot,2)
  put(ROWS+14,ancestor_flags,1);put(SCHEDULE+4,3,2);put(SCHEDULE+8,DATUM);put(target+0x20,120)
  for k in range(5):put(TRACK+k*4,DATUM if k%2==0 else 0x12340001)
  for k in range(32):put(REFS+0x280+k*4,DATUM if k%3==0 else 0x12340001)
  if dependent:put(DEPENDENTS+0x1d80,1);put(DEPENDENTS+0x1d00,DATUM);put(OBJECT+0xc0,2,2);put(OBJECT+0xb8,DATUM);put(ROWS+2,1,1);put(ROWS+3,2,1)
  args=[DATUM]if entry==0xba570 else[player]if entry==0x15dc40 else[int(enabled),ticks]if entry==0xbd980 else[]
  regs={'ecx':DATUM}if entry==0xbbd10 else{'edi':DATUM}if entry==0xc10c0 else{'edx':DATUM}if entry==0x10fd90 else{}
  n=len(rows);rows.append(dict(name=name,entry=entry,receiver=0,minimum_input=DATUM,entry_registers=regs,arguments=args,datum=DATUM,player=player if player<128 else player-256,enabled=enabled,ticks=ticks,banks=[dict(address=p,before=b.hex())for p,b in sorted(banks.items())],before_fp=[0x27f|((n%4)<<10),((n%8)<<11)|0x453f,0x1f80|((n%4)<<13)],stop_pc=physical.STOP,boundary=None))
 for header in(0,1,0x10,0x11,0x40,0x50,0x51):
  for flags in(0,1,0x200):make(f'parent_header_{header:x}_flags_{flags:x}',header=header,flags=flags)
 for entry in(0xbbd10,0xbbd50):
  for parent in(0xffffffff,0x12340001):
   for header in(0,0x10,0x40,0x50):make(f'predicate_{entry:x}_{parent:x}_{header:x}',entry,header=header,parent=parent,ancestor_flags=0x40)
 for tracking in(0xffff,0,1,0x7fff):make('tracking_'+str(tracking),0xc10c0,tracking=tracking)
 for mode in(1,4):
  for player in(0,1,3):make(f'player_{mode}_{player}',0x15dc40,mode=mode,player=player)
 for enabled in(False,True):
  for schedule in(False,True):
   for flags in(0,0x8000):
    for ticks in(0,10,0xffffffff,0x7fffffff):make(f'schedule_{enabled}_{schedule}_{flags}_{ticks}',0xbd980,header=1,enabled=enabled,schedule=schedule,flags=flags,ticks=ticks)
 for reference in(0,0x200,0xffff):make('references_'+str(reference),0x10fd90,reference=reference)
 for typ in(6,38):
  for slot in(0,1):make(f'projectile_{typ}_{slot}',typ=typ,projectile_index=0,projectile_slot=slot)
 make('projectile_actual_controller',typ=6,projectile_index=0,projectile_slot=1,controller=BASE+0x11000)
 for tracking in(0xffff,0):make('full_parent_tracking_'+str(tracking),tracking=tracking,header=0x11,reference=0x200,schedule=True,player=1)
 make('full_dependents_no_other',tag_flags=0x40)
 make('full_dependents_other',tag_flags=0x40,dependent=True)
 for network_mode in (0,3,4,5,6):
  for typ in (0,1,3):
   for entity_flags in ((0,0x10,4,0xc,0x14,0x1c) if network_mode in (4,5) else (0,)):
    make(f'entity_retirement_{network_mode}_{typ}_{entity_flags:x}',typ=typ,entity=0x456703ff,
         network_mode=network_mode,entity_flags=entity_flags)
 make('fault_seed_entity_retirement',typ=1,entity=0x321a0000,network_mode=4,entity_flags=0x14)
 make('fault_seed_network_chain',typ=1,entity=0x456703ff,network_mode=4,entity_flags=0x0d,links=(0x45970008,0x45690310))
 make('retirement_chain_awaiting_acknowledgements',typ=3,entity=0x456703ff,network_mode=5,entity_flags=0x0d,
      acknowledgements=0x8001,links=(0x45970008,0x45690310,0x45890311))
 make('retirement_single_notification',typ=3,entity=0x456703ff,network_mode=4,entity_flags=5,notification_slots=0x108)
 make('retirement_chain_notification',typ=3,entity=0x456703ff,network_mode=5,entity_flags=0x0d,notification_slots=0x108,
      notification_rows=((1,0,0),(1,1,0x23456789),(3,1,0)),links=(0x45970008,0x45690310))
 for layout in ('target','prior','missing'):
  make(f'retirement_notification_unlink_{layout}',typ=0,entity=0x456703ff,network_mode=4,entity_flags=5,
       notification_slots=8,notification_head=layout,notification_rows=((1,0x5a00,0),))
 for state,flags,payload in ((0,0,0),(1,1,0),(1,1,0x87),(2,0,0),(3,0,0),(3,1,0x87)):
  for acknowledgements in (0,8):
   make(f'retirement_notification_state_{state}_{payload:x}_ack_{acknowledgements:x}',typ=1,entity=0x456703ff,
        network_mode=5,entity_flags=5,notification_slots=8,acknowledgements=acknowledgements,
        notification_rows=((state,flags,payload),))
 make('fault_seed_retirement_replica_cancel',typ=3,entity=0x456703ff,network_mode=4,entity_flags=5,notification_slots=8)
 make('fault_seed_retirement_replica_ack',typ=3,entity=0x456703ff,network_mode=5,entity_flags=5,notification_slots=8,
      notification_rows=((1,1,0x87),))
 for active_type in range(17):
  make(f'retirement_active_type_{active_type}',typ=3,entity=0x456703ff,network_mode=5,entity_flags=0x0d,
       links=(0x45970008,),active_type=active_type)
 for active_type in (0,6,7):
  make(f'retirement_active_type_{active_type}_variant_absent',typ=3,entity=0x456703ff,network_mode=5,entity_flags=0x0d,
       links=(0x45970008,),active_type=active_type,active_variant=False)
  make(f'retirement_active_type_{active_type}_slot_absent',typ=3,entity=0x456703ff,network_mode=5,entity_flags=0x0d,
       links=(0x45970008,),active_type=active_type,matched_slot=None)
 make('retirement_active_type_nested_object',typ=3,entity=0x456703ff,network_mode=5,entity_flags=0x0d,
      links=(0x45970008,),active_type=9,nested_datum=DATUM)
 make('fault_seed_active_type',typ=1,entity=0x456703ff,network_mode=4,entity_flags=0x0d,
      links=(0x45970008,),active_type=6,matched_slot=3)
 if allocator_fixture is not None:
  for payload in (0x18,0x20):
   make(f'retirement_payload_{payload:x}_last',typ=3,entity=0x456703ff,network_mode=4,entity_flags=5,payload_slots=(payload,))
   make(f'retirement_payload_{payload:x}_peer_live',typ=3,entity=0x456703ff,network_mode=4,entity_flags=5,
        payload_slots=(payload,),peer_live=True)
  make('retirement_payload_two_slots',typ=3,entity=0x456703ff,network_mode=5,entity_flags=5,
       payload_slots=(0x18,0x20),peer_live=True)
  make('fault_seed_payload_peer_live',typ=1,entity=0x456703ff,network_mode=5,entity_flags=5,
       payload_slots=(0x18,),peer_live=True)
  make('fault_seed_payload_last',typ=1,entity=0x456703ff,network_mode=4,entity_flags=5,payload_slots=(0x20,))
  pooled,pooled_banks,proof,direct,direct_banks=allocator_fixture[:5]
  pool=proof['pool'];search=proof['search_state'];result=proof['wrapper']+0x600
  unused_page=0x5000000+proof['initial_arena_bytes']-0x1000
  for name,payload,banks,descriptor_output in (('pooled',pooled,pooled_banks,0),('direct',direct,direct_banks,0),
                                      ('unused',unused_page,pooled_banks,0),('descriptor',pooled,pooled_banks,result+0x10)):
   make('replication_block_size_'+name,entry=0x337950)
   row=rows[-1]
   args=[payload,descriptor_output,search,result]
   row.update(receiver=pool,arguments=args,block_size_arguments=[pool,*args],
              stop_pc=0x3393a0 if descriptor_output else physical.STOP,
              banks=[dict(address=address,before=contents.hex())for address,contents in
                     sorted({**banks,result:b'\xa5'*0x40}.items())])
 make('fault_seed_parent',header=0x11,tracking=0,schedule=True,reference=0x200,player=1)
 make('fault_seed_schedule',entry=0xbd980,header=1,enabled=True)
 make('fault_seed_dependent',tag_flags=0x40,dependent=True)
 return rows
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output=a.output.resolve();a.output.mkdir(parents=True,exist_ok=False);scratch=Path(os.environ['HALO2_TEST_SCRATCH']).resolve();report=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],full_positive_collection_qualified=False)
 try:
  assert sha(NEW_DEFAULT)==NEW_PIN;image=Xbe(NEW_DEFAULT);meta=metadata(image)
  def boundary(c,actual):
   owner=actual['actual_stop']
   if owner==physical.STOP:return None
   gp,args=actual['boundary_gp'],actual['boundary_stack']
   if owner==0xc0f60:return dict(owner=owner,arguments=args[1:6])
   if owner==0xba910:c['spatial_packet']=gp[7];return dict(owner=owner,datum=gp[2],packet=gp[7])
   if owner==0x1ce340:return dict(owner=owner,datum=gp[0])
   if owner==0x1d9f10:return dict(owner=owner,component=gp[6])
   if owner==0xb7e50:return dict(owner=owner,arguments=args[1:3])
   if owner==0x1f5620:return dict(owner=owner,datum=args[1],packet=gp[1])
   if owner==0xe3e20:return dict(owner=owner,datum=gp[0])
   if owner==0xafd4f:return dict(owner=owner,owner_label='AFD40')
   if owner==0x3393a0:return dict(owner=owner,descriptor=gp[1],payload=args[1],descriptor_output=args[2],pool=args[3])
   if owner in (0x334f40,0x339b2f,0x33831a):return dict(owner=owner)
   if owner==0x2dc124:return dict(owner=owner)
   raise AssertionError(hex(owner))
  raw_boundary=boundary
  def labelled_boundary(c,actual):
   result=raw_boundary(c,actual)
   if result is not None:result.setdefault('owner_label',f'{result["owner"]:X}')
   return result
  allocator_fixture=original_allocator_fixture(image,scratch)
  report['original_allocator_fixture']=allocator_fixture[2]
  physical.boundary=labelled_boundary;rows=physical.physical(image,meta,cases(image,allocator_fixture),scratch);prefix=[];code=_Code(image,'.text');atomic_write_faults=set()
  for seed in(c for c in rows if c['name'].startswith('fault_seed')):
   for category in('reads','writes'):
    seen=set();occurrences={}
    for e in seed[category]:
     key=e['address'],e['bytes']if category=='reads'else len(e['written'])//2;occurrences[key]=occurrences.get(key,0)+1
     if e['instruction']in seen:continue
     instruction=code.at(e['instruction'])
     if category=='writes'and any(op.type==X86_OP_MEM and op.access&CS_AC_READ and op.access&CS_AC_WRITE for op in instruction.operands):
      # A stop BEFORE an atomic RMW cannot stand for a separately injected
      # memory.write fault AFTER its read. Its real read-boundary and
      # completed-store observer prefixes are compared; atomic write-fault
      # execution remains an explicit original/native memory-service gap.
      atomic_write_faults.add(e['instruction']);continue
     seen.add(e['instruction']);c=copy.deepcopy(seed);c.update(name=seed['name']+'_'+category+'_'+hex(e['instruction']),stop_pc=e['instruction'],fault=dict(address=key[0],bytes=key[1],occurrence=occurrences[key],access='read'if category=='reads'else'write'));prefix.append(c)
   seen=set()
   for n,e in enumerate(seed['writes']):
    if e['instruction']in seen:continue
    seen.add(e['instruction']);c=copy.deepcopy(seed);c.update(name=seed['name']+'_observer_'+str(n),stop_pc=e['instruction']+code.at(e['instruction']).size,observer_fault=n+1);prefix.append(c)
  rows+=physical.physical(image,meta,prefix,scratch);fixture=scratch/'fixture.json';save(fixture,dict(image_sha256=NEW_PIN,required_backend=BACKEND,body_sites=meta['body_sites'],cases=rows));project=scratch/'project';project.mkdir();shutil.copytree(ROOT/'include',project/'include');source=ROOT/'src/physics/native_tu15_object_deletion.cpp';text=source.read_text();(project/'native.cpp').write_text(text);shutil.copyfile(ROOT/'tests/native_tu15_object_deletion_tests.cpp',project/'driver.cpp');variants={}
  for name,needle,replacement in [('deleting_flag','header+2u,1)|0x10u','header+2u,1)|0x20u'),('tracking','0xc1108u,entries+offset*4u,0xffffffffu','0xc1108u,entries+offset*4u,0u'),('references','n<32','n<31'),
                                  ('entity_session','mode!=4u && mode!=5u','mode!=4u'),
                                  ('entity_retirement','retirement&8u','retirement&4u'),
                                  ('unit_reference_width','0xd2ee2u,unit+0x2a4u,0xffffu,2','0xd2ee2u,unit+0x2a4u,0xffffu,4'),
                                  ('entity_acknowledgement','if(!m.word(status+2u,2))','if(m.word(status+2u,2))'),
                                  ('entity_chain','const auto current=chain[--n];\n        const auto status=entity_status','const auto current=chain[count-n--];\n        const auto status=entity_status'),
                                  ('replica_notification_unlink','m.word(0xa3828u,link,m.word(row+0x2eu,2),2)','m.word(0xa3828u,link,0,2)'),
                                  ('replica_acknowledgement','m.word(0xa3654u,status+2u,m.word(status+2u,2)|bit,2)','m.word(0xa3654u,status+2u,m.word(status+2u,2),2)'),
                                  ('active_entity_type_slot','clear_session_variant_entity(m,entry,0x28u,0xa5abdu)','clear_session_variant_entity(m,entry,0x24u,0xa5abdu)'),
                                  ('replication_block_size','write_size(bytes);','write_size(bytes+1u);'),
                                  ('replication_release_slot','~(slot.allocated_bit|slot.alignment_bit)','~slot.alignment_bit'),
                                  ('replication_reclaim_generation','m.word(0x3397e1u,descriptor+0x28u,m.word(descriptor+0x28u)+1u)',
                                   'm.word(0x3397e1u,descriptor+0x28u,m.word(descriptor+0x28u))')]:
   assert text.count(needle)==1;variants[name]=text.replace(needle,replacement);(project/(name+'.cpp')).write_text(variants[name])
  shutil.copyfile(ROOT/'src/physics/native_tu15_activation_services.cpp',project/'activation.cpp')
  (project/'negative.py').write_text('import subprocess,sys\nr=subprocess.run(sys.argv[1:],capture_output=True,text=True)\nassert r.returncode!=0,(r.stdout,r.stderr)\nprint(r.stderr[-4096:])\n')
  cmake='cmake_minimum_required(VERSION 3.20)\nproject(NativeMemoryPressure LANGUAGES CXX)\ninclude(CTest)\nadd_library(driver OBJECT driver.cpp)\ntarget_include_directories(driver PRIVATE "'+str(project/'include')+'")\ntarget_compile_features(driver PRIVATE cxx_std_20)\n'
  for name in('native',*variants):
   cmake+='add_executable(pressure_'+name+' $<TARGET_OBJECTS:driver> '+name+'.cpp activation.cpp)\ntarget_include_directories(pressure_'+name+' PRIVATE "'+str(project/'include')+'")\ntarget_compile_features(pressure_'+name+' PRIVATE cxx_std_20)\ntarget_compile_options(pressure_'+name+' PRIVATE -fno-fast-math -ffp-contract=off -frounding-math)\n';command=(''if name=='native'else'"'+sys.executable+'" "'+str(project/'negative.py')+'" ')+'$<TARGET_FILE:pressure_'+name+'> "'+str(fixture)+'"';cmake+='add_test(NAME pressure_'+name+' COMMAND "'+sys.executable+'" "'+str(ROOT/'tools/run_test.py')+'" -- '+command+')\n'
  cmake+='add_test(NAME pressure_production_binding COMMAND \"'+sys.executable+'\" \"'+str(ROOT/'tools/run_test.py')+'\" -- $<TARGET_FILE:pressure_native> \"'+str(fixture)+'\" --production-binding)\n'
  (project/'CMakeLists.txt').write_text(cmake);results=[]
  for compiler in('g++','clang++'):
   cmd=[sys.executable,str(ROOT/'tools/run_tests.py'),'--source',str(project),'--scratch-root',str(scratch/'builds'),'--output',str(a.output/compiler),'--jobs','1','--test-jobs','1','--filter','^pressure_','--cmake-arg=-DCMAKE_CXX_COMPILER='+compiler]
   for name in('native',*variants):cmd+=['--target','pressure_'+name]
   result=subprocess.run(cmd);results.append(dict(compiler=compiler,exit_code=result.returncode,command=cmd))
  fields=[source,ROOT/'include/halo2/native_tu15_object_deletion.hpp',ROOT/'include/halo2/native_tu15_object_deletion_binding.hpp',
          ROOT/'src/physics/native_tu15_activation_services.cpp',ROOT/'include/halo2/native_tu15_activation_services.hpp',
          ROOT/'tests/native_tu15_object_deletion_tests.cpp',Path(__file__),ROOT/'tools/validate_native_island_agent_phase_tu15.py',
          ROOT/'tools/observe_native_constraint_step_tu15.cpp']
  completed=[c for c in rows if c['actual_stop']==physical.STOP and not c.get('fault') and not c.get('observer_fault')]
  report.update(passed=all(r['exit_code']==0 for r in results),source_hashes={str(f.relative_to(ROOT)):sha(f)for f in fields},
                original_sha256=NEW_PIN,body_sites=meta['body_sites'],listing_sha256=meta['listing_sha256'],
                compiler_results=results,cases=len(rows),full_returns=len(completed),
                completed_network_retirement=[c['name']for c in completed if any(w['instruction']in(0x8d321,0x8d3d9)for w in c['writes'])],
                completed_replica_notifications=[c['name']for c in completed if any(w['instruction']in(0xa3635,0xa3654)for w in c['writes'])],
                completed_active_entity_types=[c['name']for c in completed if any(w['instruction']==0x8eb39 for w in c['writes'])],
                replica_block_sizes=[dict(name=c['name'],success=(c['boundary_gp'][0]&255)!=0,
                                          bytes=next((int.from_bytes(bytes.fromhex(w['written']),'little')for w in c['writes']
                                                      if w['instruction']==0x337a2e),None))
                                     for c in completed if c['entry']==0x337950],
                replica_payload_release_boundaries=[dict(name=c['name'],**c['boundary'])for c in rows
                                                    if c['name'].startswith('retirement_payload_')and c['boundary']],
                replica_payload_releases=[dict(name=c['name'],released_slot_stores=[w for w in c['writes']
                                                                                   if w['instruction'] in (0x339287,0x3392ab,0x3392b3,0x8ed60,0x8ed96)],
                                               reclaimed_descriptor_generations=[w for w in c['writes']if w['instruction']==0x3397e1],
                                               provider_page_stores=[w for w in c['writes']if w['instruction']in(0x1ab66e,0x1ab681)],
                                               completed=c['actual_stop']==physical.STOP)
                                          for c in rows if c['name'].startswith('retirement_payload_')],
                actual_first_child_boundaries=sum(c['boundary']is not None for c in rows),
                ordered_reads=sum(len(c['reads'])for c in rows),ordered_stores=sum(len(c['writes'])for c in rows),
                negative_controls=list(variants),instruction_patches=[],supplied_callee_results=False,
                decoder_access_rule='TEST memory operands are reads even when Capstone access is zero',
                unqualified_atomic_rmw_write_fault_sites=sorted(atomic_write_faults),
                remaining=['AFD40 active nested-object lifetime dispatch',
                           '3353A0 direct provider route and 339D10 above-limit trimming beyond reached 40-byte release cases',
                           '339B20 ordered insertion with an existing free descriptor',
                           '337780 and 337950 ownership policy, non-immediate release, and additional 3393A0 descriptor families',
                           'A36D0 standalone transition arms outside the A3600 retirement path',
                           'Selected detach/spatial/controller/AI/player/physics service closures in the bare deletion binding',
                           'Actual live frame integration and whole original frame comparison',
                           'Atomic RMW write-fault execution, nonempty x87 and exceptional child-lifetime domains'])
 except BaseException as e:report['error']=str(e)or repr(e);raise
 finally:report['temporary_allocated_bytes_before_cleanup']=sum(p.stat().st_blocks*512 for p in scratch.rglob('*')if p.is_file());save(a.output/'report.json',report)
 return 0 if report['passed']else 1
if __name__=='__main__':raise SystemExit(main())
