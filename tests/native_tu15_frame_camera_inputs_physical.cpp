// Driven by validate_native_frame_camera_inputs_tu15.py. The host receives
// inputs only. Expected registers and stores come from the original image.
#include "physics/runtime/native_tu15_frame_camera_inputs_kernel.hpp"
#include "physics/runtime/native_tu15_frame_attachment_inputs_kernel.hpp"
#include "physics/runtime/native_tu15_frame_curve_remainder_kernel.hpp"
#include "gameplay/objects/native_tu15_sandbox_object_attachment.hpp"
#include "physics/runtime/native_tu15_frame_gather_kernel.hpp"
#include "gameplay/objects/native_tu15_first_person_model_preparation.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace camera = native_first_person_model_preparation;
namespace hands = native_frame_attachment_inputs;
namespace attachment = native_sandbox_object_attachment_detail;
namespace route = native_frame_camera_inputs;
using Owner = native_frame_tick::Owner;
using Live = route::State;
using Operation = route::Operation;
constexpr Word base = 0x600fe000;
struct Write {
    Word address, size;
    std::uint64_t before, after;
};
struct Trace {
    const std::byte *start;
    std::array<Write, 46> events{};
    unsigned count{};
    bool narrow{};
};
#ifdef HALO2_CAMERA_INPUT_TRACE
thread_local Trace *recording{};
#endif
class World {
    struct Required {
        World *self;
        void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, Abi &,
                        const Observer &) const {
            throw std::runtime_error("unexpected external child");
        }
        static bool matches(const Services::RequiredOwner &r, const void *context) noexcept {
            const auto *target = r.target<Required>();
            return target && target->self == context;
        }
    };
    Services services;
    SourceRuntimeMemory bank;
    Observer observer;
    Abi input{};
    Word pc{};
    bool trace{}, second{}, valid = true, watch{};

  public:
    Word execution_depth = 1;
    bool nested_caller_frame{};
    std::vector<Word> vehicle_input_resets;
    static bool valid_frame_transfer(const void *context, const Owner &owner, const Services &active) noexcept {
        const World &self = *static_cast<const World *>(context);
        return self.valid && owner.receipts == context && &owner.bank == &self.bank &&
               &owner.cursor == &self.pc && &self.services == &active;
    }
    explicit World(const Json &row) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        floating(input, row.at("before_fp"));
        if (row.contains("live_x87")) {
            for (const auto &value : row.at("live_x87")) {
                const auto bytes = decode(value);
                require(bytes.size() == 10 && input.x87_depth < 8, "invalid x87 fixture");
                std::memcpy(&input.x87[input.x87_depth++], bytes.data(), bytes.size());
            }
        }
        for (const auto &b : row.at("banks"))
            bank.mount(b.at("address"), decode(b.at("before")), Access::ReadWrite, "camera fixture");
        services.instruction = [this](Word site) { pc = site; };
        services.instruction_cursor = {&pc,
                                       &trace,
                                       &second,
                                       literal_sites,
                                       std::this_thread::get_id(),
                                       &services.instruction.target_type(),
                                       true,
                                       true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        PhysicsLiveWorldTu15::seal(services);
    }
    static std::string hex(std::span<const std::byte> bytes) {
        constexpr char alphabet[] = "0123456789abcdef";
        std::string result;
        for (std::byte b : bytes) {
            result += alphabet[unsigned(b) >> 4];
            result += alphabet[unsigned(b) & 15];
        }
        return result;
    }

