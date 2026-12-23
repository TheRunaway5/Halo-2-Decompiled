// Built by tools/validate_native_motion_position_tu15.py. Exercise both
// the authenticated prepared pair and the unmodified 323B20 caller.
#include "physics/runtime/native_tu15_object_motion_tail.hpp"
#include "physics/runtime/native_tu15_rotation_quaternion.hpp"
#include "physics/runtime/native_tu15_motion_position_kernel.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace motion = native_motion_position;
constexpr Word alternate = 0x65000000u;
std::function<void(WorldState &)> after_rotation;
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    require(site == 0x323b69u && target == 0x2e4690u && !tail, "Unexpected 323B20 dispatch");
    s.required(site, target, tail);
}
#include "motion_position.inc"

enum class Route { original, ordinary, direct };
enum class Case {
    clean, presented, changed_registers, basis_alias, point_alias, output_alias, stack_input, stack_output,
    output_guard, output_mutation, output_fp,
    missing_point, missing_basis3, missing_basis2, missing_basis1, missing_basis0, missing_output,
    missing_high, reject_low, reject_high, throw_fp,
    unsealed, observed, traced, wrong_cursor, wrong_owner, wrong_receipt, wrong_stack, stale_policy,
    replaced_owner, wrong_executor, anchored, watch_serial, split_stack, misaligned, registered, guarded,
    no_scope, nested_scope, stale_world, stale_cursor, stale_sites, post_trace, post_owner, post_anchor,
    stale_executor, stale_instruction, changed_image, retired_pc,
    post_guard, change_point, change_basis, change_ebp, live_x87, nested, resets,
    reject_point, reject_basis, reject_return, reject_ebp, throw_observer, active_mmx, count
};
struct Result {
    Abi abi;
    Word cursor, external;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> observed;
    std::vector<Word> events;
    std::string fault;
};

struct Fixture {
    SourceRuntimeMemory bank;
    Abi input{};
    Services services;
    Observer observe;
    Case test;
    Route route;
    unsigned execution_depth = 1;
    bool nested_caller_frame{}, trace{}, trace2{}, guarded{}, registered{}, current = true;
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;
    Word pc{}, other_pc{}, external{};
    const Serial *serial{};
    struct Receipt { bool anchored{}; } receipt;

