// The same sealed owner as the camera and attachment tests. The caller
// has committed its CALL and both FLDs before this comparison starts.
Json curve_remainder(Live &s, const Owner &owner, Serial &serial, bool periodic, bool controls) {
    using namespace native_frame_curve_remainder;
    const auto sample = periodic ? Sample::periodic : Sample::transition;
    pc = Word(sample);
    auto original = serial.load();
    const auto saved = s.save();
    const auto before = hex(*bank.try_read_view(base, 4096));
    const auto top = s.gp[4];
    Trace events{bank.try_write_extent(base, 4096).value().data()};
    events.narrow = true;
    unsigned refusals{};
    auto decline = [&](const char *reason, Word *at) {
        const auto input_state = s.save();
        const Word position = pc;
        const auto serial_before = serial.load();
        require(!reduce(s, sample, at), reason);
        require(serial.load() == serial_before && pc == position && same(s.save(), input_state), "partial curve return");
        ++refusals;
    };
    decline("unbound curve", &pc);
    {
        Scope<World> scope(owner, services, *this);
        if (controls) {
            if (reference()) {
                decline("disabled curve", &pc);
                return Json{{"refusals", refusals}};
            }
            Word copy = pc;
            decline("foreign cursor", &copy);
            trace = true; decline("first trace", &pc); trace = false;
            second = true; decline("second trace", &pc); second = false;
            valid = false; decline("retired World", &pc); valid = true;
            ++execution_depth; decline("nested", &pc); --execution_depth;
            nested_caller_frame = true; decline("caller frame", &pc); nested_caller_frame = false;
            observer = [](auto &&...) { throw std::runtime_error("unexpected callback"); };
            decline("observed curve", &pc); observer = {};
            pc ^= 1; decline("prior instruction", &pc); pc ^= 1;
            ++s.gp[4]; decline("unaligned", &pc); s.gp[4] = base; decline("short frame", &pc);
            s.gp[4] = top + 4; decline("wrong return", &pc); s.gp[4] = top;
            --s.fp.count; decline("short fp stack", &pc); ++s.fp.count;
            s.fp.st(0) = -1.L; decline("wrong divisor", &pc);
            for (auto v : {0x1p-150L, 0x1p128L, 1.L + 0x1p-26L, __builtin_infl(), __builtin_nanl("")}) {
                s.load(saved);
                s.fp.st(1) = v;
                decline("non-single numerator", &pc);
            }
            s.load(saved);
            for (Word addr : {0x46ecd0u, 0x48d4f4u, 0x48c8dau, 0x46ecbcu,
                              s.fp.st(1) == 0.L ? 0x48c8ecu : 0x48c8dcu}) {
                auto slot = bank.try_write_extent(addr, 4).value();
                std::array<std::byte, 4> saved_bytes;
                std::memcpy(saved_bytes.data(), slot.data(), 4);
                const Word bad = addr == 0x46ecd0u ? 0u : 5u;
                bank.write(addr, std::as_bytes(std::span(&bad, 1)));
                decline("invalid CRT field", &pc);
                bank.write(addr, saved_bytes);
            }
            {
                Scope<World> nested(owner, services, *this);
                decline("foreign lease", &pc);
            }
            require(before == hex(*bank.try_read_view(base, 4096)), "partial curve writes");
            original = serial.load();
        }
#ifdef HALO2_CAMERA_INPUT_TRACE
        recording = &events;
#endif
        const bool direct = reduce(s, sample, &pc);
#ifdef HALO2_CAMERA_INPUT_TRACE
        recording = nullptr;
#endif
        require(direct, "ordinary curve reduction refused");
    }
    return curve_result(s, events, serial.load() - original, refusals, true);
}

Json curve_result(const Live &s, const Trace &events, std::uint64_t count, unsigned refusals, bool fraction) {
    auto result = s.save();
    require(result.x87_depth == unsigned(fraction) && !result.active_mmx, "wrong x87 stack");
    Json stores = Json::array();
    for (unsigned i = 0; i < events.count; ++i) {
        const auto &w = events.events[i];
        stores.push_back({w.address, hex(std::as_bytes(std::span(&w.before, 1)).first(w.size)),
                          hex(std::as_bytes(std::span(&w.after, 1)).first(w.size))});
    }
    return {{"gp", result.gp}, {"xmm", result.xmm}, {"flags", result.eflags}, {"pc", pc},
            {"fp", {result.floating_point->x87_control_word, result.x87_status, result.floating_point->mxcsr}},
            {"fraction", fraction ? hex(std::as_bytes(std::span(&result.x87[0], 1)).first(10)) : ""},
            {"count", count}, {"stores", stores}, {"refusals", refusals},
            {"stack", hex(*bank.try_read_view(base, 4096))}};
}

