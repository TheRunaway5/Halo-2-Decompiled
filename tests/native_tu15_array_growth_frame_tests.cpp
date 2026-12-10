#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_array_allocator_abi.hpp"
#include "physics/runtime/native_tu15_array_growth_frame.hpp"
#include "physics/runtime/native_tu15_pool_allocator_abi.hpp"

#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
namespace growth = halo2::native_tu15_array_growth_frame;
using Json = nlohmann::json;

constexpr std::uint32_t copy_entry = 0x2e2e30u;
constexpr std::uint32_t growth_entry = 0x2e3250u;
constexpr std::uint32_t allocation_entry = 0x149da0u;
constexpr std::uint32_t caller = 0x100f000u;

std::string hex(std::span<const std::byte> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string output;
    output.reserve(bytes.size() * 2u);
    for (const auto byte : bytes) {
        const auto word = std::to_integer<unsigned>(byte);
        output.push_back(digits[word >> 4u]);
        output.push_back(digits[word & 15u]);
    }
    return output;
}

Json banks(const Memory &memory) {
    auto rows = Json::array();
    for (const auto &[page, bytes] : memory.pages)
        rows.push_back({{"address", page << 12u}, {"hex", hex(*bytes)}});
    return rows;
}

Json registers(const SourcePhysicsContactRuntimeAbi &abi) {
    if (abi.x87_depth || abi.active_mmx) throw std::logic_error("Array growth changed the x87 stack");
    return {{"gp", abi.gp}, {"eflags", abi.eflags}, {"xmm_words", abi.xmm},
        {"fs_base", abi.fs_base}, {"mxcsr", abi.floating_point->mxcsr}, {"x87_values", Json::array()},
        {"x87_control_word", abi.floating_point->x87_control_word}, {"x87_status", abi.x87_status}, {"x87_tag", 0xffffu}};
}

void read_banks(const Json &banks, Memory &memory) {
    for (const auto &bank : banks) {
        auto address = bank.at("address").get<std::uint32_t>();
        const auto &bytes = bank.at("hex").get_ref<const std::string &>();
        const auto nibble = [](char digit) { return unsigned(digit < 'a' ? digit - '0' : digit - 'a' + 10); };
        for (std::size_t index = 0; index < bytes.size(); index += 2)
            memory.put(address++, nibble(bytes[index]) * 16u + nibble(bytes[index + 1]), 1u);
    }
}

Json run_genuine_pool(Json &expected) {
    Memory memory;
    read_banks(expected.at("initial_banks"), memory);
    const auto &input = expected.at("entry_abi");
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp = input.at("gp").get<decltype(abi.gp)>();
    abi.eflags = input.at("eflags");
    abi.xmm = input.at("xmm_words").get<decltype(abi.xmm)>();
    abi.x87_status = input.at("x87_status");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{input.at("x87_control_word"), input.at("mxcsr")};
    FpScope scope(*abi.floating_point);
    auto writes = Json::array();
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        writes.push_back({{"instruction", store.instruction}, {"address", store.address},
            {"before", hex(store.before)}, {"written", hex(store.written)}});
    };
    SourcePhysicsContactRuntimeServices services;
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    auto owners = Json::array();
    const auto pool = [&](auto &live, auto target, auto) {
        owners.push_back(target);
        if (target == 0x233250u && native_pool_allocator_detail::allocate(live)) return;
        if (target == 0x233420u && native_pool_allocator_detail::release(live, [](auto &, auto, auto) {
                throw std::logic_error("Qualified pool routed to an external owner");
            })) return;
        throw std::logic_error("Unqualified native pool owner");
    };
    const auto router = [&](auto &live, auto target, auto site, bool tail) {
        owners.push_back(target);
        if (tail) throw std::logic_error("Array growth requested an unexpected tail owner");
        if (target == allocation_entry && site == 0x2e327bu && native_array_allocator_detail::allocate(live,
                [&](auto &nested, auto callee, auto call_site, bool router_tail) {
                    if (router_tail) throw std::logic_error("Initialized primary pool unexpectedly tail called");
                    pool(nested, callee, call_site);
                })) return;
        if (target == 0x149e00u && site == 0x2e32b0u && native_array_allocator_detail::release(live,
                [&](auto &nested, auto callee, auto call_site, bool router_tail) {
                    if (router_tail) throw std::logic_error("Initialized primary pool unexpectedly tail called");
                    pool(nested, callee, call_site);
                })) return;
        throw std::logic_error("Unqualified native growth router");
    };
    if (!growth::grow(state, router, true)) throw std::logic_error("Initialized-pool growth did not run natively");
    return {{"id", expected.at("id")}, {"exit", registers(state.save())},
        {"writes", writes}, {"final_banks", banks(memory)}, {"owners", owners}};
}