    // This is the selected-observation World wrapper, narrowed to its
    // single live entry. Keep the original packet on throws as well.
    struct Required {
        Fixture *owner;
        unsigned generation{};
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                        Abi &packet, const Observer &observer) const {
            auto &f = *owner;
            require(&memory == &f.bank && call.target == 0x2e4690u && call.instruction == 0x323b69u &&
                    !call.tail, "Wrong World call");
            ++f.external;
            physics_step_detail::FpScope scope({0x27fu, 0x1f80u});
            ObservedWorldState child{memory, observer, f.services, SourcePhysicsContactImage::TitleUpdate15};
            child.load(packet);
            child.selected_observation_pcs = true;
            try { run_2e0ba0(child); }
            catch (...) { packet = child.save(); throw; }
            packet = child.save();
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            const auto *callback = fn.target<Required>();
            return callback && callback->owner == expected && !callback->generation;
        }
    };
    static bool valid_frame_transfer(const void *context, const motion::Owner &owner, const Services &services) noexcept {
        const auto &f = *static_cast<const Fixture *>(context);
        return f.current && owner.receipts == &f.receipt && &owner.serial == f.serial && &owner.bank == &f.bank &&
               &services == &f.services && &owner.cursor == &f.pc;
    }

    void guard(bool only_output) {
        source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t size) {
            events.insert(events.end(), {pc, at, Word(size)});
            if ((test == Case::reject_point && pc == 0x323b64u) || (test == Case::reject_basis && pc == 0x323b65u) ||
                (test == Case::reject_return && pc == 0x323b69u) || (test == Case::reject_ebp && pc == 0x2e4690u) ||
                (test == Case::reject_low && at == alternate + 0x70u) ||
                (test == Case::reject_high && at == alternate + 0x78u))
                throw std::runtime_error("Protected motion write");
            if (pc != 0x2e46d5u || at != alternate + 0x70u) return;
            if (test == Case::output_mutation) put(input.gp[4] - 24u, 0x91234567u);
            if (test == Case::output_fp || test == Case::throw_fp) {
                _mm_setcsr(_mm_getcsr() ^ 0x6021u);
                source_load_x87_exception_flags(0x15u);
                if (test == Case::throw_fp) throw std::runtime_error("Injected control fault");
            }
        }, only_output ? alternate : 0u);
        guarded = true;
    }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    Fixture(const Json &row, Case test, Route route) : test(test), route(route) {
        input.gp = row.at("gp");
        input.eflags = row.at("eflags");
        input.xmm = row.at("xmm");
        floating(input, row.at("before_fp"));
        for (const auto &region : row.at("banks")) {
            const Word address = region.at("address");
            auto bytes = decode(region.at("before"));
            if (address == stack && test == Case::misaligned) {
                const auto offset = input.gp[4] - stack;
                std::memmove(bytes.data() + offset + 1, bytes.data() + offset, 12);
                ++input.gp[4];
            }
            if (address == stack && test == Case::split_stack) {
                const Word cut = input.gp[4] - stack - 16u;
                bank.mount(address, std::span(bytes).first(cut), Access::ReadWrite, "child stack");
                bank.mount(address + cut, std::span(bytes).subspan(cut), Access::ReadWrite, "caller stack");
            } else bank.mount(address, bytes, Access::ReadWrite, "motion input");
        }
        if (test >= Case::changed_registers && test <= Case::throw_fp) {
            auto data = std::vector<std::byte>(0x100u, std::byte{0x35});
            Word left = 0x100u, right = 0x100u;
            if (test >= Case::missing_basis3 && test <= Case::missing_basis0) {
                left = 0xb0u - 16u * (Word(test) - Word(Case::missing_basis3));
                right = left + 16u;
            }
            if (test == Case::missing_output || test == Case::missing_high) {
                left = test == Case::missing_output ? 0x70u : 0x78u;
                right = 0x80u;
            }
            bank.mount(alternate, std::span(data).first(left), Access::ReadWrite, "other motion");
            if (right < data.size()) bank.mount(alternate + right, std::span(data).subspan(right),
                                               Access::ReadWrite, "later motion rows");
        }
        services.instruction = [this](Word address) {
            pc = address;
            if (trace || trace2) events.push_back(pc);
        };
        services.instruction_cursor = {&pc, &trace, &trace2, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this, Word(test == Case::replaced_owner)};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        if (test == Case::stale_policy) services.required_owner_policy.owner = &other_pc;
        if (test == Case::wrong_executor) services.required_owner_policy.executor = {};
        if (test == Case::traced) trace = true;
        if (test == Case::anchored) receipt.anchored = true;
        if (route == Route::original || test == Case::observed || test == Case::throw_observer)
            observe = [this](const Store &store) {
                stores.push_back(store);
                if (this->test == Case::throw_observer && pc == 0x323b69u)
                    throw std::runtime_error("Caller observer failure");
            };
        if (test == Case::guarded || (test >= Case::reject_point && test <= Case::reject_ebp)) guard(false);
        if ((test >= Case::output_guard && test <= Case::output_fp) ||
            (test >= Case::reject_low && test <= Case::throw_fp)) guard(true);
        if (test == Case::registered || (test >= Case::change_point && test <= Case::change_ebp)) {
            source_runtime_register_write_observer(bank, this, [this](Word at, std::size_t size) {
                events.insert(events.end(), {pc, at, Word(size)});
                if (pc == 0x323b69u && size == 4u && at == input.gp[4] - 20u) {
                    if (this->test == Case::change_point) put(at + 8, input.gp[1] + 0x80u);
                    if (this->test == Case::change_basis) put(at + 4, input.gp[1] + 0x20u);
                }
                if (this->test == Case::change_ebp && pc == 0x2e46d5u && size == 8u)
                    put(input.gp[4] - 24u, 0xdeadc0deu);
            });
            registered = true;
        }
    }
    ~Fixture() {
        if (guarded) source_runtime_unregister_write_guard(bank, this);
        if (registered) source_runtime_unregister_write_observer(bank, this);
    }

    void mutate(WorldState &s) {
        if (test >= Case::changed_registers && test <= Case::throw_fp) {
            s.gp[6] = alternate;
            s.gp[7] = alternate + 0x80u;
            if (test == Case::basis_alias) s.gp[7] = alternate + 0x70u;
            if (test == Case::point_alias) s.gp[7] = alternate + 0x20u;
            if (test == Case::output_alias) s.gp[7] = alternate + 0x50u;
            if (test == Case::stack_input) s.gp[7] = s.gp[4] - 16u;
            if (test == Case::stack_output) s.gp[6] = s.gp[4] - 0x80u;
            if (test == Case::missing_point) s.gp[6] = 0x72000000u;
        }
        if (test == Case::stale_world) current = false;
        if (test == Case::stale_cursor) services.instruction_cursor.position = &other_pc;
        if (test == Case::stale_sites) services.instruction_cursor.literal_service_sites = false;
        if (test == Case::stale_executor) services.instruction_cursor.executor = {};
        if (test == Case::stale_instruction) services.instruction = [this](Word address) { pc = address; };
        if (test == Case::changed_image) s.image = SourcePhysicsContactImage::MapPack11;
        if (test == Case::retired_pc) pc = 0x323b61u;
        if (test == Case::post_trace) trace2 = true;
        if (test == Case::post_owner) services.required_owner = Required{this, 1};
        if (test == Case::post_anchor) receipt.anchored = true;
        if (test == Case::post_guard) guard(false);
        if (test == Case::live_x87) s.fp.push(1.25L);
        if (test == Case::active_mmx) s.active_mmx.emplace();
        if (test == Case::nested) nested_caller_frame = true;
        if (test == Case::resets) vehicle_input_resets.push_back(1);
    }

    Result run(unsigned iterations = 1) {
        physics_step_detail::FpScope ambient(*input.floating_point);
        Serial counter(bank, Serial::Visibility::CallBoundary);
        serial = &counter;
        std::optional<Serial> watch;
        if (test == Case::watch_serial) watch.emplace(bank);
        const Services copy = services;
        motion::Owner owner{bank, counter, test == Case::wrong_receipt ? static_cast<const void *>(&bank) : &receipt,
            test == Case::wrong_cursor ? other_pc : pc, test == Case::wrong_stack ? input.gp[4] - 12u : stack,
            stack + 8192u, [](const void *context, Word, std::size_t) noexcept {
                return !static_cast<const Receipt *>(context)->anchored;
            }};
        // The production World seals this cursor on the retained executor.
        if (test != Case::unsealed) PhysicsLiveWorldTu15::seal(services);
        WorldState state{bank, observe, services, SourcePhysicsContactImage::TitleUpdate15};
        if (test != Case::clean && test != Case::presented)
            after_rotation = [this](WorldState &s) { mutate(s); };
        std::string fault;
        auto call = [&](const Lease *parent) {
            std::optional<motion::Scope<Fixture>> scope, nested;
            if (route == Route::direct && test != Case::no_scope)
                scope.emplace(owner, test == Case::wrong_owner ? copy : services, *this, parent);
            if (route == Route::direct && test == Case::nested_scope)
                nested.emplace(owner, services, *this);
            try {
                for (unsigned i = 0; i < iterations; ++i) {
                    state.load(input);
                    if (route == Route::original) original::run_323b20(state);
                    else prepared::run_323b20(state);
                }
            } catch (const std::exception &error) { fault = error.what(); }
        };
        if (test == Case::presented) {
            const auto lease = Lease::for_call_boundary(bank,
                std::array{SourceRuntimeNativeWriteRange{stack, 8192u}}, counter);
            // The reference dispatcher refuses every raw memory lease.
            require(bool(lease) || std::getenv("HALO2_REFERENCE_WRITE_DISPATCH"), "Missing parent lease");
            call(lease ? &lease : nullptr);
        } else call(nullptr);
        after_rotation = {};
        require(!motion::Provider::current, "Stale motion transfer");
        return {state.save(), pc, external, counter.load(), bank.checkpoint(), stores, events, fault};
    }
};
struct Summary {
    bool enabled{};
    unsigned comparisons{}, physical{}, ordered{}, direct{}, presented{}, faults{}, direct_faults{}, external{};
    void check_original(const Json &row, const Fixture &owner, const Result &actual) {
        Fixture unmodified(row, Case::clean, Route::original);
        const auto raw = unmodified.run();
        Abi expected = owner.input;
        expected.gp = row.at("final_gp");
        expected.xmm = row.at("final_xmm");
        expected.eflags = row.at("final_eflags");
        floating(expected, row.at("final_fp"));
        if (!same(expected, raw.abi) || !same(expected, actual.abi) || !raw.fault.empty()) {
            std::cerr << "Physical " << row.at("id") << " fault " << raw.fault << '\n';
            differences(expected, raw.abi);
            differences(expected, actual.abi);
            throw std::runtime_error("Xbox motion registers differ");
        }
        require(row.at("writes").size() == raw.observed.size() && raw.writes == actual.writes &&
                raw.writes == raw.observed.size(), "Motion store count mismatch");
        for (std::size_t n = 0; n < raw.observed.size(); ++n) {
            const auto &store = raw.observed[n];
            std::uint64_t value = 0;
            require(store.written.size() <= sizeof(value), "Unexpected write width");
            std::memcpy(&value, store.written.data(), store.written.size());
            require(row.at("writes")[n] == Json::array({store.instruction, store.address, store.written.size(), value}),
                    "Xbox ordered write mismatch");
        }
        for (const auto &region : row.at("banks")) {
            const Word at = region.at("address");
            const auto bytes = decode(region.at("after"));
            const auto source = unmodified.bank.view(at, bytes.size());
            const auto native = owner.bank.view(at, bytes.size());
            require(std::equal(source.begin(), source.end(), bytes.begin()) &&
                    std::equal(native.begin(), native.end(), bytes.begin()), "Xbox motion bank mismatch");
        }
        ++physical;
        ordered += raw.writes;
    }
    void compare(const Json &row, Case test) {
        Fixture checked(row, test, Route::ordinary), owner(row, test, Route::direct);
        const auto expected = checked.run(), actual = owner.run();
        if (!same(expected.abi, actual.abi) || expected.cursor != actual.cursor || expected.writes != actual.writes ||
            expected.memory != actual.memory || expected.observed != actual.observed || expected.events != actual.events ||
            expected.fault != actual.fault) {
            std::cerr << "Motion case " << row.at("id") << " variant " << unsigned(test)
                      << " banks " << (expected.memory == actual.memory)
                      << " writes " << expected.writes << '/' << actual.writes << " pc " << expected.cursor
                      << '/' << actual.cursor << " fault " << expected.fault << '/' << actual.fault << '\n';
            differences(expected.abi, actual.abi);
            throw std::runtime_error("Motion transfer differs from the checked World owner");
        }
        const bool admitted = enabled && test <= Case::throw_fp;
        const auto bypassed = expected.external - actual.external;
        if (bypassed != unsigned(admitted)) {
            std::cerr << "Motion case " << row.at("id") << " variant " << unsigned(test)
                      << " external " << expected.external << '/' << actual.external
                      << " fault " << actual.fault << '\n';
            throw std::runtime_error("Wrong motion transfer admission");
        }
        const bool fault = (test >= Case::missing_point && test <= Case::throw_fp) || test >= Case::reject_point;
        if (fault != !actual.fault.empty()) {
            std::cerr << "Wrong fault for variant " << unsigned(test) << ' ' << actual.fault << '\n';
            throw std::runtime_error("Wrong motion fault");
        }
        if (test == Case::clean) check_original(row, owner, actual);
        if (test == Case::output_mutation) require(actual.abi.gp[5] == 0x91234567u, "Lost callback EBP");
        if (test == Case::change_ebp) require(actual.abi.gp[5] == 0xdeadc0deu, "Lost observed EBP");
        ++comparisons;
        faults += fault;
        direct += bypassed;
        presented += test == Case::presented && bypassed;
        direct_faults += fault && bypassed;
        external += actual.external;
    }
};
} // namespace

