// Exercise the production 118222 adapter. The child may be refused after
// the CALL has already published its return address.
#include "physics/runtime/native_tu15_frame_light_model_scope.hpp"
#include "rendering/renderer/native_tu15_object_lights.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace route = native_frame_light_model;
namespace lights = native_object_lights_detail;
using Owner = native_frame_tick::Owner;
using FrameState = route::State;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};
constexpr Word data = 0x60010000, object = data + 0x200, sp = stack + 0x800, view = sp + 16;
constexpr Word handle = 0x55440001, model = 0x40020002, render = 0xddee0003, resource = data + 0xd90;
constexpr Word rows = data + 0x100, tags = data + 0x800, definition = data + 0x900, descriptor = data + 0xa00;
enum class Mode {
    normal,
    parent,
    moved,
    missing,
    remap,
    stale,
    watched,
    guard,
    observe,
    switched,
    fault,
    replaced,
    trace,
    second_trace,
    unsealed,
    cursor,
    nested,
    reset,
    borrowed,
    no_controls,
    executor,
    other_image,
    mmx,
    fp,
    other_flags,
    wrong_bank,
    short_frame,
    owner_trace,
    total
};

struct Fixture {
    Mode mode;
    SourceRuntimeMemory bank, foreign;
    Observer observer;
    Services services;
    Word pc{}, other{}, calls{}, events{};
    bool trace{}, tracing{}, nested_caller_frame{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets;
    struct Required {
        Fixture *owner;
        void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, Abi &,
                        const Observer &) const {
            throw std::logic_error("unexpected child");
        }
        static bool matches(const Services::RequiredOwner &f, const void *context) noexcept {
            const auto *p = f.target<Required>();
            return p && p->owner == context;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const Owner &o, const Services &s) noexcept {
        const auto &self = *static_cast<const Fixture *>(ctx);
        return self.mode != Mode::stale && &self.services == &s && &o.bank == &self.bank &&
               &self.pc == &o.cursor && o.receipts == &self;
    }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    Word get(Word at) const { return route::load<Word>(bank.try_read_view(at, 4).value()); }
    explicit Fixture(Mode test) : mode(test) {
        std::array<std::byte, 4096> page{};
        for (Word at : {0x46a000u, 0x4ec000u, 0x4f0000u, stack, data})
            bank.mount(at, page, Access::ReadWrite, "object lighting");
        put(0x46a0d0, 0x3f800000);
        put(0x4ecbd0, data);
        put(data + 0x44, rows);
        put(rows + 20, object);
        put(object, 0x99990001);
        put(object + 0x14, ~0u);
        put(object + 0x70, 0x3f800000);
        put(object + 0x84, 0x3f800000);
        put(object + 0xb4, 0x60001);
        put(object + 0x116, 0x180);
        put(object + 0x11a, 0xff80);
        put(0x4f0414, tags);
        put(tags + 24, definition);
        put(definition + 0x38, model);
        put(tags + 40, descriptor);
        put(descriptor + 0x24, render);
        put(tags + 56, resource);
        if (mode == Mode::parent) {
            put(object + 0x14, 0x99990002);
            put(rows + 32, data + 0x500);
            put(data + 0x616, 0x140);
            put(data + 0x640, 0x3f800000);
        }
        if (mode == Mode::moved)
            put(rows + 20, object + 16);
        if (mode == Mode::missing)
            put(definition + 0x38, ~0u);
        if (mode == Mode::remap)
            put(tags + 56, resource + 0x100);
        services.instruction = [this](Word value) { pc = value; };
        trace = mode == Mode::trace;
        tracing = mode == Mode::second_trace;
        services.instruction_cursor = {&pc,
                                       &trace,
                                       &tracing,
                                       literal_sites,
                                       std::this_thread::get_id(),
                                       &services.instruction.target_type(),
                                       true,
                                       true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        if (mode != Mode::unsealed)
            PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::executor)
            services.required_owner_policy.executor = {};
        if (mode == Mode::nested)
            ++execution_depth;
        if (mode == Mode::borrowed)
            nested_caller_frame = true;
        if (mode == Mode::reset)
            vehicle_input_resets.push_back(handle);
        if (mode == Mode::observe)
            observer = [this](const Store &e) {
                require(e.instruction == 0x118222 && e.address == sp, "wrong CALL event");
                ++events;
            };
        if (mode == Mode::guard || mode == Mode::fault) {
            source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t n) {
                require(at == sp && n == 4 && pc == 0x118222, "guard order");
                ++events;
                if (mode == Mode::fault)
                    throw Mode::fault;
            });
        }
        if (mode == Mode::switched || mode == Mode::replaced)
            source_runtime_register_write_observer(bank, this, [this](Word at, std::size_t n) {
                require(at == sp && n == 4 && pc == 0x118222, "observer order");
                ++events;
                if (mode == Mode::switched)
                    tracing = true;
                else
                    services.required_owner = Required{nullptr};
            });
    }
    ~Fixture() {
        if (mode == Mode::guard || mode == Mode::fault)
            source_runtime_unregister_write_guard(bank, this);
        if (mode == Mode::switched || mode == Mode::replaced)
            source_runtime_unregister_write_observer(bank, this);
    }
    void run(bool reference) {
        physics_step_detail::FpScope environment(controls);
        Serial serial(bank, Serial::Visibility::CallBoundary);
        Owner permit{mode == Mode::wrong_bank ? foreign : bank,
                     serial,
                     this,
                     pc,
                     mode == Mode::short_frame ? sp - 59 : stack,
                     stack + 4096,
                     [](const void *p, Word at, std::size_t) noexcept {
                         return static_cast<const Fixture *>(p)->mode != Mode::watched || at != view;
                     }};
        FrameState state(bank, observer, services,
                         mode == Mode::other_image ? SourcePhysicsContactImage::MapPack11
                                                   : SourcePhysicsContactImage::TitleUpdate15);
        Abi input{};
        input.floating_point = controls;
        input.eflags = 0x202;
        input.gp = {handle, 3, data, 19, sp + 4, object, 0x7777, 44};
        if (mode == Mode::mmx)
            input.active_mmx.emplace();
        if (mode == Mode::fp) {
            input.x87_depth = 1;
            input.x87[0] = 3.L;
        }
        state.load(input);
        if (mode == Mode::other_flags)
            state.other_flags |= 1u;
        auto dispatch = [&](FrameState &s, Word target, Word caller) {
            ++calls;
            require(target == 0x212c70 && caller == 0x118222 && s.gp[4] == sp && s.gp[6] == view &&
                        get(sp) == 0x118227 && get(view) == 0 && get(sp - 12) == 0,
                    "incomplete fallback");
            s.gp[4] += 4;
            s.gp[0] = 0xaabbcc00;
            s.gp[5] = 0x9001;
        };
        auto unused = [](FrameState &) { throw std::logic_error("unexpected light child"); };
        using Empty = decltype(unused);
        native_object_tick_detail::Trace<FrameState> log;
        lights::Adapter<FrameState, decltype(dispatch), Empty, Empty, Empty> adapter(
            state, mode == Mode::cursor ? &other : &pc, mode == Mode::owner_trace ? &log : nullptr, dispatch,
            unused, unused, unused);
        adapter.load();
        adapter.depth = 0x60;
        lights::Kept kept{};
        adapter.refresh(kept);
        const auto before = serial.load();
        {
            route::Scope scope(permit, services, *this, controls);
            const auto *parent = route::Provider::current;
            {
                std::optional<route::Scope<Fixture>> nested;
                if (mode == Mode::no_controls)
                    nested.emplace(permit, services, *this, SourcePhysicsFactoryFloatingPoint{});
                try {
                    const Word result = adapter.model_state(handle, kept);
                    require(mode != Mode::fault && adapter.gp[4] == sp + 4 && get(sp) == 0x118227,
                            "stack mismatch");
                    if (!reference && (mode == Mode::normal || mode == Mode::parent || mode == Mode::remap)) {
                        Word selected = mode == Mode::remap ? resource + 0x100 : resource;
                        require(!calls && pc == 0x212d25 && kept.held == object &&
                                    result == ((selected & ~255u) | 1u) && adapter.gp[1] == model &&
                                    adapter.gp[2] == render,
                                "wrong result");
                        require(get(view) == handle && get(view + 4) == 0x60001 && get(view + 0x3c) == model &&
                                    get(view + 0x40) == render && get(view + 0x44) == descriptor &&
                                    get(view + 0x48) == selected && get(view + 0x4c) == object - 0x80 &&
                                    get(view + 0x50) == object + 0x180,
                                "wrong model");
                        require(serial.load() - before == (mode == Mode::parent ? 51 : 40),
                                "wrong store count");
                    } else {
                        require(calls == 1 && result == 0xaabbcc00 && kept.held == 0x9001 &&
                                    serial.load() - before == 1,
                                "did not resume exactly once");
                    }
                } catch (Mode m) {
                    require(m == Mode::fault && mode == m && get(sp) == 0 && !calls, "fault side effect");
                }
            }
            require(route::Provider::current == parent, "lost outer binding");
        }
        require(!route::Provider::current, "leaked binding");
        const bool intercepted = mode == Mode::guard || mode == Mode::fault || mode == Mode::observe ||
                                 mode == Mode::switched || mode == Mode::replaced;
        require(events == Word(intercepted), "wrong callback count");
    }
};
} // namespace

int main() {
    const bool reference = std::getenv("HALO2_REFERENCE_FRAME_LIGHT_MODEL") != nullptr;
    for (unsigned n = 0; n < unsigned(Mode::total); ++n) {
        try {
            Fixture{Mode(n)}.run(reference);
        } catch (const std::exception &e) {
            std::cerr << "lighting case " << n << " failed: " << e.what() << '\n';
            return 1;
        }
    }
    std::cout << unsigned(Mode::total) << " light model caller cases passed\n";
}
