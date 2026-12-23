// Extra mode of native_tu15_object_scalar_transfer_tests.cpp. Both
// calls enter the real parameter or source dispatch branch.
void audio_child(SourcePhysicsContactMemory &memory, const Services &services, Abi &abi,
                 const transfer::Prepared &input) {
    transfer::deliver_audio_authored<WorldState>(memory, services, abi, input,
        native_object_function_scalar_owner_detail::Children{
            run_10fb70, run_10de40, run_bc8f0, bound::run_bcb70});
}

struct AudioAction {
    Word stop{}, before{};
    bool remount{}, overwrite{}, unsealed{};
};
thread_local AudioAction audio_action;

void after_audio_type(WorldState &s) {
    // Only the first type query belongs to this BCB70. A matching row
    // can call the same query again for its own inputs.
    after_type = nullptr;
    auto &fixture = *s.services.required_owner.target<Fixture::Required>()->self;
    if (audio_action.remount) fixture.bank.restore(fixture.bank.checkpoint());
    if (audio_action.overwrite) {
        fixture.put(s.gp[4] + 24, 0x61320000u);
        fixture.put(s.gp[4] + 28, 0x11223344u);
    }
    if (audio_action.stop) {
        source_runtime_register_write_guard(fixture.bank, &fixture, [&fixture](Word at, std::size_t bytes) {
            fixture.events.insert(fixture.events.end(), {fixture.pc, at, Word(bytes)});
            if (fixture.pc == audio_action.stop) throw std::runtime_error("post-query stop");
        });
        fixture.guarded = true;
    }
}

struct AudioTotals {
    unsigned comparisons{}, physical{}, ordered{}, direct{}, interrupted{}, changed{}, prefixes{}, stops{};
    const transfer::AudioCounts *stats;

    void compare(const Json &row, Test test, bool grant, bool original = false, AudioAction action = {}) {
        const auto run = [&](Route route) {
            audio_action = action;
            after_type = action.stop || action.remount || action.overwrite ? after_audio_type : nullptr;
            Fixture fixture(row, test, route);
            if (!action.unsealed) PhysicsLiveWorldTu15::seal(fixture.services);
            if (action.before) {
                source_runtime_register_write_guard(fixture.bank, &fixture, [&fixture](Word at, std::size_t bytes) {
                    fixture.events.insert(fixture.events.end(), {fixture.pc, at, Word(bytes)});
                    if (fixture.events.size() == 3u * audio_action.before)
                        throw std::runtime_error("guarded store");
                });
                fixture.guarded = true;
            }
            const auto result = fixture.run(1, nullptr, audio_child);
            require(!after_type, "Missing requested type service");
            return result;
        };
        const auto checked = run(Route::ordinary);
        const auto before = stats->direct;
        const auto candidate = run(Route::transfer);
        const auto selected = stats->direct - before;
        if (!same(checked.abi, candidate.abi) || checked.cursor != candidate.cursor ||
            checked.memory != candidate.memory || checked.writes != candidate.writes ||
            checked.events != candidate.events || checked.observed != candidate.observed ||
            checked.activity != candidate.activity || checked.fault != candidate.fault ||
            checked.external != candidate.external + unsigned(grant) || selected != unsigned(grant)) {
            std::cerr << "audio scalar " << row.at("name") << " test " << unsigned(test)
                      << " grant " << grant << '/' << selected << " calls " << checked.external << '/'
                      << candidate.external << " stopped " << checked.fault << '/' << candidate.fault
                      << " sp " << std::hex << checked.abi.gp[4] << '/' << candidate.abi.gp[4]
                      << " pc " << checked.cursor << '/' << candidate.cursor << " writes " << std::dec
                      << checked.writes << '/' << candidate.writes << " activity " << checked.activity
                      << '/' << candidate.activity << " memory " << (checked.memory == candidate.memory)
                      << " abi " << same(checked.abi, candidate.abi) << '\n';
            throw std::runtime_error("Checked audio dispatch differs");
        }
        if (original) {
            const auto retained = run(Route::original);
            require(candidate.fault.empty() && retained.fault.empty() &&
                    same(candidate.abi, retained.abi) && candidate.memory == retained.memory,
                    "Different retained audio route");
            auto expected = retained.abi;
            expected.gp = row.at("final_gp");
            expected.xmm = row.at("final_xmm");
            expected.eflags = row.at("final_eflags");
            floating(expected, row.at("final_fp"));
            if (!same(candidate.abi, expected)) {
                std::cerr << "physical " << row.at("name") << " eflags " << candidate.abi.eflags
                          << '/' << expected.eflags << " status " << candidate.abi.x87_status << '/'
                          << expected.x87_status << " GP " << (candidate.abi.gp == expected.gp)
                          << " XMM " << (candidate.abi.xmm == expected.xmm) << '\n';
                throw std::runtime_error("Original i386 audio result differs");
            }
            SourceRuntimeMemory memory;
            memory.restore(candidate.memory);
            for (const auto &bank : row.at("banks")) {
                const auto bytes = decode(bank.at("after"));
                require(std::ranges::equal(bytes, memory.view(bank.at("address"), bytes.size())),
                        "Original audio memory differs");
            }
            Fixture logged(row, Test::observer, Route::transfer);
            PhysicsLiveWorldTu15::seal(logged.services);
            const auto traced = logged.run(1, nullptr, audio_child);
            std::vector<Store> stores;
            for (const auto &event : row.at("writes")) {
                stores.push_back({event.at("instruction"), event.at("address"),
                                  decode(event.at("before")), decode(event.at("written"))});
            }
            require(traced.fault.empty() && stores.size() == candidate.writes && stores == traced.observed,
                    "Original audio store order differs");
            ++physical;
            ordered += stores.size();
        }
        if (action.before) {
            require(candidate.fault == "guarded store" && candidate.writes + 1 == action.before,
                    "Stopped audio store prefix differs");
            ++prefixes;
        }
        if (action.stop) {
            require(candidate.fault == "post-query stop" && candidate.cursor == action.stop,
                    "Stopped audio child differs");
            ++interrupted;
        }
        if (action.overwrite && action.stop == 0xbcc64u) {
            // Only the first row names the replacement key. BCC5F
            // must also see the new object before pushing its argument.
            require(candidate.abi.gp[0] == 0x61320000u && !candidate.abi.gp[3],
                    "Missing post-child function or object input");
            ++changed;
        }
        ++comparisons;
        direct += selected;
        stops += !candidate.fault.empty();
    }
};

