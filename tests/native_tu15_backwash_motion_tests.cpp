#include "native_tu15_movement_differential.hpp"
#include "physics/runtime/native_tu15_normalize_vector_bridge.hpp"
#include "physics/vehicles/native_tu15_backwash_motion.hpp"
#include <nlohmann/json.hpp>
#include <iostream>

using namespace frame_misc_harness;
using namespace movement_differential;
using MotionState = halo2::physics_vehicle_motion_detail::MotionState;
namespace {
constexpr Word base = 0x62000000, left = base + 512, right = base + 768;
constexpr Word output = base + 1024, stack = base + 1664;
constexpr Word half = 0x3f000000, one = 0x3f800000;
constexpr Word rotation = 0x144620, axis = 0x11eeb0;
using Binding = PhysicsInstructionRemapTu15::Binding;
using Info = std::span<const Binding>;
using Json = nlohmann::json;

void require(bool passed, const char* message) {
    if (!passed) throw std::runtime_error(message);
}

void run_30bd0(MotionState&);
#include "motion.inc"

bool linked_case{};
void run_30bd0(MotionState& state) {
    if (linked_case) return linked::run_30bd0(state);
    log_call(entry_hash(state, 0x30bd0));
    auto& g = state.gp;
    if (reject_child) {
        g[1] = 0x4832;
        throw std::runtime_error("Interrupted axis normalization");
    }
    const auto after = state.pop();
    require(after == 0x120176, "Incorrect normalize return");
    if (policy % 6 == 1) g[6] = right;
    if (policy % 6 == 2) g[7] = output + 20;
    g[0] = 0xa25c0200 + policy;
    g[1] = g[0] + 1;
    g[2] = g[0] + 2;
    state.flags.minus(policy, 3, 4);
    state.xmm[0] = _mm_castsi128_ps(_mm_set_epi32(1, 2, 3, policy % 5 ? half : 0));
    if (activate_trace) activate_trace();
}

Info remap(Word entry) {
    if (entry == rotation) return sites_144620;
    return sites_11eeb0;
}
bool native(Word entry, MotionState& state) {
    return entry == rotation ? candidate_144620(state) : candidate_11eeb0(state);
}
void original(Word entry, MotionState& state) {
    if (entry == rotation) authority_144620(state);
    else authority_11eeb0(state);
}

Case fixture(Word entry, unsigned n) {
    Case c;
    std::mt19937 rng(entry ^ n);
    std::mt19937_64 numbers(entry + n);
    random_abi(rng, c, stack);
    c.policy = n;
    auto& m = c.memory;
    auto& g = c.abi.gp;
    m.put(stack, 0x63000000);
    m.put(0x46a0ec, 0x38d1b717);
    m.put(0x46a0d0, one);
    m.put(0x556554, 0x40490fdb);
    m.put(0x556558, 0x40c90fdb);
    auto value = [&](Word normal) { return n >= 48 && (rng() & 1) ? special_float(numbers) : normal; };
    for (Word i = 0; i < 9; ++i) {
        m.put(left + 4 * i, value(u(float(i + 3) * 0.25f)));
        m.put(right + 4 * i, value(u(float(int(i) - 5) * 0.75f)));
        m.put(output + 4 * i, value(u(float(i ^ 3) * 0.5f)));
    }
    if (entry == rotation) {
        g[0] = output;
        g[1] = n & 1 ? output : right;
        g[2] = n & 2 ? output : left;
        if (n % 12 == 7) g[1] = output + 4;
        if (n % 12 == 8) g[2] = stack - 36;
        if (n % 12 == 9) g[0] = stack - 36;
        if (n % 12 == 10) g[2] = left + 3;
    } else {
        // The real 30BD0 requires space for five temporary x87 values.
        c.abi.x87_depth %= 4;
        g[0] = left;
        g[6] = n % 6 == 1 ? left : n % 6 == 2 ? left + 4 : output;
        g[7] = n % 6 == 3 ? output + 4 : output + 16;
        for (Word i = 0; i < 3; ++i)
            m.put(left + 4 * i, value(n % 11 == 0 ? 0 : i == (n % 3) ? one : half));
        m.put(left + 12, value(n % 7 == 0 ? 0 : n % 2 ? half : 0xbf000000));
    }
    return c;
}

enum class Change { none, trace_first, trace_second, replace, trace_all };

Result run(Bank& bank, Word entry, const Case& c, bool candidate, bool mapped, Change change) {
    Result result;
    bool tracing = change == Change::trace_all;
    SourcePhysicsContactRecordObserver observe = [&](const auto& event) {
        result.stores.push_back(event);
        if (event.instruction == c.reject_after_store_pc)
            throw std::runtime_error("Rejected motion store");
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](Word pc) {
        result.cursor = pc;
        if (tracing) result.instructions.push_back(pc);
    };
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    auto& cursor = services.instruction_cursor;
    cursor.position = &result.cursor;
    cursor.service_sites = sites;
    cursor.callback_type = &services.instruction.target_type();
    cursor.executor = std::this_thread::get_id();
    cursor.literal_service_sites = cursor.observation_only_stores = true;
    if (change == Change::trace_second) cursor.second_trace = &tracing;
    else cursor.first_trace = &tracing;
    auto adapter = services;
    adapter.instruction = PhysicsInstructionRemapTu15{&services, remap(entry)};
    activate_trace = [&] {
        if (change == Change::trace_first || change == Change::trace_second) tracing = true;
        if (change == Change::replace) services.instruction = [&](Word pc) {
            result.cursor = pc;
            result.instructions.push_back(pc);
        };
    };
    std::fenv_t saved;
    std::fegetenv(&saved);
    MotionState state{bank, observe, mapped ? adapter : services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(c.abi);
    _mm_setcsr(c.mxcsr);
    policy = c.policy;
    call_log = &result.calls;
    try {
        if (candidate) result.admitted = native(entry, state);
        if (candidate && change == Change::trace_all) {
            require(!result.admitted, "Bypassed active motion trace");
            result.admitted = true;
            original(entry, state);
        } else if (!candidate) original(entry, state);
    } catch (const std::exception& e) {
        result.fault = e.what();
    }
    result.mxcsr = _mm_getcsr();
    result.abi = state.save();
    std::fesetenv(&saved);
    call_log = nullptr;
    activate_trace = {};
    return result;
}

unsigned refusals(Word entry) {
    auto c = fixture(entry, 0);
    SourcePhysicsContactRuntimeServices source;
    source.instruction = [](Word) { throw std::runtime_error("Unexpected instruction"); };
    auto& cursor = source.instruction_cursor;
    Word position{};
    constexpr std::array services{0x38846eu, 0x21f590u, 0x33b595u};
    cursor.position = &position;
    cursor.service_sites = services;
    cursor.callback_type = &source.instruction.target_type();
    cursor.executor = std::this_thread::get_id();
    cursor.literal_service_sites = cursor.observation_only_stores = true;
    SourcePhysicsContactRecordObserver observe;
    auto refuse = [&](const auto& binding, auto image) {
        Bank bank(c.memory);
        MotionState state{bank, observe, binding, image};
        state.load(c.abi);
        const auto before = state.save();
        require(!native(entry, state), "Unexpected motion admission");
        require(!position && bank.log.empty() && same_abi(state.save(), before), "Motion refusal changed state");
    };
    refuse(source, SourcePhysicsContactImage::MapPack11);
    const auto table = remap(entry);
    std::vector<Binding> altered(table.begin(), table.end());
    auto adapter = source;
    adapter.instruction = PhysicsInstructionRemapTu15{&source, altered};
    for (auto& row : altered) {
        row.value ^= 1;
        refuse(adapter, SourcePhysicsContactImage::TitleUpdate15);
        row.value ^= 1;
    }
    observe = [](const auto&) { throw std::runtime_error("Unexpected store"); };
    cursor.observation_only_stores = false;
    refuse(source, SourcePhysicsContactImage::TitleUpdate15);
    refuse(adapter, SourcePhysicsContactImage::TitleUpdate15);
    const std::array service{entry};
    cursor.service_sites = service;
    cursor.observation_only_stores = true;
    refuse(source, SourcePhysicsContactImage::TitleUpdate15);
    return unsigned(table.size());
}

void compare_owner(Word entry, unsigned count) {
    unsigned compared{}, faults{}, fast{}, views{}, resumed{}, traces{};
    for (unsigned n = 0; n < count; ++n) {
        auto c = fixture(entry, n);
        for (bool mapped : {false, true}) {
            auto compare = [&](Storage kind, Change change = Change::none, std::size_t reject = 0, bool fault = false) {
                Bank left_bank(c.memory), right_bank(c.memory, kind);
                left_bank.reject = right_bank.reject = reject;
                const auto a = run(left_bank, entry, c, false, mapped, change);
                const auto b = run(right_bank, entry, c, true, mapped, change);
                if (!match(entry, n, a, left_bank, b, right_bank))
                    throw std::runtime_error(mapped ? "Remapped motion mismatch" : "Direct motion mismatch");
                require(!a.fault.empty() == fault, "Unexpected motion fault");
                if (change == Change::trace_all) {
                    require(!a.instructions.empty(), "Missing full instruction trace");
                    ++traces;
                } else if (change != Change::none) {
                    require(!a.instructions.empty() && a.instructions.front() == (mapped ? 0x120176u : 0x11eed6u),
                            "Missing axis continuation");
                    ++resumed;
                }
                fast += kind == Storage::pages && right_bank.log.size() < left_bank.log.size();
                views += right_bank.views;
                faults += fault;
                ++compared;
            };
            compare(Storage::ordered);
            compare(Storage::pages);
            compare(Storage::view);
            if (n >= 16) continue;
            compare(Storage::ordered, Change::trace_all);
            Bank probe(c.memory);
            const auto reference = run(probe, entry, c, false, mapped, Change::none);
            for (std::size_t i = 0; i < probe.log.size(); ++i)
                compare(Storage::ordered, Change::none, i + 1, true);
            std::set<Word> store_sites;
            for (const auto& event : reference.stores) store_sites.insert(event.instruction);
            for (Word site : store_sites) {
                c.reject_after_store_pc = site;
                compare(Storage::view, Change::none, 0, true);
            }
            c.reject_after_store_pc = 0;
            if (entry == axis) {
                reject_child = 1;
                compare(Storage::pages, Change::none, 0, true);
                reject_child = 0;
                for (auto change : {Change::trace_first, Change::trace_second, Change::replace})
                    compare(Storage::ordered, change);
            }
        }
    }
    std::cout << Json{{"entry", entry == rotation ? "144620" : "11eeb0"}, {"compared", compared},
                      {"faults", faults}, {"fast_pages", fast}, {"views", views},
                      {"resumed", resumed}, {"trace_fallbacks", traces}, {"refused_maps", refusals(entry)}}.dump() << '\n';
}

std::string hex_data(std::span<const std::byte> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string text;
    text.reserve(bytes.size() * 2);
    for (auto b : bytes) {
        const auto v = std::to_integer<unsigned>(b);
        text += digits[v >> 4];
        text += digits[v & 15];
    }
    return text;
}

Json replay(Word entry, unsigned n, unsigned id) {
    auto c = fixture(entry, n);
    linked_case = true;
    Bank memory(c.memory, Storage::pages);
    const auto result = run(memory, entry, c, true, false, Change::none);
    if (!result.admitted || !result.fault.empty())
        throw std::runtime_error("Motion hardware candidate failed " + result.fault);
    const auto& in = c.abi;
    const auto& out = result.abi;
    auto before = Json::array(), after = Json::array(), stores = Json::array(), live = Json::array();
    require(in.x87_depth == out.x87_depth, "Motion x87 depth changed");
    for (unsigned i = 0; i < in.x87_depth; ++i) {
        require(!std::memcmp(&in.x87[i], &out.x87[i], 10), "Motion x87 input changed");
        live.push_back(hex_data(std::as_bytes(std::span(&in.x87[i], 1)).first(10)));
    }
    const Word delta = entry == rotation ? 0x1390 : 0x12a0;
    for (const auto& e : result.stores) {
        Word instruction = e.instruction;
        if (instruction >= entry) instruction += delta;
        stores.push_back(Json{{"instruction", instruction}, {"address", e.address},
                              {"before", hex_data(e.before)}, {"written", hex_data(e.written)}});
    }
    auto bank = [&](Word ptr, unsigned length) {
        std::vector<std::byte> buffer(length);
        c.memory.read(ptr, buffer);
        before.push_back(Json{{"address", ptr}, {"before", hex_data(buffer)}});
        memory.read(ptr, buffer);
        after.push_back(Json{{"address", ptr}, {"after", hex_data(buffer)}});
    };
    for (Word at : {left, right, output, stack}) bank(at - 128, 192);
    bank(0x46a0d0, 32);
    bank(0x556554, 8);
    auto fp = [](const auto& abi) {
        return Json::array({abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr});
    };
    Json candidate{{"boundary_gp", out.gp}, {"boundary_eflags", out.eflags}, {"boundary_xmm", out.xmm},
                   {"after_fp", fp(out)}, {"banks", after}, {"writes", stores}};
    return Json{{"id", id}, {"name", std::string(entry == rotation ? "rotation_" : "axis_") + std::to_string(n)},
                {"entry", entry + delta}, {"stop_pc", 0x63000000u}, {"stop_before_entries", Json::array()},
                {"strict_writes", true}, {"max_steps", 4096}, {"gp", in.gp}, {"eflags", in.eflags},
                {"xmm", in.xmm}, {"live_x87", live}, {"before_fp", fp(in)}, {"banks", before},
                {"result", candidate}, {"matrix", c.memory.get(stack + 4)}, {"source", c.memory.get(stack + 8)}};
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
    unsigned id{};
    for (Word entry : {rotation, axis}) {
        if (std::string_view(argv[1]) == "physical") {
            for (unsigned n = 0; n != 48; ++n) std::cout << replay(entry, n, id++).dump() << '\n';
        } else compare_owner(entry, unsigned(std::stoul(argv[1])));
    }
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
