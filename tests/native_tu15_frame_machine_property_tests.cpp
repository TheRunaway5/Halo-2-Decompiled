// The parent repeats 10DE95 across the inheritance table. Here a callback
// begins at 10DE8D and returns before the parent advances ESI at 10DE97.
#include "native_tu15_motion_transfer_common.hpp"
#include "gameplay/objects/native_tu15_object_type_query_source_frame.hpp"
#include "gameplay/objects/native_tu15_map_world_property_caller_source_frame.hpp"
#include "physics/runtime/native_tu15_frame_machine_property_kernel.hpp"

namespace {
using namespace motion_transfer_test;
namespace machine = halo2::native_frame_machine_property;
namespace parent = halo2::native_object_type_query_detail;
using State = machine::State;
using Owner = machine::Owner;
constexpr Word top = stack + 0x880u;

std::string compiled_name(Word id) {
    struct Name { Word original, mcc; const char *text; };
    static constexpr Name joined[]{
#include "ui/mcc_frontend_string_ids.inc"
    };
    for (const auto &row : joined) if (row.mcc == id) return row.text;
    throw std::logic_error("Missing compiled name");
}

enum class Mode {
    clean, other_target, trace, trace2, stale, wrong_cursor, wrong_executor, wrong_owner, dirty, no_receipts,
    switched, nested, depth, limited, high, live_x87, unsealed, busy, every_store, split, watched,
    observe, mutate_object, mutate_name, guard, interrupt, reject_return, missing_object, read_only,
    pointer_alias, active_alias, overlapping_outputs, cursor_alias, read_only_output, count, compiled
};

struct Result {
    Abi abi{};
    Word cursor{}, calls{};
    std::uint64_t writes{};
    std::string fault;
    std::vector<Store> observed;
    std::vector<Word> events;
    SourceRuntimeMemory::Checkpoint memory;
};

struct Fixture {
    Mode mode;
    SourceRuntimeMemory bank;
    std::optional<SourceEffectCompiledSymbolsTu15> symbols;
    Services services;
    Observer observer;
    Abi input{};
    Result out;
    std::shared_ptr<std::array<Word,1024>> shared;
    Word local{}, alternate{};
    Word &pc;
    unsigned execution_depth = 1;
    bool nested_caller_frame{}, trace{}, second{}, guarded{};
    std::vector<Word> vehicle_input_resets;
    const Serial *serial{};

    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, Abi &,
                        const Observer &) const { throw std::logic_error("Unexpected child dispatcher"); }
        static bool matches(const Services::RequiredOwner &fn, const void *context) noexcept {
            const auto *p = fn.target<Required>();
            return p && p->self == context;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &svc) noexcept {
        const auto &w = *static_cast<const Fixture *>(ctx);
        return w.mode != Mode::stale && owner.receipts == ctx && &owner.bank == &w.bank &&
               &owner.cursor == &w.pc && &owner.serial == w.serial && &w.services == &svc &&
               svc.immutable_instruction_cursor.identifies(svc) && Required::matches(svc.required_owner, ctx);
    }
    static bool unwatched(const void *ctx, Word address, std::size_t bytes) noexcept {
        const auto &w = *static_cast<const Fixture *>(ctx);
        return w.mode != Mode::watched || top-4u < address || top-4u >= address+bytes;
    }
    void put(Word address, Word bits) { bank.write(address, std::as_bytes(std::span(&bits, 1))); }

