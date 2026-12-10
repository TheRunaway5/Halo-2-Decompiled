#!/usr/bin/env python3
"""Compare native campaign recovery through real TU1.5 provider boundaries."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from original_audio_cpu import OriginalAudioCpu
from oracle_smg_firing_1_1 import Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN


ROOT = Path(__file__).resolve().parents[1]
BASE, STACK, STOP = 0x1000000, 0x100f000, 0x3000000
GAME, CLOCK, OPTIONS = BASE + 0x100, BASE + 0x1800, BASE + 0x6100
TAG_HEADER, TAG_TABLE = BASE + 0x3000, BASE + 0x3200
SHA_CONTEXT, IMAGE_DIRECTORY = BASE + 0x5800, BASE + 0x5900
REGS = ('rax', 'rcx', 'rdx', 'rbx', 'rsp', 'rbp', 'rsi', 'rdi')
FLAGS = 0x8c5
OWNERS = ((0x1916a0, 0x19174f), (0x191890, 0x191956), (0x191970, 0x1919f6),
          (0x191c50, 0x191c8f), (0x191d90, 0x191de2),
          (0x191ef0, 0x191f58), (0x191f60, 0x191fa3), (0x12ea10, 0x12ea49),
          (0x13abf0, 0x13ac55), (0x13b0e0, 0x13b11a), (0x70ba0, 0x70c05),
          (0x11e580, 0x11e5b6), (0x125570, 0x1255be), (0x1252e0, 0x125565), (0x191a10, 0x191a4e),
          (0x21b4e0, 0x21b536), (0x21b540, 0x21b624), (0x21b710, 0x21b765), (0x21b770, 0x21b82a),
          (0x21b8e0, 0x21b913), (0x32b946, 0x32b98d), (0x2e073f, 0x2e0783), (0x2e07e5, 0x2e088c))
WRITES = {0x191dae: (0x56e227, 1), 0x12ea12: (0x556db9, 1), 0x12ea17: (0x4f9c6e, 1),
          0x12ea1c: (0x4f9c6d, 1), 0x12ea26: (0x4f9c70, 4), 0x191c79: (0x4f2cf0, 4)}
WRITES.update({pc: (address, 1) for pc, address in zip(range(0x1916af, 0x1916ce, 6),
              (0x556e03, 0x556dfe, 0x556dff, 0x556e02, 0x556e00, 0x556e01), strict=True)})
OPTION_WRITES = {0x13ac06: (0, 4), 0x13ac08: (0x128, 1), 0x13ac0e: (4, 1), 0x13ac11: (5, 1),
                 0x13ac2a: (0x12a, 2), 0x13ac31: (6, 2), 0x13ac41: (0x14, 4),
                 0x13ac44: (0x18, 4), 0x13ac4c: (0x10, 4)}
WRITES.update({0x1918b7: (0x4f648c, 1), 0x1918c2: (0x4f6490, 4), 0x19190f: (0x52bea4, 1),
               0x191915: (0x556db9, 1), 0x19191b: (0x4f9c6e, 1), 0x191921: (0x4f9c6d, 1),
               0x19192c: (0x4f9c70, 4), 0x191f1a: (0x4f2cf0, 4), 0x191f2c: (0x4f9b64, 4),
               0x191f42: (0x4f2cf0, 4), 0x191f4a: (0x4f9b64, 4)})
PARTITION_WRITES = {0x191c5c: 0x4f2d00, 0x191c72: 0x4f2d14, 0x191efc: 0x4f2d00, 0x191f12: 0x4f2d14,
                    0x191a2a: 0x4f2d00, 0x191a40: 0x4f2d14}
WRITES.update({0x191a12: (0x4f9b64, 4), 0x191a47: (0x4f2cf0, 4)})
WRITES[0x21b4eb] = (0x47c72e, 1)
WRITES.update({0x21b79b: (0x52beb0,4), 0x21b7a2: (0x52d494,1)})
WRITES.update({0x21b5dd: (0x47c72e, 1), 0x21b610: (0x47c728, 4), 0x21b61c: (0x47c72e, 1),
               0x21b731: (0x47c72e, 1), 0x21b736: (0x47c714, 4), 0x21b73b: (0x47c718, 4),
               0x21b740: (0x47c71c, 4), 0x21b745: (0x47c720, 4), 0x21b74a: (0x47c724, 4),
               0x21b74f: (0x47c728, 4), 0x21b759: (0x47c72c, 1), 0x21b75e: (0x47c72d, 1),
               0x12559c: (0x556588, 1), 0x1255a2: (0x55658c, 4), 0x1255aa: (0x4f0414, 4),
               0x1255b0: (0x556d90, 4), 0x1255b6: (0x556d94, 4), 0x11e58a: (0x474c20, 4),
               0x11e590: (0x4ecc20, 4), 0x11e595: (0x4ecc1c, 4), 0x11e59a: (0x474c24, 2),
               0x11e5a1: (0x4ecc18, 4), 0x11e5a6: (0x4ecc14, 4), 0x11e5ab: (0x4ecc10, 4),
               0x11e5b0: (0x4ecc0c, 4)})
CACHE_WRITES = {
    0x12530f: (0x569af0, 4), 0x1253ab: (0x55658c, 4), 0x12540e: (0x55658c, 4),
    0x125429: (0x569af0, 4), 0x125437: (0x474c20, 4), 0x12545b: (0x4ecc20, 4),
    0x125474: (0x4ecc1c, 4), 0x125483: (0x51dd08, 4), 0x12548d: (0x51db19, 1),
    0x1254ed: (0x51dd08, 4), 0x1254f7: (0x51db19, 1), 0x125524: (0x51dd08, 4),
    0x12552e: (0x51db19, 1), 0x12553a: (0x556d90, 4), 0x125544: (0x556588, 1), 0x12554d: (0x4f0414, 4),
}
CACHE_STAGES = (0x12530f, 0x125354, 0x1253b2, 0x1253d6, 0x12549c, 0x1254d8, 0x125506)
SIGNATURE_STAGES = (0x21b540, 0x21b55a, 0x21b574, 0x21b5b0, 0x21b5d4, 0x21b5f0, 0x21b60e, 0x21b710, 0x21b8e0)
SDK_STAGES = (0x2e07e5, 0x2e07f9, 0x2e0847)


def pack(value, width=4):
    return value.to_bytes(width, 'little')


def capture(cpu, image, code, name, seed, entry, stop, guard=0, diagnostic=0, mode=0,
            network=0, count=8, cache_handle=0xffffffff, kind=0, delivered=False, cache_case=0,
            live_signature=False, signing_required=False, signature_error=False, read_restricted=False, sdk_kind=2):
    index = seed & 3
    heap = bytearray(0x8000)
    struct.pack_into('<I', heap, CLOCK - BASE, 0xabcd5580 + seed)
    struct.pack_into('<I', heap, OPTIONS - BASE, mode)
    if entry in SDK_STAGES or entry in SIGNATURE_STAGES:
        struct.pack_into('<I',heap,SHA_CONTEXT-BASE,sdk_kind)
        struct.pack_into('<I',heap,IMAGE_DIRECTORY-BASE+8,0x31a48200+seed)
    if entry == 0x21b770:
        start=OPTIONS-BASE+0x400
        heap[start:start+0x15e4]=bytes((i+seed)&0xff for i in range(0x15e4))
        struct.pack_into('<I',heap,start,(1,27,0,0xffffffff)[seed])
    if entry == 0x13b0e0:
        struct.pack_into('<HH', heap, OPTIONS - BASE, *[(0xffff, 0), (0x8000, 7), (7, 0xffff),
                                                         (0x7fff, 0x7fff)][seed])
    if entry in CACHE_STAGES:
        struct.pack_into('<III', heap, TAG_HEADER-BASE+8, 0 if cache_case==1 else TAG_TABLE, 0xd6790001, 0xa5270003)
        struct.pack_into('<II', heap, TAG_HEADER-BASE+0x18, 0xfffffffe if cache_case==2 else 5,
                         0x74616773 if cache_case!=3 else 0x12347028)
        struct.pack_into('<I', heap, TAG_TABLE-BASE+0x18, BASE+0x3cf0)
        struct.pack_into('<I', heap, TAG_TABLE-BASE+0x38, BASE+0x3dd0)
    partition = bytearray.fromhex('b4a87366' * 16)
    struct.pack_into('<I', partition, 0, index)
    struct.pack_into('<II', partition, 0x0c + index * 4, 0x90201000 + seed, 0x13579bdf)
    struct.pack_into('<II', partition, 0x20 + index * 4, 0x9040e000 + seed, 0x1cfea740)
    if entry == 0x125354:
        low = 0 if cache_case==1 else 0x2304000
        struct.pack_into('<I', partition, 0xc+index*4, low)
        struct.pack_into('<I', partition, 0x20+index*4, low+(0x900 if cache_case==2 else 0x7000))
    stack_words = (STOP, 0x3e285000 + seed)
    if entry == 0x1916a0:
        stack_words = STOP, OPTIONS if seed & 1 else 0
    elif entry in (0x1916e8, 0x19170a):
        stack_words = 0x9239cafe, 0x1e354219, STOP, OPTIONS
    elif entry == 0x70ba0:
        stack_words = STOP, OPTIONS+8
    elif entry == 0x70bd3:
        stack_words = 0x92d6aa41, 0x11edac22, 0x6612fc34, STOP, OPTIONS+8
    elif entry == 0x13ac4c:
        stack_words = 0x91bcaa51, STOP
    elif entry in (0x1918a4, 0x1918d5, 0x19190d):
        stack_words = 0x9046a951, 0xb38e102e, 0x002c99ef, STOP
    elif entry == 0x191ef0:
        stack_words = STOP, OPTIONS+0x1c
    elif entry in (0x191f25, 0x191f42):
        stack_words = 0x931b65da, STOP, OPTIONS+0x1c
    elif entry == 0x13b0e0:
        stack_words = STOP, OPTIONS, OPTIONS+2
    elif entry in CACHE_STAGES:
        stack_words = (0x7d8a4403, 0x15a04423, 0xa56d0a11, 0x2fe11a33) + (0x73ac1831,)*72 + (STOP,)
    elif entry == 0x21b55a:
        stack_words = 0x40262209, 0x69be01b3, 0xd5569c85, STOP, OPTIONS+0x480
    elif entry == 0x21b574:
        stack_words = 0x7d12c661, 0x40262209, 0x69be01b3, 0xd5569c85, STOP, OPTIONS+0x480
    elif entry == 0x21b540:
        stack_words = STOP, OPTIONS+0x480
    elif entry in (0x21b5b0, 0x21b5d4):
        stack_words = STOP, 0x611+seed
    elif entry == 0x32b946:
        stack_words = STOP, (0x61,0x41,0xffffffff,0x10b4)[seed]
    elif entry == 0x2e07e5:
        stack_words = STOP, 4
    elif entry == 0x2e07f9:
        stack_words = STOP, SHA_CONTEXT, TAG_HEADER, 0x3e0+seed
    elif entry == 0x2e0847:
        stack_words = STOP, SHA_CONTEXT, TAG_HEADER
    stack = b'\x5a' * 0x2000 + struct.pack(f'<{len(stack_words)}I', *stack_words)
    banks = {
        BASE: bytes(heap), STACK - 0x2000: stack, 0x4f3218: pack(GAME if seed & 1 else 0),
        0x41b774: pack(CLOCK), 0x4f2cf0: bytes(partition), 0x4f9b64: pack(5 if entry==0x191f42 else 0),
        0x56e227: pack(guard, 1), 0x556db9: pack(0xc1, 1), 0x4f9c6d: pack(0xd8e9, 2),
        0x4f9c70: pack(0xa9fc713b), 0x535f00: pack(diagnostic, 1), 0x535f04: pack(mode),
        0x556dfe: b'\x81\x82\x83\x84\x85\x86', 0x4f2aac: b'\x67' * 0x120,
        0x51df49: pack(0x80+seed, 1), 0x4dc3f0: pack(network, 1),
        0x4922e0: pack((0, 41, 0xffff, 0x7fff)[seed], 2), 0x569af0: pack(cache_handle),
        0x4f648c: pack(0x80+seed, 1), 0x4f6490: pack(0x12358000+seed), 0x52bea4: pack(0xd0+seed, 1),
        0x47c72e: pack(0xe1,1),
    }
    if entry in CACHE_STAGES:
        header = bytearray(0x800)
        struct.pack_into('<IIII', header, 0x10, 0x80211, 0x600 if seed&1 else 0x611,
                         0x800 if seed&1 else 0x817, 0x2158)
        banks.update({0x556590: bytes(header), 0x566ad8: bytes((n*3+seed)&0xff for n in range(0x1008)),
                     0x55658c: pack(TAG_HEADER), 0x556588: pack(0xf8,1), 0x556d90: pack(0),
                     0x4f0414: pack(0x9238ee5a), 0x474c20: pack(0x9f32cc11), 0x4ecc20: pack(0x8eddb57b),
                     0x4ecc1c: pack(0x8eddb581), 0x51dd08: pack(0xcaedb49a), 0x51db19: pack(0xb6,1)})
    if entry in SIGNATURE_STAGES or entry == 0x11e580:
        signature = bytearray([0xa3] * 0x11f)
        struct.pack_into('<I',signature,0x118,SHA_CONTEXT if live_signature else 0xffffffff)
        signature[0x11c] = int(signing_required)
        signature[0x11e] = int(signature_error)
        banks.pop(0x47c72e)
        banks.update({0x47c610: bytes(signature), 0x52d494: pack(int(read_restricted),1),
                      0x47c730: pack(OPTIONS+0x4c0)})
    if entry == 0x21b540:
        banks.update({0x52beb0: pack(1 if read_restricted else 0),
                      0x453c28: image.read(0x453c28,13*0x118)})
    if entry == 0x32b946:
        banks[0x48d508] = pack(0)
    if entry == 0x2e07e5:
        banks[0x10118] = pack(IMAGE_DIRECTORY)
    if entry == 0x21b770:
        banks[0x52beb0]=b'\xa7'*0x15e5
    if entry == 0x11e580:
        banks.update({0x556588: pack(0xf2,1), 0x55658c: pack(0x10ca2874), 0x556590: b'\x9d'*0x800,
                      0x556d90: pack(0x32d10008), 0x556d94: pack(0x73ec716d), 0x4f0414: pack(0x3c183e52),
                      0x474c20: pack(0xa48a3d7b), 0x474c24: pack(13,2), 0x4ecc0c: b'\x34'*0x18})
    gp = [0xac141300 + seed * 0x100 + n * 0x63 for n in range(8)]
    gp[4] = STACK
    if entry in (0x1252e0, 0x191890, 0x191f60):
        gp[0] = OPTIONS
    elif entry == 0x1918a4:
        gp[0] = kind
    elif entry == 0x1918d5 and delivered:
        gp[0] |= 1
    if entry in (0x1918a4, 0x1918d5, 0x19190d):
        gp[6] = OPTIONS+0x1c
    if entry in (0x1916e8, 0x19170a):
        gp[6] = OPTIONS
    if entry in (0x13abf0, 0x13ac4c):
        gp[6] = OPTIONS
    if entry in (0x70ba0, 0x70bd3):
        gp[7] = count & 0xffffffff
    if entry == 0x70bd3:
        gp[5] = OPTIONS+8
    elif entry == 0x191f42:
        gp[3] = (gp[3]&0xffffff00)|seed
    if entry == 0x19170a and name != 'restart-activation-failure':
        gp[0] |= 1
    if entry == 0x191a10:
        gp[0] |= seed&1
    if entry in CACHE_STAGES:
        gp[5] = 0xffffffff
        gp[7] = TAG_HEADER
        if entry == 0x12530f:
            gp[0] = seed&1
        elif delivered:
            gp[0] |= 1
    if entry == 0x21b540:
        gp[0] = OPTIONS
    if entry in (0x21b55a, 0x21b574):
        gp[0] = gp[0] | mode
        gp[3] = (gp[3] & 0xffffff00) | mode
        gp[5],gp[6] = OPTIONS+0x480,OPTIONS
    if entry == 0x21b5b0:
        gp[1] = TAG_HEADER
    if entry in (0x21b5d4,0x21b60e):
        gp[0] = mode
    if entry == 0x21b8e0:
        gp[7] = OPTIONS+0x480
    if entry == 0x21b770:
        gp[0] = OPTIONS+0x400
    for at, value in banks.items():
        cpu.write(at, value)
    cpu.prepare(entry, STACK, dict(zip(REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = cpu.registers()
    sites, writes = [], []
    while regs.rip != stop:
        pc = regs.rip
        op = code.at(pc)
        assert cpu.read(pc, op.size) == image.read(pc, op.size)
        if pc not in (0x1255a8,0x21b789) or not sites or sites[-1]!=pc:
            sites.append(pc)
        assert len(sites) < 1400, (name, hex(pc))
        changed = []
        if op.mnemonic in ('push', 'call'):
            changed.append((regs.rsp - 4, 4))
        if pc in WRITES:
            changed.append(WRITES[pc])
        if pc in CACHE_WRITES:
            changed.append(CACHE_WRITES[pc])
        if pc in PARTITION_WRITES:
            changed.append((PARTITION_WRITES[pc]+regs.rax*4, 4))
        if pc in (0x1916f5, 0x13abfa, 0x12532c, 0x21b553, 0x21b72f, 0x1255a8, 0x21b789):
            changed.append((regs.rdi, 4))
        if pc == 0x12538a:
            changed.append((regs.rsi, 4))
        if pc in OPTION_WRITES:
            offset, width = OPTION_WRITES[pc]
            changed.append((regs.rsi+offset, width))
        if pc == 0x70bf7:
            changed.append((regs.rbp+regs.rax, 1))
        if pc == 0x19189a:
            changed.append((regs.rsp+11, 1))
        if pc in (0x21b57d,0x21b583):
            changed.append((regs.rsi+(4 if pc==0x21b583 else 0),4))
        before = [(at, width, cpu.read(at, width)) for at, width in changed]
        cpu.trace(9)
        regs = cpu.wait_stop()
        writes.extend([pc, at, old.hex(), cpu.read(at, width).hex()] for at, width, old in before)
    boundary_site = 0 if stop == STOP else sites[-1]
    tail = bool(boundary_site and code.at(boundary_site).mnemonic == 'jmp')
    return dict(name=name, entry=entry, gp=gp, end_gp=[getattr(regs, reg) & 0xffffffff for reg in REGS],
                end_flags=regs.eflags & FLAGS, boundary=[boundary_site, 0 if stop == STOP else stop, tail],
                stores=writes, sites=[at for at in sites if any(first <= at < last for first, last in OWNERS)],
                banks=[[at, old.hex(), cpu.read(at, len(old)).hex()] for at, old in banks.items()])


PROBE = r'''
#include "halo2/native_campaign_map_recovery_tu15.hpp"
#include "campaign/native_campaign_cache_signature_tu15.hpp"
#include "campaign/native_campaign_cached_tags_tu15.hpp"
#include "campaign/native_campaign_game_options_tu15.hpp"
#include "campaign/native_campaign_game_restart_tu15.hpp"
#include "campaign/native_campaign_resource_load_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "platform/native_tu15_millisecond_clock.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using namespace halo2;
using Json = nlohmann::json;

std::string hex(std::span<const std::byte> bytes) {
    constexpr auto digits = "0123456789abcdef";
    std::string result;
    result.reserve(bytes.size()*2);
    for(auto byte:bytes) {
        const auto n=std::to_integer<unsigned>(byte);
        result+=digits[n>>4u];
        result+=digits[n&15u];
    }
    return result;
}

struct Memory final : SourcePhysicsContactMemory {
    struct Bank { std::uint32_t address; std::vector<std::byte> bytes; };
    std::vector<Bank> banks;

    unsigned locate(std::uint32_t address,std::size_t size) const {
        for(unsigned i=0;i<banks.size();++i) {
            const auto &bank=banks[i];
            if(address>=bank.address && std::uint64_t(address-bank.address)+size<=bank.bytes.size())return i;
        }
        throw std::runtime_error("Recovery access outside fixture at "+std::to_string(address));
    }
    void read(std::uint32_t address,std::span<std::byte> out) const override {
        const auto &b=banks[locate(address,out.size())];
        std::ranges::copy(std::span(b.bytes).subspan(address-b.address,out.size()),out.begin());
    }
    void write(std::uint32_t address,std::span<const std::byte> in) override {
        auto &b=banks[locate(address,in.size())];
        std::ranges::copy(in,b.bytes.begin()+address-b.address);
    }
};

struct Boundary { Json edge; };

int main(int argc,char **argv) try {
    if(argc!=2)return 2;
    std::ifstream input(argv[1]);
    const auto rows=Json::parse(input);
    unsigned writes=0;
    for(const auto &fixture:rows) {
        const auto name=fixture.at("name").get<std::string>();
        const auto check=[&](bool ok,const char *where) {
            if(!ok)throw std::runtime_error(name+" differs at "+where);
        };
        Memory memory;
        for(const auto &row:fixture.at("banks")) {
            Memory::Bank bank{row.at(0),{}};
            const auto before=row.at(1).get<std::string>();
            for(std::size_t i=0;i<before.size();i+=2)
                bank.bytes.push_back(std::byte(std::stoul(before.substr(i,2),nullptr,16)));
            memory.banks.push_back(std::move(bank));
        }
        auto stores=Json::array(),sites=Json::array();
        const SourcePhysicsContactRecordObserver observe=[&](const auto &w) {
            stores.push_back(Json::array({w.instruction,w.address,hex(w.before),hex(w.written)}));
        };
        SourcePhysicsWorldRuntimeServices services;
        services.instruction=[&](std::uint32_t at) {
            if((at>=0x1916a0u && at<0x19174fu) || (at>=0x191890u && at<0x191956u) ||
               (at>=0x191970u && at<0x1919f6u) || (at>=0x191c50u && at<0x191c8fu) ||
               (at>=0x191d90u && at<0x191de2u) || (at>=0x191ef0u && at<0x191f58u) ||
               (at>=0x191f60u && at<0x191fa3u) ||
               (at>=0x12ea10u && at<0x12ea49u) || (at>=0x13abf0u && at<0x13ac55u) ||
               (at>=0x13b0e0u && at<0x13b11au) ||
               (at>=0x70ba0u && at<0x70c05u) || (at>=0x11e580u && at<0x11e5b6u) ||
               (at>=0x125570u && at<0x1255beu) || (at>=0x1252e0u && at<0x125565u) ||
               (at>=0x191a10u && at<0x191a4eu) || (at>=0x21b4e0u && at<0x21b536u) ||
               (at>=0x21b540u && at<0x21b624u) || (at>=0x21b710u && at<0x21b765u) ||
               (at>=0x21b770u && at<0x21b82au) || (at>=0x21b8e0u && at<0x21b913u) ||
               (at>=0x32b946u && at<0x32b98du) || (at>=0x2e073fu && at<0x2e0783u) ||
               (at>=0x2e07e5u && at<0x2e088cu))sites.push_back(at);
        };
        services.required_owner=[](auto &,const auto &c,auto &,const auto &) {
            throw Boundary{Json::array({c.instruction,c.target,c.tail})};
        };
        const SourcePhysicsFactoryFloatingPoint fp{0x27fu,0x1f80u};
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp=fixture.at("gp").get<decltype(abi.gp)>();
        abi.eflags=0x202u;
        abi.floating_point=fp;
        auto boundary=Json::array({0,0,false});
        const auto entry=fixture.at("entry").get<std::uint32_t>();
        const bool cached_stage=entry>=0x12530fu && entry<=0x125506u;
        const bool signature_stage=entry==0x21b55au || entry==0x21b574u || entry==0x21b5d4u || entry==0x21b60eu;
        try {
            if(entry==0x1916e8u || entry==0x19170au || entry==0x13ac4cu || entry==0x70bd3u ||
               entry==0x1918a4u || entry==0x1918d5u || entry==0x19190du || entry==0x191f25u ||
               entry==0x191f42u || cached_stage || signature_stage) {
                physics_step_detail::FpScope scope(fp);
                physics_world_runtime_detail::WorldState state{memory,observe,services,SourcePhysicsContactImage::TitleUpdate15};
                state.load(abi);
                auto dispatch=[](auto &s,auto target,auto site) {
                    if(target==0x33b590u)native_millisecond_clock_detail::run_admitted(s);
                    else s.required(site,target,false);
                };
                native_campaign_game_restart_tu15::GameRestart restart(state,dispatch);
                native_campaign_game_options_tu15::GameOptions options(state,dispatch);
                native_campaign_resource_load_tu15::ResourceLoad resource(state,dispatch);
                native_campaign_cached_tags_tu15::CachedTags tags(state,dispatch);
                native_campaign_cache_signature_tu15::CacheSignature signature(state,dispatch);
                try {
                    switch(entry) {
                    case 0x1916e8u:restart.load_map_resources();break;
                    case 0x19170au:restart.complete_map_start();break;
                    case 0x13ac4cu:options.complete();break;
                    case 0x70bd3u:options.fill_from_local_entropy();break;
                    case 0x1918a4u:resource.load_classified_map();break;
                    case 0x1918d5u:resource.finish_cache_load();break;
                    case 0x19190du:resource.publish_unavailable_map();break;
                    case 0x191f25u:resource.query_temporary_cache();break;
                    case 0x191f42u:resource.close_temporary_probe();break;
                    case 0x12530fu:tags.load_selected_header();break;
                    case 0x125354u:tags.acquire_backing();break;
                    case 0x1253b2u:tags.read_first_section();break;
                    case 0x1253d6u:tags.finish_first_section();break;
                    case 0x12549cu:tags.read_second_section();break;
                    case 0x1254d8u:tags.finish_second_section();break;
                    case 0x125506u:tags.publish_tag_index();break;
                    case 0x21b55au:signature.prepare_after_lookup();break;
                    case 0x21b574u:signature.finish_prepare();break;
                    case 0x21b5d4u:signature.finish_update();break;
                    case 0x21b60eu:signature.finish_commit();break;
                    default:throw std::logic_error("Unknown recovery comparison stage");
                    }
                } catch(...) { abi=state.save();throw; }
                abi=state.save();
            } else {
                check(native_campaign_map_recovery_tu15_owns_entry(entry),"production entry admission");
                native_campaign_map_recovery_tu15_run(memory,entry,abi,fp,services,observe);
            }
        } catch(const Boundary &edge) { boundary=edge.edge; }
        check(boundary==fixture.at("boundary"),"provider boundary");
        check(sites==fixture.at("sites"),"instruction observation order");
        check(stores==fixture.at("stores"),"retained store order");
        check(Json(abi.gp)==fixture.at("end_gp"),"general registers");
        check((abi.eflags&0x8c5u)==fixture.at("end_flags"),"defined flags");
        for(unsigned i=0;i<memory.banks.size();++i)
            check(hex(memory.banks[i].bytes)==fixture.at("banks").at(i).at(2).get<std::string>(),"retained bytes");
        writes+=stores.size();
    }
    std::cout<<rows.size()<<" original recovery cases and "<<writes<<" ordered stores match\n";
    return 0;
} catch(const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    native = 'src/campaign/native_campaign_map_recovery_tu15.cpp'
    sources = (native, 'include/halo2/native_campaign_map_recovery_tu15.hpp',
               'src/campaign/native_campaign_bsp_cache_load_tu15.hpp',
               'src/campaign/native_campaign_game_exit_tu15.hpp',
               'src/campaign/native_campaign_game_options_tu15.hpp',
               'src/campaign/native_campaign_cache_retirement_tu15.hpp',
               'src/campaign/native_campaign_game_restart_tu15.hpp',
               'src/campaign/native_campaign_resource_load_tu15.hpp',
               'src/campaign/native_campaign_cached_tags_tu15.hpp',
               'src/campaign/native_campaign_map_phase_preparation_tu15.hpp',
               'src/campaign/native_campaign_cache_build_check_tu15.hpp',
               'src/campaign/native_campaign_cache_blocking_read_tu15.hpp',
               'src/campaign/native_campaign_cache_header_validation_tu15.hpp',
               'src/campaign/native_campaign_cache_kind_capacity_tu15.hpp',
               'src/campaign/native_campaign_cache_path_compare_tu15.hpp',
               'src/campaign/native_campaign_cache_path_tu15.hpp',
               'src/campaign/native_campaign_cache_registry_lookup_tu15.hpp',
               'src/campaign/native_campaign_cache_signature_initialization_tu15.hpp',
               'src/campaign/native_campaign_cache_signature_lifecycle_tu15.hpp',
               'src/campaign/native_campaign_cache_signature_result_tu15.hpp',
               'src/campaign/native_campaign_cache_sha1_tu15.hpp',
               'src/campaign/native_campaign_cache_signature_tu15.hpp',
               'src/campaign/native_campaign_cache_signature_sdk_tu15.hpp',
               'src/campaign/native_campaign_cache_signing_path_tu15.hpp',
               'src/campaign/native_campaign_cache_signing_registration_tu15.hpp',
               'src/campaign/native_campaign_cache_ascii_lowercase_tu15.hpp',
               'src/campaign/native_campaign_menu_local_users_tu15.hpp',
               'src/campaign/native_campaign_menu_local_user_comparator_tu15.hpp',
               'src/physics/runtime/native_tu15_stack_probe_abi.hpp',
               'src/platform/native_tu15_millisecond_clock.hpp',
               str(Path(__file__).resolve().relative_to(ROOT)))

    def pins():
        return {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in sources}

    before = pins()
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert struct.unpack('<5I', image.read(0x191958, 20)) == (0x1918ab,)*3 + (0x1918b5, 0x19190d)
    code = _Code(image, '.text')
    rows = []
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        for seed in range(4):
            rows.append(capture(cpu, image, code, 'fresh-menu', seed, 0x191d90, 0x32bbae))
            rows.append(capture(cpu, image, code, 'nested-recovery', seed, 0x191d90, 0x12ecf0, guard=seed+1))
            rows.append(capture(cpu, image, code, 'partition', seed, 0x191c50, 0x12ecf0))
            rows.append(capture(cpu, image, code, 'menu-options', seed, 0x191f60, 0x32bbae))
            rows.append(capture(cpu, image, code, 'option-defaults-return', seed, 0x13ac4c, STOP))
            rows.append(capture(cpu, image, code, 'menu-comparator-return', seed, 0x13b0e0, STOP))
            rows.append(capture(cpu, image, code, 'network-entropy-entry', seed, 0x13abf0, 0x3d71a0, network=0x81))
            rows.append(capture(cpu, image, code, 'cache-clear-return', seed, 0x11e580, STOP))
            rows.append(capture(cpu, image, code, 'cache-open-handle-entry', seed, 0x125570, 0x1a3ca0,
                                cache_handle=0x90240010+seed))
            for count in (-3, 0, 1, 8, 13):
                rows.append(capture(cpu, image, code, 'local-entropy-return', seed, 0x70bd3, STOP, count=count))
            rows.append(capture(cpu, image, code, 'resource-classifier-entry', seed, 0x191890, 0x1a4320))
            rows.append(capture(cpu, image, code, 'map-phase-preparation', seed, 0x191a10, STOP))
            rows.append(capture(cpu, image, code, 'cached-tags-signature-initializer', seed, 0x1252e0, 0x32a4e0))
            for restricted in (False, True):
                rows.append(capture(cpu, image, code, 'signature-prepare-lookup', seed, 0x21b540, 0x11f2f0,
                                    read_restricted=restricted))
            rows.append(capture(cpu, image, code, 'cache-path-lowercase-return', seed, 0x32b946, STOP))
            rows.append(capture(cpu, image, code, 'signature-registration-return', seed, 0x21b770, STOP))
            rows.append(capture(cpu, image, code, 'unsigned-read-exception', seed, 0x21b8e0, 0x11f2f0))
            for restricted, mode, stop in ((False, 0, STOP), (True, 1, STOP), (True, 0, 0x21b8e0)):
                rows.append(capture(cpu, image, code, 'signature-read-option', seed, 0x21b55a, stop,
                                    mode=mode, read_restricted=restricted))
            rows.append(capture(cpu, image, code, 'signature-failed-path-descriptor', seed, 0x21b574, 0x32a4e0))
            for required, error, stop in ((False, False, STOP), (True, True, STOP), (True, False, 0x2e100a)):
                rows.append(capture(cpu, image, code, 'signature-update-block', seed, 0x21b5b0, stop,
                                    live_signature=True, signing_required=required, signature_error=error))
            for mode, stop in ((0, STOP), (1, 0x21b5f0)):
                rows.append(capture(cpu, image, code, 'signature-update-result', seed, 0x21b5d4, stop, mode=mode))
            for live in (False,True):
                rows.append(capture(cpu, image, code, 'signature-close', seed, 0x21b5f0, 0x2e1004 if live else STOP,
                                    live_signature=live, signing_required=True))
                rows.append(capture(cpu, image, code, 'signature-discard', seed, 0x21b710, 0x122c0 if live else STOP,
                                    live_signature=live))
            for mode in (0, 1):
                rows.append(capture(cpu, image, code, 'signature-close-result', seed, 0x21b60e, STOP, mode=mode,
                                    live_signature=True, signing_required=True))
            rows.append(capture(cpu, image, code, 'sdk-signature-begin', seed, 0x2e07e5, 0x2e07a4))
            for sdk_kind in (0, 1, 2, 3, 4, 0xffffffff):
                rows.append(capture(cpu, image, code, 'sdk-signature-update-kind', seed, 0x2e07f9,
                                    0x2e100a if sdk_kind in (0,1,2,4) else STOP, sdk_kind=sdk_kind))
                close_target={0:0x2e06a7,1:0x2e06a7,2:0x2e1004,4:0x2e1004}.get(sdk_kind,STOP)
                rows.append(capture(cpu, image, code, 'sdk-signature-close-kind', seed, 0x2e0847,
                                    close_target, sdk_kind=sdk_kind))
            rows.append(capture(cpu, image, code, 'cached-tag-header-copy', seed, 0x12530f, 0x125260))
            for cache_case, stop in enumerate((0x2db4ca, 0x21b710, 0x21b710)):
                rows.append(capture(cpu, image, code, 'cached-tag-partition', seed, 0x125354, stop, cache_case=cache_case))
            for entry in (0x1253b2, 0x12549c):
                rows.append(capture(cpu, image, code, 'cached-tag-block-read', seed, entry, 0x125870))
            for entry in (0x1253d6, 0x1254d8):
                rows.append(capture(cpu, image, code, 'cached-tag-signature-input', seed, entry, 0x21b5b0, delivered=True))
                rows.append(capture(cpu, image, code, 'cached-tag-read-failure', seed, entry, 0x1a3ca0,
                                    cache_handle=0x9200+seed))
            for cache_case, stop in enumerate((STOP, 0x21b710, 0x21b710, 0x21b710)):
                rows.append(capture(cpu, image, code, 'cached-tag-publication', seed, 0x125506, stop,
                                    cache_case=cache_case))
            rows.append(capture(cpu, image, code, 'temporary-probe-entry', seed, 0x191ef0, 0x12ecf0))
            rows.append(capture(cpu, image, code, 'temporary-query-entry', seed, 0x191f25, 0x166770))
            rows.append(capture(cpu, image, code, 'temporary-close-return', seed, 0x191f42, STOP))
            for kind, stop in enumerate((0x191ef0, 0x191ef0, 0x191ef0, 0x191a10, STOP)):
                rows.append(capture(cpu, image, code, 'resource-kind', seed, 0x1918a4,
                                    stop, kind=kind))
            for delivered in (False, True):
                rows.append(capture(cpu, image, code, 'resource-delivery-result', seed, 0x1918d5,
                                    0x11ef70 if delivered else 0x191af0, delivered=delivered))
            for enabled, mode in ((0, 3), (1, 3), (1, 8), (1, 7)):
                rows.append(capture(cpu, image, code, 'resource-unavailable', seed, 0x19190d,
                                    0x5a080 if enabled and mode in (3, 8) else STOP, diagnostic=enabled, mode=mode))
            rows.append(capture(cpu, image, code, 'restart-request-clear', seed, 0x1916a0, 0x191cf0))
            rows.append(capture(cpu, image, code, 'restart-cache-clear', seed, 0x1916e8, 0x191890))
            for label, mode, stop in (('restart-campaign', 1, 0x191e90), ('restart-menu', 3, 0x12eaa0),
                                      ('restart-other-mode', 8, STOP), ('restart-activation-failure', 3, 0x191d90)):
                rows.append(capture(cpu, image, code, label, seed, 0x19170a, stop, mode=mode))
            for enabled, mode in ((0, 3), (1, 0), (1, 3), (1, 8), (0xff, 7)):
                tail = enabled and mode in (3, 8)
                label = 'diagnostic-tail' if tail else 'notice-return'
                rows.append(capture(cpu, image, code, label, seed, 0x12ea10, 0x5a080 if tail else STOP,
                                    diagnostic=enabled, mode=mode))
    source, fixture, binary = (scratch / part for part in ('compare.cpp', 'fixture.json', 'compare'))
    source.write_text(PROBE)
    fixture.write_text(json.dumps(rows, separators=(',', ':')))
    results = {}
    for compiler in ('g++', 'clang++'):
        subprocess.run([compiler, '-std=c++20', '-O2', '-Iinclude', '-Isrc', str(source), native,
                        '-o', str(binary)], cwd=ROOT, check=True)
        results[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        print(results[compiler], flush=True)
    assert pins() == before
    report = dict(passed=True, original_sha256=NEW_PIN, original_instructions_patched=False,
                  source_sha256=before, case_counts=dict(Counter(row['name'] for row in rows)),
                  ordered_stores=sum(len(row['stores']) for row in rows), compilers=results,
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