int check_audio(const Json &rows, bool enabled) {
    AudioTotals totals{};
    totals.stats = transfer::audio_metrics();
    require(totals.stats, "Missing frame audio scalar statistics");
    for (const auto &row : rows) {
        totals.compare(row, Test::clean, enabled && row.at("direct").get<bool>(), true);
        if (row.at("id").get<unsigned>() % 152u != 4) continue;
        for (auto test : {Test::observer, Test::trace, Test::wrong_cursor, Test::wrong_services,
                          Test::wrong_receipts, Test::wrong_stack, Test::absent_credential, Test::stale_policy,
                          Test::replaced_owner, Test::wrong_executor, Test::wrong_unit, Test::anchored,
                          Test::additional_serial, Test::register_observer, Test::guard, Test::reject_initial,
                          Test::missing_header, Test::missing_body, Test::split_flags, Test::alias_stack,
                          Test::stack_reservation})
            totals.compare(row, test, false);
        totals.compare(row, Test::clean, false, false, {.unsealed = true});
        totals.compare(row, Test::clean, enabled, false, {.remount = true});
        totals.compare(row, Test::clean, enabled, false, {.remount = true, .overwrite = true});
        for (Word pc : {0xbcc43u, 0xbcc63u, 0xbcc64u, 0xbcc67u, 0xbc8f6u, 0xbcc6cu})
            totals.compare(row, Test::clean, enabled, false, {.stop = pc, .remount = true, .overwrite = true});
        for (Word i = 1; i <= row.at("writes").size(); ++i)
            totals.compare(row, Test::clean, false, false, {.before = i});
    }
    const auto &m = *totals.stats;
    require(m.direct == totals.direct && m.calls == m.direct + m.declined &&
            m.direct == m.sources + m.parameters && m.direct == m.returns + m.faults &&
            m.inputs == 3*m.direct && m.stores == 11*m.direct && m.sources == m.parameters &&
            m.faults == (enabled ? totals.interrupted : 0), "Audio continuation accounting differs");
    std::cout << Json{{"comparisons", totals.comparisons}, {"physical", totals.physical},
                      {"ordered", totals.ordered}, {"stops", totals.stops}, {"changed", totals.changed},
                      {"interrupted", totals.interrupted}, {"prefixes", totals.prefixes}, {"calls", m.calls},
                      {"direct", m.direct}, {"sources", m.sources}, {"parameters", m.parameters},
                      {"declined", m.declined}, {"returns", m.returns}, {"faults", m.faults},
                      {"inputs", m.inputs}, {"stores", m.stores}} << '\n';
    return 0;
}
