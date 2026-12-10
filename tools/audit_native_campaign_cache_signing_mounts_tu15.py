#!/usr/bin/env python3
"""Measure signing-data ownership in the native cold and offline XBE factories."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess

from build_launcher_engine import ROOT, tu15_gameplay_reference
from prepare_mcc_cache_signing_data_tu15 import ARCHIVE_SHA256, extract


FACTORIES = (
    'src/platform/native_tu15_world_memory.cpp', 'src/runtime/source_runtime_image.cpp',
    'src/runtime/source_runtime_memory.cpp',
)
ADMISSION = ('src/assets/mcc_prepared_map_owner.cpp', 'src/assets/mcc/mcc_native_map_owner.cpp')
PROBE = r'''
#include "halo2/native_tu15_world_memory.hpp"
#include "halo2/prepared_cache_signing_data_tu15.hpp"
#include "halo2/source_runtime_image.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <openssl/evp.h>

using namespace halo2;
using nlohmann::json;
std::string digest(std::span<const std::byte> bytes) {
    std::array<unsigned char, 32> data{};
    unsigned size{};
    if (EVP_Digest(bytes.data(), bytes.size(), data.data(), &size, EVP_sha256(), nullptr) != 1 ||
        size != data.size())
        throw std::runtime_error("SHA-256 failed");
    constexpr char nibble[] = "0123456789abcdef";
    std::string result;
    for (const auto value : data) {
        result += nibble[value >> 4u];
        result += nibble[value & 15u];
    }
    return result;
}
json inspect(const SourceRuntimeMemory &bank) {
    json result = json::array();
    constexpr std::array<std::pair<unsigned, unsigned>, 22> ranges{{
        {0x453c28u, 0xe38u}, {0x52beb0u, 0x15e5u}, {0x48d508u, 4u}, {0x47c610u, 0x11fu},
        {0x47c730u, 0x3cu}, {0x46e8e4u, 4u}, {0x41fc4au, 512u}, {0x45f0f0u, 49},
        {0x462954u, 49}, {0x462988u, 47}, {0x4629b8u, 53}, {0x4629f0u, 47}, {0x462a20u, 43},
        {0x462a4cu, 51}, {0x462a80u, 47}, {0x462ab0u, 51}, {0x462ae4u, 41}, {0x462b10u, 41},
        {0x462b3cu, 45}, {0x462b6cu, 45}, {0x462b9cu, 49}, {0x462bd0u, 41}
    }};
    for (const auto [address, count] : ranges) {
        json owners = json::array();
        bank.visit_region_metadata([&](const auto &region) {
            if (std::uint64_t(region.address) < std::uint64_t(address) + count &&
                std::uint64_t(address) < std::uint64_t(region.address) + region.bytes) {
                owners.push_back({{"base",region.address},{"size",region.bytes},{"owner",region.owner},
                                  {"read_only",region.access==SourceRuntimeMemory::Access::ReadOnly}});
            }
        });
        const auto view = bank.try_read_view(address, count);
        json row{{"address",address},{"size",count},{"owners",owners},{"accessible",view.has_value()}};
        if (view) {
            row["sha256"] = digest(*view);
            row["all_zero"] = std::ranges::all_of(*view, [](auto value) { return value == std::byte{}; });
            row["read_only"] = bank.is_read_only(address, count);
        }
        result.push_back(std::move(row));
    }
    return result;
}
int main(int argc, char **argv) try {
    if (argc != 3) return 2;
    SourceRuntimeKernelTickCount tick{0x60212000u, {}, "native monotonic millisecond tick-count data import"};
    auto cold = native_tu15_world_memory(tick);
    const auto xbe = load_source_runtime_image(argv[1], SourcePhysicsContactImage::TitleUpdate15, tick);
    const auto before = inspect(cold);
    const auto original = inspect(xbe);
    for (const auto [address,size] : std::array{std::pair{0x46e8e4u,4u},std::pair{0x41fc4au,512u}}) {
        if (!std::ranges::equal(cold.view(address,size),xbe.view(address,size)))
            throw std::runtime_error("Native locale classification differs from the original");
    }
    if (cold.is_read_only(0x46e8e4u,4) || !cold.is_read_only(0x41fc4au,512))
        throw std::runtime_error("Native locale classification access differs");
    for (const auto [address,size] : std::array{std::pair{0x556590u,0x800u},std::pair{0x566ad8u,6u*0x804u}}) {
        if (cold.is_read_only(address,size) || !std::ranges::equal(cold.view(address,size),xbe.view(address,size)))
            throw std::runtime_error("Native cold cache-header storage differs from the original");
    }
    for (const auto [address,size] : std::array{std::pair{0x44892cu,4u},std::pair{0x45c3b8u,15u}}) {
        if (!cold.is_read_only(address,size) || !std::ranges::equal(cold.view(address,size),xbe.view(address,size)))
            throw std::runtime_error("Native cache build operand differs from the original");
    }
    for (const auto [address,size] : std::array{std::pair{0x46078cu,15u},
            std::pair{0x46079cu,7u},std::pair{0x45cfdcu,2u}}) {
        if (!cold.is_read_only(address,size) || !std::ranges::equal(cold.view(address,size),xbe.view(address,size)))
            throw std::runtime_error("Native cache path operand differs from the original");
    }
    std::ifstream archive(argv[2],std::ios::binary);
    if (!archive) throw std::runtime_error("Private signing archive unavailable");
    const std::string bytes{std::istreambuf_iterator<char>(archive),{}};
    const auto admitted = admit_prepared_cache_signing_data_tu15(std::as_bytes(std::span(bytes)));
    admitted->mount(cold);
    for (const auto [address,size] : PreparedCacheSigningDataTu15::regions) {
        if (!cold.is_read_only(address,size) || !std::ranges::equal(cold.view(address,size),xbe.view(address,size)))
            throw std::runtime_error("Mounted signing data differs in bytes or access");
    }
    const auto after = inspect(cold);
    for (const auto index : {1,2,3,5,6}) {
        if (before[index]!=after[index]) throw std::runtime_error("Signing mount changed a separate cold owner");
    }
    const auto result = json{{"prepared_world_cold_factory",before},{"explicit_xbe_reference_factory",original},
                             {"prepared_world_after_typed_mount",after}};
    std::cout << "CACHE_SIGNING_MOUNT_RECEIPT " << result.dump() << std::endl;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference', type=Path)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    build = args.build.resolve(strict=True)
    reference = tu15_gameplay_reference(args.reference)
    if reference is None:
        raise SystemExit('No authenticated local English TU1.5 reference image is configured')

    paths = (*FACTORIES, *ADMISSION, 'include/halo2/prepared_cache_signing_data_tu15.hpp',
             'tools/prepare_mcc_cache_signing_data_tu15.py', str(Path(__file__).resolve().relative_to(ROOT)))
    def pins():
        return {path: hashlib.sha256((ROOT / path).read_bytes()).hexdigest() for path in paths}
    before = pins()
    source = scratch / 'audit.cpp'
    source.write_text(PROBE)
    archive = scratch / 'tu15-cache-signing.bin'
    archive.write_bytes(extract(reference))
    ninja_path = build / 'build.ninja'
    ninja = ninja_path.read_bytes()
    target = 'native_tu15_overlap_query_handoff_tests'
    block = ninja.decode().split(f'build {target}:', 1)[1].split('\n\n', 1)[0]
    libs = shlex.split(next(line.split('=', 1)[1] for line in block.splitlines()
                           if line.startswith('  LINK_LIBRARIES =')))
    executable = scratch / 'audit'
    command = ['g++', '-std=c++20', '-O0', f'-I{ROOT / "include"}', f'-I{ROOT / "src"}',
               str(source), *(str(ROOT / name) for name in (*FACTORIES, *ADMISSION)),
               '-o', str(executable), *libs]
    subprocess.run(command, cwd=build, check=True)
    output = subprocess.check_output([executable, reference['path'], archive], text=True, cwd=build)
    marker = 'CACHE_SIGNING_MOUNT_RECEIPT '
    lines = [part.split(marker, 1)[1] for part in output.splitlines() if marker in part]
    if len(lines) != 1:
        raise RuntimeError('Native factory probe did not produce its unique mount receipt')
    result = json.loads(lines[0])
    assert before == pins() and ninja_path.read_bytes() == ninja
    assert all(row['accessible'] for row in result['explicit_xbe_reference_factory'])
    result.update(passed=True, xbe_sha256=reference['sha256'], current_source_sha256=before,
                  retained_link_cohort_build_ninja_sha256=hashlib.sha256(ninja).hexdigest(),
                  retained_link_cohort_target=target, compiled_current_factory_sources=FACTORIES,
                  signing_archive_sha256=ARCHIVE_SHA256, native_typed_mount_verified=True,
                  exact_cold_locale_classification_verified=True,
                  exact_cold_cache_headers_and_build_operands_verified=True,
                  exact_cache_path_operands_verified=True,
                  exact_native_read_only_ranges=17, separate_writable_and_locale_owners_unchanged=True,
                  full_application_world_started=False, retained_large_artifacts=[], owned_scratch=str(scratch))
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')
    for key in ('prepared_world_cold_factory', 'explicit_xbe_reference_factory', 'prepared_world_after_typed_mount'):
        print(key, [(hex(row['address']), row['accessible'], len(row['owners'])) for row in result[key]])


if __name__ == '__main__':
    main()