    Fixture(const Json &row, Mode variant) : mode(variant),
        shared(mode == Mode::cursor_alias ? std::make_shared<std::array<Word,1024>>() : nullptr),
        pc(shared ? (*shared)[(top-36u-stack)/4u] : local) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x60200000u;
        floating(input, row.at("before_fp"));
        if (mode == Mode::live_x87) { input.x87_depth = 1; input.x87[0] = -2.5L; }
        if (mode == Mode::other_target) input.gp[1] = 0x10be20u;
        if (mode == Mode::pointer_alias) input.gp[3] = top-32u;
        if (mode == Mode::active_alias) input.gp[7] = top-4u;
        if (mode == Mode::overlapping_outputs) input.gp[7] = input.gp[3]+1u;
        for (const auto &region : row.at("banks")) {
            const Word base = region.at("address");
            auto data = decode(region.at("before"));
            if (mode == Mode::missing_object && base == 0x4ec000u) continue;
            if (mode == Mode::cursor_alias && base == stack) {
                std::memcpy(shared->data(), data.data(), data.size());
                bank.mount(stack, std::make_shared<SourceRuntimeMemoryBacking>(shared,
                           std::as_writable_bytes(std::span(*shared))), Access::ReadWrite, "cursor overlap");
                continue;
            }
            if (mode == Mode::read_only_output && base == 0x61000000u) {
                bank.mount(base, data, Access::ReadOnly, "read-only output");
                continue;
            }
            if (mode == Mode::split && base == stack) {
                constexpr auto offset = top - stack - 8u;
                bank.mount(base, std::span(data).first(offset), Access::ReadWrite, "lower");
                bank.mount(base+offset, std::span(data).subspan(offset), Access::ReadWrite, "upper");
                continue;
            }
            bank.mount(base, data, mode == Mode::read_only && base == stack ? Access::ReadOnly :
                       Access::ReadWrite, "property");
        }
        if (mode == Mode::compiled) {
            symbols.emplace(bank, true, compiled_name);
            require(source_object_function_compiled_symbol_tu15(bank, 0x1db800u, 0x0a000693u) == 0x0a00069fu,
                    "Machine property table not bound");
            Word key;
            bank.read(top+16u, std::as_writable_bytes(std::span(&key, 1)));
            put(top+16u, key + (0x0a00069fu - 0x0a000693u));
        }
        services.instruction = [this](Word site) { pc = site; };
        services.instruction_cursor = {&pc, &trace, &second, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::nested) nested_caller_frame = true;
        if (mode == Mode::depth) execution_depth = 2;
        if (mode == Mode::dirty) vehicle_input_resets.push_back(1);
        if (mode == Mode::observe || mode == Mode::mutate_name || mode == Mode::mutate_object ||
            mode == Mode::interrupt) {
            observer = [this](const Store &store) {
                out.observed.push_back(store);
                if (store.instruction == 0x10de95u) {
                    if (mode == Mode::mutate_name) put(top-12u, 0x0a000693u);
                    if (mode == Mode::mutate_object) put(top-16u, 0xabcd3000u);
                }
                if (mode == Mode::interrupt && store.instruction == 0x11e4afu) throw FormatError("Store stopped");
            };
        }
        if (mode == Mode::guard || mode == Mode::reject_return) {
            source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t bytes) {
                out.events.insert(out.events.end(), {pc, at, Word(bytes)});
                if (mode == Mode::reject_return && at == top-20u) throw FormatError("Guard stopped");
            });
            guarded = true;
        }
    }
    ~Fixture() {
        if (guarded) source_runtime_unregister_write_guard(bank, this);
    }
    Result run(bool candidate) {
        physics_step_detail::FpScope host(*input.floating_point);
        Serial version(bank, mode == Mode::every_store ? Serial::Visibility::EveryStore :
                                                       Serial::Visibility::CallBoundary);
        serial = &version;
        Owner owner{bank, version, mode == Mode::no_receipts ? nullptr : this, pc,
                    mode == Mode::limited ? top-16u : stack, mode == Mode::high ? top+16u : stack+4096u, unwatched};
        State state{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);
        {
            std::optional<Lease> block;
            if (mode == Mode::busy) block.emplace(bank, std::array{machine::Range{top-20u, 4u}});
            std::optional<machine::Scope<Fixture>> scope;
            if (candidate) scope.emplace(owner, services, *this);
            auto checked = [&](State &v, Word entry, Word site, bool tail) {
                require(site == 0x10de95u && entry == input.gp[1] && !tail, "Bad dispatch");
                ++out.calls;
                if (mode == Mode::other_target) {
                    v.gp[4] += 20;
                    v.gp[0] = 0xbaadb00fu;
                    return;
                }
                native_map_world_property_caller_detail::run_source_frame<true>(v, [](State &child) {
                    native_map_world_property_query_detail::run_source_frame<true>(child);
                });
            };
            auto continuation = [this](State &) {
                if (mode == Mode::trace) trace = true;
                if (mode == Mode::trace2) second = true;
                if (mode == Mode::wrong_owner) services.required_owner_policy.owner = &bank;
                if (mode == Mode::wrong_executor) services.instruction_cursor.executor = {};
                if (mode == Mode::wrong_cursor) pc = 0x10de91u;
                if (mode == Mode::switched) services.instruction_cursor.position = &alternate;
                return true;
            };
            parent::Noop before;
            parent::SourceFrame frame{state, checked, continuation, before, this};
            try { frame.invoke(); }
            catch (const std::exception &e) { out.fault = e.what(); }
        }
        require(!machine::Provider::current, "Leaked property scope");
        out.cursor = pc;
        out.abi = state.save();
        out.writes = version.load();
        out.memory = bank.checkpoint();
        return std::move(out);
    }
};