Json run(std::mt19937 &random, unsigned index, bool selected_pcs, bool tracing) {
    constexpr auto buffer = 0x60010000u;
    constexpr auto header = 0x60011000u;
    constexpr auto allocator = 0x486080u;
    constexpr auto table = 0x45f4ccu;
    const bool growing = index % 3u == 0u;
    const bool descending = index % 2u == 1u;
    const auto stack = 0x60000800u + index % 16u;
    Case fixture;
    random_abi(random, fixture, stack);
    fixture.abi.eflags = (fixture.abi.eflags & ~0x400u) | (descending ? 0x400u : 0u);
    fixture.abi.x87_depth = fixture.abi.x87_status = 0;
    fixture.abi.floating_point = SourcePhysicsFactoryFloatingPoint{0x27fu, fixture.mxcsr};
    auto &initial = fixture.memory;
    initial.put(stack, caller);
    if (growing) {
        constexpr std::array counts{0u, 1u, 4u, 7u, 0x7fffffffu, 0x80000000u, 0xffffffffu};
        constexpr std::array strides{0u, 1u, 3u, 4u, 16u, 128u, 0x80000000u};
        const auto iteration = index / 3u;
        initial.put(stack + 4u, header);
        initial.put(stack + 8u, strides[iteration / counts.size() % strides.size()]);
        initial.put(header + 4u, counts[iteration % counts.size()]);
        initial.put(0x48c938u, allocator);
        initial.put(allocator, table);
        initial.put(table + 0x10u, allocation_entry);
    } else {
        constexpr std::array offsets{-17, -4, -1, 0, 1, 3, 4, 17, 87};
        const auto source = buffer + 0x80u + index % 4u;
        const auto size = (index / 3u) % 34u;
        const auto displacement = offsets[(index / 6u) % offsets.size()];
        for (unsigned offset = 0; offset < 256u; offset += 4u)
            initial.put(buffer + offset, std::uint32_t(random()));
        initial.put(stack + 4u, source + std::uint32_t(displacement));
        initial.put(stack + 8u, source);
        initial.put(stack + 12u, size);
    }

    auto memory = initial.clone();
    auto writes = Json::array();
    auto instructions = Json::array();
    const auto actual = [=](auto pc) { return selected_pcs ? pc : pc + 0x3ad0u; };
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        writes.push_back({{"instruction", actual(store.instruction)}, {"address", store.address},
            {"before", hex(store.before)}, {"written", hex(store.written)}});
    };
    std::uint32_t cursor{};
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](auto pc) { cursor = pc; instructions.push_back(actual(pc)); };
    constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction_cursor = {&cursor, &tracing, nullptr, service_sites, std::this_thread::get_id(),
        &services.instruction.target_type(), true, true};
    FpScope scope(*fixture.abi.floating_point);
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(fixture.abi);
    const auto entry = growing ? growth_entry : copy_entry;
    auto exit = caller;
    struct AllocatorBoundary {};
    try {
        if (growing) {
            const auto route = [&](auto &live, auto target, auto site, bool tail) {
                if (target != allocation_entry || actual(site) != 0x2e327bu || tail ||
                    memory.get(live.gp[4]) != 0x2e327eu || live.gp[1] != allocator)
                    throw std::logic_error("Array growth called the wrong original allocator");
                throw AllocatorBoundary{};
            };
            if (!growth::grow(state, route, selected_pcs)) throw std::logic_error("Array growth bypassed the native owner");
            throw std::logic_error("Array growth skipped the original allocator");
        }
        if (!growth::copy(state, selected_pcs)) throw std::logic_error("Array copy bypassed the native owner");
    } catch (const AllocatorBoundary &) {
        exit = allocation_entry;
    }
    if (actual(cursor) != (growing ? 0x2e327bu : 0x2e2e4eu))
        throw std::logic_error("Array instruction cursor lost its final site");
    return {{"id", index}, {"entry", entry}, {"exit_entry", exit}, {"return_address", caller},
        {"initial_banks", banks(initial)}, {"final_banks", banks(memory)}, {"entry_abi", registers(fixture.abi)},
        {"exit", registers(state.save())}, {"native_writes", writes}, {"native_instructions", instructions}};
}
} // namespace

int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    const std::string_view mode = argv[1];
    if (mode == "pool") {
        Json input;
        std::cin >> input;
        auto results = Json::array();
        for (auto &test : input) results.push_back(run_genuine_pool(test));
        std::cout << results.dump() << '\n';
        return 0;
    }
    if (mode != "selected" && mode != "canonical" && mode != "cursor") return 2;
    std::mt19937 random(0x2e3250u);
    auto cases = Json::array();
    for (unsigned index = 0; index < 204u; ++index)
        cases.push_back(run(random, index, mode == "selected", mode != "cursor"));
    std::cout << cases.dump() << '\n';
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