#include "native_tu15_frame_attachment_inputs.inc"
#include "native_tu15_frame_curve_remainder.inc"

    Json run(const std::string &mode, bool controls) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Live s{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        s.load(input);
        Serial serial(bank, Serial::Visibility::CallBoundary);
        Owner owner{
            bank, serial, this, pc, base, base + 4096, [](const void *context, Word at, std::size_t) noexcept {
                const auto &self = *static_cast<const World *>(context);
                return !self.watch || at < self.input.gp[4];
            }};
        if (mode == "wheel") return wheel_curve(owner, serial, controls);
        if (mode == "periodic" || mode == "transition")
            return curve_remainder(s, owner, serial, mode == "periodic", controls);
        const auto top = input.gp[4];
        const auto original = serial.load();
        Trace trace_log{bank.try_write_extent(base, 4096).value().data()};
        const bool basis = mode == "basis";
        const bool query = mode == "presence" || mode == "weight";
        if (controls && query) return attachment_controls(s, owner, mode == "presence");
        if (controls) {
            const route::Request request{basis ? Operation::basis : Operation::inverse,
                                         basis ? s.gp[6] : s.gp[1], basis ? s.gp[2] : s.gp[0]};
            const auto before = s.save();
            unsigned refusals{};
            auto reject = [&](const char *reason, Word *cursor) {
                require(!route::prepare(s, cursor, request), reason);
                require(pc == 0 && serial.load() == original, "partial camera stores on refusal");
                ++refusals;
            };
            reject("outside scope", &pc);
            {
                route::Scope scope(owner, services, *this);
                if (route::reference())
                    reject("reference control", &pc);
                else {
                    {
                        route::Scope nested(owner, services, *this);
                        reject("nested camera", &pc);
                    }
                    trace = true;
                    reject("active trace", &pc);
                    trace = false;
                    second = true;
                    reject("secondary trace", &pc);
                    second = false;
                    ++execution_depth;
                    reject("nested World", &pc);
                    --execution_depth;
                    valid = false;
                    reject("retired owner", &pc);
                    valid = true;
                    watch = true;
                    reject("watched output", &pc);
                    watch = false;
                    Word other{};
                    reject("other PC", &other);
                    s.gp[5] += 4;
                    reject("moved frame", &pc);
                    s.gp[5] -= 4;
                    s.gp[4] += 2;
                    reject("unaligned frame", &pc);
                    s.gp[4] -= 2;
                    if (!basis) {
                        const Word eye = s.gp[3], matrix = s.gp[1];
                        s.gp[3] = top + 12 - 0x2098;
                        s.gp[1] = top + 12;
                        require(!route::prepare(s, &pc, {Operation::inverse, top + 12, top + 12}),
                                "in-place alias");
                        ++refusals;
                        s.gp[3] = eye;
                        s.gp[1] = matrix;
                    }
                    s.gp[1] += 4;
                    reject("changed argument", &pc);
                    s.gp[1] -= 4;
                    s.other_flags |= 0x400;
                    reject("backward stores", &pc);
                    s.other_flags &= ~0x400u;
                    s.fp.count = 1;
                    reject("live x87", &pc);
                    s.fp.count = 0;
                    const auto csr = _mm_getcsr();
                    _mm_setcsr(csr & ~0x800);
                    reject("unmasked SIMD exception", &pc);
                    _mm_setcsr(csr);
                    s.active_mmx.emplace();
                    reject("live MMX", &pc);
                    s.active_mmx.reset();
                    const auto executor = services.instruction_cursor.executor;
                    services.instruction_cursor.executor = {};
                    reject("another executor", &pc);
                    services.instruction_cursor.executor = executor;
                    services.required_owner = Required{nullptr};
                    reject("rebound child", &pc);
                    services.required_owner = Required{this};
                    source_runtime_register_write_guard(
                        bank, this, [](Word, std::size_t) { throw std::runtime_error("guard"); });
                    reject("write guard", &pc);
                    source_runtime_unregister_write_guard(bank, this);
                    source_runtime_register_write_observer(
                        bank, &valid, [](Word, std::size_t) { throw std::runtime_error("observed"); });
                    reject("write observer", &pc);
                    source_runtime_unregister_write_observer(bank, &valid);
                }
            }
            require(!route::Provider::current && same(before, s.save()), "stale camera state");
            // Exercise the old CALL boundary after a refusal. Its continuation
            // must see exactly one return word and the child's new state.
            watch = true;
            Word calls = 0;
            auto fallback = [&](Live &child, Word target, Word site) {
                ++calls;
                require(site == (basis ? 0x168f27u : 0x168f3du) && target == (basis ? 0x144bf0u : 0x144090u) &&
                            child.gp[4] == top - 4 &&
                            route::load<Word>(*bank.try_read_view(top - 4, 4)) == site + 5,
                        "lost CALL");
                child.gp[4] += 4;
                child.gp[5] = 0xadaf;
            };
            route::Scope scope(owner, services, *this);
            camera::Frame<Live, decltype(fallback), false> frame{s, &pc, nullptr, fallback};
            if (basis)
                frame.camera_child<Operation::basis>();
            else
                frame.camera_child<Operation::inverse>();
            require(calls == 1 && s.gp[5] == 0xadaf && s.gp[4] == top && serial.load() == original + 1,
                    "lost fallback");
            return {{"refusals", refusals}};
        }

        auto unexpected = [](Live &, Word, Word) { throw std::runtime_error("declined direct camera"); };
        camera::Frame<Live, decltype(unexpected), false> frame{s, &pc, nullptr, unexpected};
        {
            native_frame_gather::Scope gather(owner, services);
            route::Scope scope(owner, services, *this);
#ifdef HALO2_CAMERA_INPUT_TRACE
            recording = &trace_log;
#endif
            if (query) {
                hands::Scope input_scope(owner, services, *this);
                attachment_query(s, mode == "presence", unexpected);
            } else if (basis)
                frame.camera_child<Operation::basis>();
            else if (mode == "inverse")
                frame.camera_child<Operation::inverse>();
            else
                frame.build_camera();
#ifdef HALO2_CAMERA_INPUT_TRACE
            recording = nullptr;
#endif
        }
        const auto out = s.save();
        Json stores = Json::array();
        for (unsigned i = 0; i < trace_log.count; ++i) {
            const auto &w = trace_log.events[i];
            stores.push_back({w.address, hex(std::as_bytes(std::span(&w.before, 1)).first(w.size)),
                              hex(std::as_bytes(std::span(&w.after, 1)).first(w.size))});
        }
        require(!out.x87_depth && !out.active_mmx, "changed FP depth");
        return {{"gp", out.gp},
                {"xmm", out.xmm},
                {"flags", out.eflags},
                {"pc", pc},
                {"fp", {out.floating_point->x87_control_word, out.x87_status, out.floating_point->mxcsr}},
                {"count", serial.load() - original},
                {"stores", stores},
                {"stack", hex(*bank.try_read_view(base, 4096))}};
    }
};
} // namespace

#ifdef HALO2_CAMERA_INPUT_TRACE
extern "C" void *__real_memmove(void *, const void *, std::size_t) noexcept;
extern "C" void *__wrap_memmove(void *dest, const void *src, std::size_t size) noexcept {
    Write *event{};
    if (recording) {
        const auto off =
            reinterpret_cast<std::uintptr_t>(dest) - reinterpret_cast<std::uintptr_t>(recording->start);
        if (off < 4096) {
            const bool small = recording->narrow && (size == 1 || size == 2);
            if ((!small && size != 4 && size != 8) || off + size > 4096 || recording->count >= recording->events.size())
                std::terminate();
            event = &recording->events[recording->count++];
            event->address = base + Word(off);
            event->size = Word(size);
            std::memcpy(&event->before, dest, size);
        }
    }
    auto *value = __real_memmove(dest, src, size);
    if (event)
        std::memcpy(&event->after, dest, size);
    return value;
}
#endif
int main(int argc, char **) try {
    std::string line;
    while (std::getline(std::cin, line)) {
        const auto row = Json::parse(line);
        World world(row);
        std::cout << world.run(row.at("mode"), argc > 1).dump() << '\n';
    }
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