int main(int argc, char **argv) try {
    require(argc == 3, "Supply motion cases and mode");
    std::ifstream stream(argv[1]);
    const auto cases = Json::parse(stream);
    const std::string mode = argv[2];
    if (mode == "bench") {
        Fixture sample(cases[0], Case::clean, Route::direct);
        constexpr unsigned iterations = 100000;
        const auto start = std::chrono::steady_clock::now();
        const auto result = sample.run(iterations);
        const auto elapsed = std::chrono::steady_clock::now() - start;
        require(result.fault.empty() && result.external == (motion::reference() ? iterations : 0u),
                "Timing route changed");
        std::cout << Json{{"ns", std::chrono::duration<double, std::nano>(elapsed).count() / iterations}} << '\n';
        return 0;
    }
    Summary totals{};
    totals.enabled = mode == "direct";
    for (const auto &row : cases) totals.compare(row, Case::clean);
    for (unsigned test = unsigned(Case::presented); test < unsigned(Case::count); ++test)
        totals.compare(cases[0], Case(test));
    std::cout << Json{{"comparisons", totals.comparisons}, {"physical", totals.physical}, {"ordered", totals.ordered},
                      {"faults", totals.faults}, {"direct_faults", totals.direct_faults},
                      {"direct", totals.direct}, {"presented", totals.presented}, {"external", totals.external}} << '\n';
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
