// Shared live World fixture in native_tu15_frame_camera_inputs_physical.cpp.
template<class Dispatch>
void attachment_query(Live &s, bool presence, Dispatch &dispatch) {
    auto unexpected = [](auto &&...) { throw std::runtime_error("unexpected attachment call"); };
    attachment::Adapter<Live, Dispatch, decltype(unexpected), decltype(unexpected)>
        frame{s, &pc, nullptr, dispatch, unexpected, unexpected};
    frame.load();
    attachment::Kept kept{};
    frame.refresh(kept);
    if (presence) {
        const auto manager = frame.marker_source_addr(kept.slot_ptr);
        pc = 0x16b564;
        const bool active = frame.check_b87b0_ok(kept, manager);
        require(active == bool(s.gp[0] & 255u), "wrong presence result");
    } else {
        // Use the real preceding read. No test value is supplied to the child.
        const auto duration = frame.read(0x16b574, kept.unit_or_sub + 0x81, 1);
        require(!frame.sub_flag81_zero(duration), "missing duration");
        const auto value = frame.eval_weight_1e1620(kept, duration);
        require(value == hands::transition::bits0(s.xmm[0]), "wrong attachment fraction");
    }
    require(frame.gp == s.gp && kept.unit_or_sub == s.gp[3] && kept.slot_ptr == s.gp[6], "lost parent");
}

Json attachment_controls(Live &s, Owner &owner, bool presence) {
    const auto original = owner.serial.load();
    const auto before = s.save();
    const auto top = s.gp[4];
    unsigned refusals{};
    auto unexpected = [](auto &&...) { throw std::runtime_error("unexpected query fallback"); };
    using D = decltype(unexpected);
    attachment::Adapter<Live, D, D, D> frame{s, &pc, nullptr, unexpected, unexpected, unexpected};
    frame.load();
    const Word previous = presence ? 0x16b564 : 0x16b574;
    pc = previous;
    Word duration = 1;
    auto reject = [&](const char *why) {
        const auto incoming = frame.gp;
        const auto cursor = pc;
        const auto result = presence ? hands::evaluate(frame, hands::Manager{frame.gp[0]}) :
                                       hands::evaluate(frame, hands::Transition{frame.gp[0], duration});
        require(!result && frame.gp == incoming && pc == cursor && owner.serial.load() == original, why);
        ++refusals;
    };
    reject("outside attachment scope");
    {
        hands::Scope scope(owner, services, *this);
        if (hands::reference()) reject("reference control");
        else {
            {
                hands::Scope nested(owner, services, *this);
                reject("nested attachment scope");
            }
            ++execution_depth;
            reject("nested attachment child");
            --execution_depth;
            valid = false;
            reject("retired attachment owner");
            valid = true;
            trace = true;
            reject("active trace");
            trace = false;
            second = true;
            reject("secondary trace");
            second = false;
            s.fp.count = 1;
            reject("live x87");
            s.fp.count = 0;
            s.active_mmx.emplace();
            reject("live MMX");
            s.active_mmx.reset();
            s.other_flags |= 0x400;
            reject("backwards writes");
            s.other_flags &= ~0x400u;
            ++pc;
            reject("wrong preceding instruction");
            pc = previous;
            ++frame.gp[5];
            reject("moved base");
            --frame.gp[5];
            ++frame.gp[0];
            reject("different input");
            --frame.gp[0];
            frame.gp[0] = top - 4;
            frame.gp[presence ? 6 : 3] = frame.gp[0] - (presence ? 0x14 : 0x80);
            reject("CALL overwrites source");
            frame.gp = s.gp;
            if (!presence) {
                duration = 0;
                reject("unreached duration");
                duration = 256;
                reject("invalid duration");
                duration = 1;
            }
            source_runtime_register_write_guard(
                bank, this, [](Word, std::size_t) { throw std::runtime_error("guard"); });
            reject("write guard");
            source_runtime_unregister_write_guard(bank, this);
            source_runtime_register_write_observer(
                bank, &valid, [](Word, std::size_t) { throw std::runtime_error("observed"); });
            reject("write observer");
            source_runtime_unregister_write_observer(bank, &valid);
        }
    }
    require(!hands::Provider::current && same(before, s.save()), "stale attachment state");
    // A declined offer must reach the original caller once.
    Word calls{};
    auto fallback = [&](Live &child, Word target, Word site) {
        ++calls;
        require(site == (presence ? 0x16b567u : 0x16b587u) && target == (presence ? 0xb87b0u : 0x1e1620u) &&
                child.gp[4] == top - 4 && route::load<Word>(*bank.try_read_view(top - 4, 4)) == site + 5,
                "lost attachment CALL");
        child.gp[4] += 4;
        child.gp[5] = 0x2adf;
    };
    valid = false;
    hands::Scope scope(owner, services, *this);
    attachment_query(s, presence, fallback);
    require(calls == 1 && s.gp[5] == 0x2adf && owner.serial.load() == original + 1, "lost attachment fallback");
    return {{"refusals", refusals}};
}
