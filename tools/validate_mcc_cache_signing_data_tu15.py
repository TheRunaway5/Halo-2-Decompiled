#!/usr/bin/env python3
"""Qualify local signing archive publication, prepared admission and native mounts."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

from build_launcher_engine import ROOT, tu15_gameplay_reference
from mcc_onboarding import REQUIRED
from prepare_mcc_cache_signing_data_tu15 import ARCHIVE_SHA256, ARCHIVE_SIZE, RELATIVE, publish


SOURCES = ('src/assets/mcc_prepared_map_owner.cpp', 'src/assets/mcc/mcc_native_map_owner.cpp',
           'src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
           'src/assets/cache_file_snapshot.cpp')
PROBE = r'''
#include "halo2/mcc_prepared_map_owner.hpp"
#include "halo2/prepared_cache_signing_data_tu15.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

using namespace halo2;
namespace fs = std::filesystem;
using Data = PreparedCacheSigningDataTu15;
std::span<const std::byte> view(std::string_view data) {
    return std::as_bytes(std::span(data.data(),data.size()));
}
std::string read(const fs::path &path) {
    std::ifstream file(path,std::ios::binary);
    if (!file) throw std::runtime_error("Prepared signing probe could not open fixture");
    return {std::istreambuf_iterator<char>(file),{}};
}
void write(const fs::path &path,std::string_view data) {
    std::ofstream file(path,std::ios::binary|std::ios::trunc);
    if (!file.write(data.data(),data.size())) throw std::runtime_error("Fixture write failed");
}
void check(bool actual,std::string_view message) {
    if (!actual) throw std::runtime_error(std::string(message));
}
template<class Error, class Function>
void reject(Function &&run,std::string_view message) {
    try { run(); } catch (const Error&) { return; }
    throw std::runtime_error(std::string(message));
}
int main(int argc,char **argv) try {
    if (argc!=2) return 2;
    const fs::path cache(argv[1]);
    const auto maps=cache/"halo2/h2_maps_win64_dx11";
    const auto map=maps/"lockout.map", shared=maps/"shared.map";
    const auto archive=cache/Data::relative_path;
    const auto expected=read(archive);
    const auto encoded=read(map), shared_data=read(shared);
    const auto admit=[&] { return admit_mcc_prepared_map_owner(map,maps,view(encoded)); };
    const auto owner=admit();
    check(owner && owner->binding && owner->cache_signing_data_tu15,"Scenario archive lost its native owner");
    const auto resource=admit_mcc_prepared_map_owner(shared,maps,view(shared_data));
    check(resource && resource->binding && !resource->cache_signing_data_tu15,"Resource cache inherited World signing data");
    const auto payload=owner->cache_signing_data_tu15;

    auto changed=expected;
    changed[3700]^=1;
    write(archive,changed);
    reject<MccNativeMapOwnerError>([&] { admit(); },"Modified string payload was admitted");
    write(archive,std::string_view(expected).substr(0,expected.size()-1));
    reject<MccNativeMapOwnerError>([&] { admit(); },"Truncated signing archive was admitted");
    write(archive,expected+"x");
    reject<MccNativeMapOwnerError>([&] { admit(); },"Overlong signing archive was admitted");
    fs::remove(archive);
    const auto alias=archive.parent_path()/"alias.bin";
    write(alias,expected);
    fs::create_symlink(alias,archive);
    reject<MccNativeMapOwnerError>([&] { admit(); },"Symlinked signing archive was admitted");
    fs::remove(archive);
    check(!admit()->cache_signing_data_tu15,"Absent optional archive manufactured signing data");
    reject<MccNativeMapOwnerError>([&] {
        (void)admit_mcc_prepared_map_owner(map,maps,view("different encoded map"));
    },"Unowned encoded map inherited signing data");

    SourceRuntimeMemory memory;
    using Access=SourceRuntimeMemory::Access;
    memory.mount(0x47c72cu,std::array<std::byte,3>{},Access::ReadWrite,"existing native status");
    memory.mount(0x52beb0u,std::array<std::byte,0x15e5>{},Access::ReadWrite,"existing native registration");
    memory.mount(0x48d508u,std::array<std::byte,4>{},Access::ReadWrite,"existing native locale");
    memory.mount(Data::regions[0].address,view(expected).first(Data::regions[0].size),
                 Access::ReadOnly,"independent immutable backing");
    payload->mount(memory);
    std::size_t offset{};
    for(const auto [address,size]:Data::regions) {
        check(memory.is_read_only(address,size),"Prepared signing range is mutable");
        check(std::ranges::equal(memory.view(address,size),view(expected).subspan(offset,size)),
              "Owned signing snapshot lost its original bytes");
        offset+=size;
    }
    const auto original=memory.checkpoint();
    payload->mount(memory);
    check(memory.checkpoint()==original,"Prepared signing mount was not idempotent");
    SourceRuntimeMemory conflicted;
    conflicted.mount(Data::regions.back().address+1u,std::array<std::byte,1>{},Access::ReadOnly,"partial conflict");
    const auto prior=conflicted.checkpoint();
    reject<std::invalid_argument>([&] { payload->mount(conflicted); },"Partial conflict was admitted");
    check(conflicted.checkpoint()==prior,"Conflict published partial signing backing");
    SourceRuntimeMemory mutable_table;
    mutable_table.mount(Data::regions[0].address,view(expected).first(Data::regions[0].size),
                        Access::ReadWrite,"same data with mutable policy");
    const auto mutable_prior=mutable_table.checkpoint();
    reject<std::invalid_argument>([&] { payload->mount(mutable_table); },"Mutable alias was admitted");
    check(mutable_table.checkpoint()==mutable_prior,"Mutable conflict changed native memory");
    SourceRuntimeMemory different;
    different.mount(Data::regions[0].address,std::array<std::byte,0xe38>{},Access::ReadOnly,"different literal");
    reject<std::invalid_argument>([&] { payload->mount(different); },"Different immutable bytes were admitted");
    write(archive,expected);
    std::cout<<Data::regions.size()<<" authenticated native ranges and 8 admission controls match\n";
} catch (const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
'''


def prepare_fixture(root):
    cache = root / 'assets/imported/mcc-cache-signing-test'
    for name in REQUIRED:
        path = cache / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b'{}')
    profile = 'H2_MCC_TU15_PREPARATION_V1'
    inventory, maps = {}, []
    for relative in sorted((cache / 'halo2/h2_maps_win64_dx11').glob('*.map')):
        data = f'exact prepared owner fixture for {relative.name}'.encode()
        relative.write_bytes(data)
        digest = hashlib.sha256(data).hexdigest()
        inventory['h2_maps_win64_dx11/' + relative.name] = dict(sha256=digest, bytes=len(data))
        role = 'resources' if relative.name in ('shared.map', 'single_player_shared.map') else 'multiplayer'
        maps.append(dict(map=relative.name, source_sha256=digest, output_sha256=digest, role=role))
    provenance = dict(schema=profile, external_installation_requirement='Halo MCC only',
                      source_files=inventory, native_shader_library={'maps': {}})
    (cache / 'provenance.json').write_text(json.dumps(provenance))
    (cache / 'tag-conversion.json').write_text(json.dumps(dict(profile=profile, maps=maps)))
    return cache


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    reference = tu15_gameplay_reference(args.xbe)
    if reference is None:
        raise SystemExit('An authenticated local English TU1.5 reference image is required')
    files = (*SOURCES, 'include/halo2/prepared_cache_signing_data_tu15.hpp',
             'include/halo2/mcc_prepared_map_owner.hpp', 'include/halo2/cache.hpp', 'src/assets/cache.cpp',
             'tools/prepare_mcc_cache_signing_data_tu15.py', 'tools/validate_mcc_cache_signing_data_tu15.py')
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files}
    local_root = scratch / 'installation'
    cache = prepare_fixture(local_root)
    provenance = (cache / 'provenance.json').read_bytes()
    path = publish(local_root, cache, reference)
    assert path == cache / RELATIVE
    snapshot = path.stat()
    assert publish(local_root, cache, reference) == path and path.stat().st_ino == snapshot.st_ino
    assert path.stat().st_size == ARCHIVE_SIZE and hashlib.sha256(path.read_bytes()).hexdigest() == ARCHIVE_SHA256
    original = path.read_bytes()
    path.write_bytes(b'conflicting local data')
    try:
        publish(local_root, cache, reference)
    except ValueError:
        assert path.read_bytes() == b'conflicting local data'
    else:
        raise AssertionError('Publisher replaced a conflicting local data owner')
    path.write_bytes(original)
    source = scratch / 'probe.cpp'
    source.write_text(PROBE)
    results, commands = {}, []
    for compiler in ('g++','clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-Iinclude', '-Isrc', str(source),
                   *SOURCES, '-lcrypto', '-pthread', '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer'))
        commands.append(command)
        subprocess.run(command, cwd=ROOT, check=True)
        results[compiler] = subprocess.check_output([binary, cache], text=True).strip()
        print(results[compiler], flush=True)
    assert (cache / 'provenance.json').read_bytes() == provenance
    assert not (local_root / 'assets/mcc-source.tsv').exists()
    assert all(hashlib.sha256((ROOT / name).read_bytes()).hexdigest() == pin for name,pin in pins.items())
    report = dict(passed=True, reference_xbe_sha256=reference['sha256'],
                  archive_relative_path=RELATIVE.as_posix(), archive_sha256=ARCHIVE_SHA256,
                  archive_bytes=ARCHIVE_SIZE, mounted_regions=17, runtime_reference_xbe_used=False,
                  private_prepared_owner_synthetic_map=True, actual_cache_map_started=False,
                  prepared_provenance_unchanged=True, launcher_selection_unchanged=True,
                  address_undefined_sanitizers=args.sanitizers, source_sha256=pins,
                  compilers=results, commands=commands, owned_scratch=str(scratch),
                  retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    main()