struct Checks {
    bool control;
    unsigned pairs{}, accepted{}, physical{}, stores{}, stopped{}, compiled{}, compiled_stores{};
    void verify(const Json &row, Fixture &f, const Result &got) {
        auto expected = f.input;
        expected.gp = row.at("final_gp");
        expected.eflags = row.at("final_eflags");
        expected.xmm = row.at("final_xmm");
        floating(expected, row.at("final_fp"));
        if (!same(expected, got.abi)) {
            differences(expected, got.abi);
            throw std::runtime_error("Physical machine call differs");
        }
        const auto observed = Fixture(row, Mode::observe).run(false);
        const auto &writes = row.at("writes");
        require(observed.observed.size() == writes.size() && got.writes == writes.size() &&
                got.cursor == 0x11e4e9u, "Missing machine stores or return");
        for (std::size_t i = 0; i < writes.size(); ++i) {
            const auto &w = observed.observed[i];
            const auto &x = writes[i];
            require(w.instruction == x[0] && w.address == x[1] && w.before == decode(x[2]) &&
                    w.written == decode(x[3]), "Physical store differs");
            const auto final = f.bank.view(w.address, w.written.size());
            require(std::equal(final.begin(),final.end(),w.written.begin()), "Direct store differs");
        }
        ++physical;
        stores += got.writes;
    }
    void compare(const Json &row, Mode mode) {
        const auto ref = Fixture(row, mode).run(false);
        Fixture f(row, mode);
        const auto got = f.run(true);
        const bool direct = !control && (mode == Mode::clean || mode == Mode::compiled);
        if (!same(ref.abi, got.abi) || ref.events != got.events || ref.observed != got.observed ||
            ref.memory != got.memory || ref.writes != got.writes || ref.fault != got.fault ||
            ref.cursor != got.cursor || ref.calls != got.calls + direct) {
            differences(ref.abi, got.abi);
            std::cerr << "calls " << ref.calls << '/' << got.calls << " cursor " << ref.cursor << '/'
                      << got.cursor << " stores " << ref.writes << '/' << got.writes
                      << " faults " << ref.fault << '/' << got.fault << '\n';
            throw std::runtime_error("Machine callback differs");
        }
        if (mode == Mode::compiled) {
            require(got.writes == row.at("writes").size() && got.fault.empty(), "Compiled property differs");
            ++compiled;
            compiled_stores += got.writes;
        }
        if (mode == Mode::clean) verify(row, f, got);
        if (mode == Mode::other_target) require(got.abi.gp[0] == 0xbaadb00fu, "Wrong dynamic target");
        if (mode == Mode::reject_return) require(!got.fault.empty() && got.writes == 4, "Wrong call prefix");
        if (mode == Mode::interrupt) require(!got.fault.empty() && got.writes == 6, "Wrong saved word prefix");
        if (mode == Mode::missing_object) require(!got.fault.empty() && got.writes == 5, "Wrong object prefix");
        if (mode == Mode::read_only) require(!got.fault.empty() && !got.writes, "Wrong read-only prefix");
        if (mode == Mode::read_only_output) require(!got.fault.empty() && got.writes == 9, "Bad output prefix");
        if (mode == Mode::guard) require(got.events.size() == got.writes * 3, "Guard did not see all writes");
        ++pairs;
        accepted += direct;
        stopped += !got.fault.empty();
    }
};
}

int main(int argc, char **argv) try {
    require(argc == 3, "Expected cases and mode");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    Checks checks{std::string_view(argv[2]) == "control"};
    for (const auto &row : rows) {
        if (checks.control && row.at("id") >= 8) break;
        if (!checks.control) checks.compare(row, Mode::compiled);
        for (unsigned n = 0; n < unsigned(Mode::count); ++n) {
            if (n && (checks.control || row.at("id") >= 10)) break;
            if (n >= unsigned(Mode::pointer_alias) && row.at("id") >= 3) break;
            try { checks.compare(row, Mode(n)); }
            catch (...) {
                std::cerr << "Case " << row.at("name") << " variant " << n << '\n';
                throw;
            }
        }
    }
    std::cout << Json{{"pairs",checks.pairs},{"physical",checks.physical},{"ordered",checks.stores},
                      {"compiled",checks.compiled},{"compiled_stores",checks.compiled_stores},
                      {"accepted",checks.accepted},{"stops",checks.stopped}}.dump() << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