// Run the same 20E88C admission used immediately after the wheel phase
// spill, with the canonical caller wrapped by an actual TU1.5 site map.
Json wheel_curve(const Owner &owner, Serial &serial, bool controls) {
    using namespace native_frame_curve_remainder;
    std::array sites{PhysicsInstructionRemapTu15::Binding{0x209f8c, 0x20e88c},
                     PhysicsInstructionRemapTu15::Binding{0x209f8d, 0x20e88d}};
    Services active = services;
    active.instruction = PhysicsInstructionRemapTu15{&services, sites};
    namespace steer = native_frame_steering_power;
    namespace contact = native_frame_vehicle_contact;
    steer::State parent{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    steer::State s{bank, observer, active, SourcePhysicsContactImage::TitleUpdate15};
    s.load(input);
    pc = 0x20e88c;
    const auto original = serial.load();
    const auto before = hex(*bank.try_read_view(base, 4096));
    Trace events{bank.try_write_extent(base, 4096).value().data()};
    events.narrow = true;
    unsigned refusals{};
    auto decline = [&](const char *why) {
        const auto old = s.save();
        const auto at = pc;
        require(!wheel(s, s.gp[2]), why);
        require(pc == at && serial.load() == original && same(old, s.save()), "partial wheel sample");
        ++refusals;
    };
    decline("unbound wheel");
    {
        Scope<World> scope(owner, services, *this);
        if (controls) {
            if (reference() || std::getenv("HALO2_REFERENCE_FRAME_WHEEL_CURVE") ||
                std::getenv("HALO2_REFERENCE_VEHICLE_EXPLICIT_CALLS") || std::getenv("HALO2_REFERENCE_PHANTOM_REMAP")) {
                decline("disabled wheel");
                return Json{{"refusals", refusals}};
            }
        }
        // Reproduce the controller -> wheel -> motion binding on the
        // actual child. The wheel stack has descended since its entry.
        const steer::Provider steering{this, [](const void *, steer::State &) { return true; }, nullptr, nullptr};
        const contact::Provider contact_owner{
            this, [](const void *, const steer::State &, Word child) { return child == 0xf35c0u; }, nullptr};
        struct Restore {
            const steer::Provider *controller;
            const contact::Provider *wheel;
            ~Restore() {
                steer::Provider::current = controller;
                contact::Provider::current = wheel;
            }
        } restore{steer::Provider::current, contact::Provider::current};
        steer::Provider::current = &steering;
        contact::Provider::current = &contact_owner;
        const Word top = s.gp[4];
        parent.gp[4] = top + 16;
        steer::Controller controller(parent);
        contact::Wheel wheel_owner(parent, 0xf35c0u);
        if (controls) decline("missing motion child");
        s.gp[4] = parent.gp[4];
        contact::Motion motion(s, 0xf35c0u);
        s.gp[4] = top;
        if (controls) {
            active.required_owner = [](auto &&...) { throw std::runtime_error("unexpected call"); };
            decline("different child callback");
            active.required_owner = services.required_owner;
            {
                contact::Motion other(s, 0xf35c0u);
                decline("recursive motion");
            }
            contact::Provider::current = nullptr;
            decline("detached controller");
            contact::Provider::current = &contact_owner;
            ++sites[1].value; decline("wrong table"); --sites[1].value;
            valid = false; decline("stale World"); valid = true;
            trace = true; decline("first trace"); trace = false;
            second = true; decline("second trace"); second = false;
            observer = [](auto &&...) { throw std::runtime_error("unexpected callback"); };
            decline("observed wheel"); observer = {};
            nested_caller_frame = true; decline("nested caller"); nested_caller_frame = false;
            ++execution_depth; decline("depth"); --execution_depth;
            --s.gp[0]; decline("wrong curve"); ++s.gp[0];
            ++pc; decline("wrong site"); --pc;
            s.gp[4] = base + 128; decline("short frame"); s.gp[4] = input.gp[4];
            for (Word word : {1u, 0x80000001u, 0x7c800000u, 0x7f800000u, 0x7fc00000u}) {
                s.gp[2] = word;
                decline("out of domain");
            }
            s.gp[2] = input.gp[2];
            {
                Scope<World> nested(owner, services, *this);
                decline("nested lease");
            }
            require(before == hex(*bank.try_read_view(base, 4096)), "partial wheel writes");
        }
#ifdef HALO2_CAMERA_INPUT_TRACE
        recording = &events;
#endif
        const bool direct = wheel(s, s.gp[2]);
#ifdef HALO2_CAMERA_INPUT_TRACE
        recording = nullptr;
#endif
        require(direct, "wheel refused original inputs");
    }
    return curve_result(s, events, serial.load() - original, refusals, false);
}
