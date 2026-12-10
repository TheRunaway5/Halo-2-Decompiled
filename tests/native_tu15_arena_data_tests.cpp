#include "halo2/native_tu15_arena_bootstrap.hpp"
#include "halo2/native_tu15_arena_data.hpp"
#include "halo2/native_campaign_checkpoint_write_progress_tu15.hpp"
#include "halo2/native_threads.hpp"
#include "halo2/source_runtime_image.hpp"
#include <openssl/evp.h>
#include <condition_variable>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#if defined(__linux__)
#include <csignal>
#include <sys/resource.h>
#endif
#if defined(__linux__) || defined(__APPLE__)
#include <unistd.h>
#endif

namespace {
using namespace halo2;
using Json=nlohmann::json;
void check(bool ok,const std::string& message){if(!ok)throw std::runtime_error(message);}
std::uint64_t integer(std::span<const std::byte> bytes) {
    std::uint64_t result=0;for(unsigned i=0;i<bytes.size();++i)result|=std::uint64_t(std::to_integer<unsigned>(bytes[i]))<<(8*i);return result;
}
std::uint32_t word(const SourceRuntimeMemory& memory,std::uint32_t p){return integer(memory.view(p,4));}
void put(SourcePhysicsContactMemory& memory,std::uint32_t p,std::uint32_t value) {
    std::array<std::byte,4> bytes{};for(unsigned i=0;i<4;++i)bytes[i]=std::byte(value>>(8*i));memory.write(p,bytes);
}
std::string digest(std::span<const std::byte> bytes) {
    std::array<unsigned char,EVP_MAX_MD_SIZE> out{};unsigned count=0;
    check(EVP_Digest(bytes.data(),bytes.size(),out.data(),&count,EVP_sha256(),nullptr)==1,"SHA256 unavailable");
    std::ostringstream result;for(unsigned i=0;i<count;++i)result<<std::hex<<std::setfill('0')<<std::setw(2)<<unsigned(out[i]);return result.str();
}
std::string file_digest(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary);check(bool(in),"Missing reference file");
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    check(context && EVP_DigestInit_ex(context.get(),EVP_sha256(),nullptr)==1,"SHA256 context unavailable");
    std::array<char,65536> buffer{};
    while(in.read(buffer.data(),buffer.size()) || in.gcount())check(EVP_DigestUpdate(context.get(),buffer.data(),in.gcount())==1,"SHA256 update unavailable");
    check(in.eof(),"Reference read failed");std::array<unsigned char,EVP_MAX_MD_SIZE> out{};unsigned count=0;
    check(EVP_DigestFinal_ex(context.get(),out.data(),&count)==1,"SHA256 finish unavailable");
    std::ostringstream result;for(unsigned i=0;i<count;++i)result<<std::hex<<std::setfill('0')<<std::setw(2)<<unsigned(out[i]);return result.str();
}
struct Directory {
    std::filesystem::path path;
    Directory(){
#if defined(__linux__) || defined(__APPLE__)
        const auto* scratch=std::getenv("HALO2_TEST_SCRATCH");check(scratch&&*scratch,"Arena test needs owned scratch");std::string name=(std::filesystem::path(scratch)/"native-arena-XXXXXX").string();check(::mkdtemp(name.data()),"Cannot create private native arena test directory");path=name;
#else
        throw std::runtime_error("Native arena test file owner unavailable");
#endif
    }
    ~Directory(){std::error_code ignored;std::filesystem::remove_all(path,ignored);}
};
// A scheduler input for comparison with the cooperative original-CPU oracle.
// It never supplies job return values, completion bytes or queue contents.
struct Schedule {
    std::mutex mutex;std::condition_variable_any changed;unsigned idle=0,epoch=0;
    SourcePhysicsGameArenaSchedule services(){return {
        [this](auto token,std::stop_token stop){
            if(token!=0xf3000003u)return;
            std::unique_lock lock(mutex);++idle;changed.notify_all();const auto seen=epoch;
            if(!changed.wait(lock,stop,[&]{return epoch>seen;}))throw NativeWorkerStopped();
        },
        [this]{
            std::unique_lock lock(mutex);
            check(changed.wait_for(lock,std::chrono::seconds(5),[&]{return idle>0;}),"Source worker did not reach its first idle wait");
            const auto target=idle+1;++epoch;changed.notify_all();
            check(changed.wait_for(lock,std::chrono::seconds(5),[&]{return idle>=target;}),"Source worker did not retire its actual file job");
        }};}
};
struct Step{std::uint32_t entry,argument;bool has_argument;std::size_t stores;};
constexpr std::array steps{
    Step{0x12cb70,0,false,18},Step{0x1221b0,0,false,2728},Step{0x125280,0,false,1049638},Step{0x125280,0,false,1049638},
    Step{0x125e50,0,true,1049640},Step{0x125e50,1,true,1049642},Step{0x125e50,3,true,1049644},
    Step{0x125e50,4,true,1049646},Step{0x125e50,5,true,1049648},Step{0x125e50,16,true,1049650},
    Step{0x125e50,257,true,1049652},Step{0x125e50,1024,true,1049654},Step{0x125e50,5120,true,1049656}};

std::vector<std::byte> file_slice(const std::filesystem::path &path, std::streamoff offset, std::size_t count) {
    std::ifstream input(path, std::ios::binary);
    input.seekg(offset);
    std::vector<std::byte> data(count);
    check(bool(input.read(reinterpret_cast<char *>(data.data()), std::streamsize(count))), "Native checkpoint file slice unavailable");
    return data;
}

#if defined(__linux__)
struct ScopedFileSizeLimit {
    struct rlimit previous{};
    struct sigaction previous_signal{};
    ScopedFileSizeLimit() {
        check(::getrlimit(RLIMIT_FSIZE, &previous) == 0 && previous.rlim_max >= 1u,
            "Cannot read the native checkpoint test file-size limit");
        struct sigaction ignore{};
        ignore.sa_handler = SIG_IGN;
        ::sigemptyset(&ignore.sa_mask);
        check(::sigaction(SIGXFSZ, &ignore, &previous_signal) == 0, "Cannot scope the native file-size signal");
        const struct rlimit limited{1u, previous.rlim_max};
        if (::setrlimit(RLIMIT_FSIZE, &limited) != 0) {
            ::sigaction(SIGXFSZ, &previous_signal, nullptr);
            throw std::runtime_error("Cannot limit the checkpoint test file extent");
        }
    }
    ~ScopedFileSizeLimit() {
        ::setrlimit(RLIMIT_FSIZE, &previous);
        ::sigaction(SIGXFSZ, &previous_signal, nullptr);
    }
};
#endif

void verify_checkpoint_file_write(SourcePhysicsGameArenaNative &arena, SourceRuntimeMemory &bank,
                                  const std::filesystem::path &directory) {
    constexpr std::uint32_t node = 0x4ecc38u, request = node + 8u, current = 0x51db10u, count = 0x50ebc4u;
    constexpr std::uint32_t sp = 0x6000e000u, payload = 0x60300000u, position = 19u, limit = 0x40000u, total = limit + 17u;
    constexpr std::uint32_t untouched_count = 0xad230001u;
    const auto first = directory / "savegame0.bin", second = directory / "savegame1.bin";
    const auto first_before = file_slice(first, position - 1u, total + 2u);
    const auto second_before = file_slice(second, position - 1u, total + 2u);
    const auto old_node = bank.view(node, 0x40u);
    const std::vector<std::byte> old_node_bytes(old_node.begin(), old_node.end());
    const auto old_current = word(bank, current), old_count = word(bank, count), handle = word(bank, 0x50ebd0u);
    std::vector<std::byte> data(total);
    for (std::size_t i = 0; i < data.size(); ++i)
        data[i] = std::byte((i * 31u + 87u) % 251u);
    bank.mount(payload, data, SourceRuntimeMemory::Access::ReadOnly, "declared native checkpoint test payload");
    put(bank, current, node);
    put(bank, node + 4u, 0x1700u);
    put(bank, node + 0x34u, 0x1aabc0u);
    put(bank, request, handle);
    put(bank, request + 4u, payload);
    put(bank, request + 8u, total);
    put(bank, request + 0x0cu, position);
    put(bank, request + 0x10u, count);
    put(bank, request + 0x14u, 0u);
    put(bank, request + 0x18u, 0u);
    put(bank, count, untouched_count);

    bool barrier_rejected = false;
    std::vector<std::uint32_t> io_stores;
    const auto observe = [&](const SourcePhysicsContactRecordStore &store) {
        if (!barrier_rejected) {
            try { static_cast<void>(arena.ownership_checkpoint()); }
            catch (const std::invalid_argument &) { barrier_rejected = true; }
            check(barrier_rejected, "Arena admitted a snapshot during checkpoint file I/O");
        }
        if (store.instruction >= 0x2dc000u)
            io_stores.push_back(store.instruction);
    };
    const auto step = [&] {
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp[4] = sp;
        abi.gp[6] = node;
        abi.eflags = 0x202u;
        put(bank, sp, 0x12363cu);
        put(bank, sp + 4u, request);
        arena.run_checkpoint_write_step(abi, native_campaign_checkpoint_write_progress_tu15, observe);
        check(abi.gp[4] == sp + 8u, "Native checkpoint worker lost its dispatcher frame");
        return abi.gp[0];
    };
    const auto refuse = [&](std::uint32_t address, std::uint32_t value) {
        const auto before = word(bank, address);
        put(bank, address, value);
        bool rejected = false;
        try { static_cast<void>(step()); }
        catch (const std::invalid_argument &) { rejected = true; }
        check(rejected, "Native checkpoint worker accepted an unowned file, node or close request");
        put(bank, address, before);
    };
    refuse(request, 0xfffffffeu);
    refuse(current, 0u);
    refuse(request + 0x18u, 1u);
    check(io_stores.empty() && word(bank, count) == untouched_count &&
        file_slice(first, position - 1u, total + 2u) == first_before, "Rejected native checkpoint request changed a file or count");

#if defined(__linux__)
    {
        // A real Linux write at offset 19 now fails with EFBIG. The worker,
        // not the platform adapter, takes the source short-write completion.
        ScopedFileSizeLimit failing_write;
        check(step() == 1u && word(bank, request + 0x0cu) == position &&
            !word(bank, request + 0x14u) && !word(bank, count), "Host write failure left the checkpoint job pending");
    }
    check(io_stores == std::vector<std::uint32_t>{0x2dc448u, 0x2dc230u} &&
        file_slice(first, position - 1u, total + 2u) == first_before, "Host write failure published bytes that were not written");
    io_stores.clear();
    put(bank, count, untouched_count);
#endif

    check(step() == 0u && word(bank, request + 0x0cu) == position + limit &&
        word(bank, request + 0x14u) == limit && word(bank, count) == untouched_count,
        "Native checkpoint first chunk did not leave the actual write pending");
    check(file_slice(first, position, limit) == std::vector<std::byte>(data.begin(), data.begin() + limit) &&
        file_slice(first, position + limit, 17u) == std::vector<std::byte>(first_before.begin() + limit + 1u, first_before.end() - 1u),
        "Native checkpoint first chunk touched bytes beyond the actual extent");
    check(step() == 1u && word(bank, request + 0x0cu) == position + total &&
        word(bank, request + 0x14u) == total && word(bank, count) == total,
        "Native checkpoint completion differed from the actual transferred byte count");
    const auto saved = file_slice(first, position - 1u, total + 2u);
    check(saved.front() == first_before.front() && saved.back() == first_before.back() &&
        std::ranges::equal(std::span(saved).subspan(1, total), data) &&
        file_slice(second, position - 1u, total + 2u) == second_before,
        "Native checkpoint wrote outside its owned slot or payload extent");

    check(step() == 1u && word(bank, count) == total, "Native checkpoint zero-length transfer changed the cumulative count");
    const std::array<std::uint32_t, 3> one_step{0x2dc448u, 0x2dc230u, 0x2dc2ccu};
    check(barrier_rejected && io_stores.size() == one_step.size() * 3u, "Native checkpoint file service evidence is incomplete");
    for (unsigned i = 0; i < 3u; ++i)
        check(std::ranges::equal(std::span(io_stores).subspan(i * 3u, 3u), one_step), "Native checkpoint file output store order differs");

    bank.write(node, old_node_bytes);
    put(bank, current, old_current);
    put(bank, count, old_count);
    bank.release(payload);
    const auto ownership = arena.ownership_checkpoint();
    check(ownership.files.size() == 2u && ownership.files[0].position == position + total,
        "Native checkpoint write lost its retained file owners or cursor");
}

void verify_checkpoint_write_queue(SourcePhysicsGameArenaNative &arena, SourceRuntimeMemory &bank,
                                   const std::filesystem::path &directory) {
    constexpr std::uint32_t pending = 0x4ef1bcu, free = 0x4ef1b8u, sequence = 0x4ecc34u, submissions = 0x4ef1c0u,
        completion = 0x50ebc0u, count = 0x50ebc4u, sp = 0x6000e000u, payload = 0x60300000u, chunk = 0x40000u;
    const auto submit_count = word(bank, submissions), ticket_sequence = word(bank, sequence), node = word(bank, free);
    const auto handle = word(bank, 0x50ebd0u);
    const auto first = directory / "savegame0.bin", second = directory / "savegame1.bin";
    std::vector<std::byte> data(chunk + 23u);
    for (std::size_t i = 0; i < data.size(); ++i) data[i] = std::byte((i * 43u + 128u) % 251u);
    bank.mount(payload, data, SourceRuntimeMemory::Access::ReadOnly, "declared queued native checkpoint payload");
    const auto first_before = file_slice(first, 0u, data.size());
    const auto second_before = file_slice(second, 0u, data.size());
    std::vector<std::uint32_t> sites;
    const auto observe = [&](const SourcePhysicsContactRecordStore &store) { sites.push_back(store.instruction); };
    const auto completed = [&] { return integer(bank.view(completion, 1u)); };
    const auto submit = [&](const SourcePhysicsContactRecordObserver &record, std::uint32_t length) {
        const std::array args{0x21bca0u, handle, payload, length, 0u, 0u, 8u, 2u};
        for (std::size_t i = 0; i < args.size(); ++i) put(bank, sp + std::uint32_t(i) * 4u, args[i]);
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.eflags = 0x202u;
        abi.gp[0] = count;
        abi.gp[3] = completion;
        abi.gp[4] = sp;
        arena.submit_checkpoint_write_request(abi, record);
        check(abi.gp[4] == sp + 32u, "Native queue producer changed its original return shape");
        return abi.gp[0];
    };
    check(!arena.pump_checkpoint_write_pass(), "Idle checkpoint pump consumed a queue permit");
    put(bank, completion, 0xAA12FD09u);
    put(bank, count, 0xDF450001u);
    struct ObserverRejected {};
    bool submission_rolled_back = false;
    const auto original_record = bank.view(node, 0x40u);
    const std::vector<std::byte> original_record_bytes(original_record.begin(), original_record.end());
    try {
        static_cast<void>(submit([](const SourcePhysicsContactRecordStore &store) {
            if (store.instruction == 0x1233afu) throw ObserverRejected{};
        }, std::uint32_t(data.size())));
    } catch (const ObserverRejected &) { submission_rolled_back = true; }
    check(submission_rolled_back && !word(bank, pending) && word(bank, free) == node &&
        word(bank, sequence) == ticket_sequence && word(bank, submissions) == submit_count &&
        word(bank, completion) == 0xAA12FD09u && word(bank, count) == 0xDF450001u &&
        std::ranges::equal(bank.view(node, 0x40u), original_record_bytes),
        "Interrupted checkpoint submission left a partial request or output");
    const auto ticket = submit(observe, std::uint32_t(data.size()));
    check(ticket == word(bank, node + 4u) && word(bank, pending) == node && !completed() && !word(bank, count) &&
        word(bank, submissions) == submit_count + 1u && word(bank, sequence) == ticket_sequence + 1u &&
        word(bank, node + 0x30u) == 8u && word(bank, node + 0x34u) == 0x1aabc0u &&
        word(bank, node + 0x38u) == completion && file_slice(first, 0u, data.size()) == first_before,
        "Native checkpoint submission did not leave one original pending ticket with untouched I/O");
    bool overlap_rejected = false;
    try { static_cast<void>(submit(observe, std::uint32_t(data.size()))); }
    catch (const std::invalid_argument &) { overlap_rejected = true; }
    check(overlap_rejected && word(bank, pending) == node && word(bank, submissions) == submit_count + 1u,
        "Native checkpoint producer accepted an overlapping request");

    check(arena.pump_checkpoint_write_pass(observe) && word(bank, pending) == node && !completed() &&
        word(bank, node + 0x1cu) == chunk && !word(bank, count), "Native checkpoint first pass did not requeue the original job");
    bool snapshot_rejected = false;
    try { static_cast<void>(arena.ownership_checkpoint()); }
    catch (const std::invalid_argument &) { snapshot_rejected = true; }
    check(snapshot_rejected, "Arena snapshot accepted a checkpoint between retry passes");
    check(file_slice(first, 0u, chunk) == std::vector<std::byte>(data.begin(), data.begin() + chunk) &&
        file_slice(first, chunk, 23u) == std::vector<std::byte>(first_before.end() - 23u, first_before.end()),
        "Native checkpoint pump wrote more than its own original pass");

    check(arena.pump_checkpoint_write_pass(observe) && !arena.pump_checkpoint_write_pass() && !word(bank, pending) &&
        word(bank, free) == node && word(bank, node + 4u) == UINT32_MAX && completed() == 1u &&
        word(bank, completion) == 0xAA12FD01u && word(bank, count) == data.size(),
        "Native checkpoint retirement did not publish and recycle the original record");
    check(file_slice(first, 0u, data.size()) == data && file_slice(second, 0u, data.size()) == second_before,
        "Native checkpoint queue wrote outside its original file owner or byte extent");
    const auto count_site = [&](std::uint32_t site) { return std::ranges::count(sites, site); };
    check(count_site(0x123671u) == 1 && count_site(0x12340fu) == 1 && count_site(0x12364cu) == 1 &&
        count_site(0x123633u) == 2 && count_site(0x123600u) == 1 && count_site(0x123601u) == 1 &&
        count_site(0x123694u) == 1 && count_site(0x2dc2ccu) == 2,
        "Native checkpoint pass stores differ from original retry and retirement boundaries");
    const auto saved = arena.ownership_checkpoint();
    check(saved.files.size() == 2u && saved.files[0].position == data.size() && saved.synchronization.objects.size() == 3u,
        "Retired native checkpoint left a file, permit or synchronization owner unavailable");

    static_cast<void>(submit({}, 23u));
    bool observation_reported = false;
    try {
        arena.pump_checkpoint_write_pass([](const SourcePhysicsContactRecordStore &store) {
            if (store.instruction == 0x2dc2ccu) throw ObserverRejected{};
        });
    } catch (const ObserverRejected &) { observation_reported = true; }
    check(observation_reported && !arena.pump_checkpoint_write_pass() && !word(bank, pending) &&
        word(bank, free) == node && completed() == 1u && word(bank, count) == 23u,
        "Checkpoint observation failure interrupted a real terminal write pass");
    bank.release(payload);
}
}
int main(int argc,char** argv)try {
#if !defined(__linux__) && !defined(__APPLE__)
    return 77;
#else
    const auto* scratch=std::getenv("HALO2_TEST_SCRATCH");check(scratch&&*scratch,"Arena test needs owned scratch");
    check(::setenv("XDG_CACHE_HOME",scratch,1)==0,"Cannot bind private arena snapshot cache");
#endif
    std::filesystem::path reference,fixture_path,capture;
    for(int i=1;i<argc;i+=2) {
        check(i+1<argc,"Missing arena test argument");const std::string_view option=argv[i];
        if(option=="--reference-xbe")reference=argv[i+1];
        else if(option=="--original-fixture")fixture_path=argv[i+1];
        else if(option=="--capture")capture=argv[i+1];
        else throw std::runtime_error("Unknown arena test argument");
    }
    check(reference.empty()==fixture_path.empty(),"Original arena comparison needs both authenticated reference and fixture");
    if(!reference.empty() && (!std::filesystem::is_regular_file(reference) || !std::filesystem::is_regular_file(fixture_path)))return 77;
    Json fixture,report{{"schema","H2_NATIVE_TU15_ARENA_BOOTSTRAP_V1"},{"world_startup_complete",false},
        {"reference_executable_is_runtime_input",false},{"normal_gameplay_admission",false},{"steps",Json::array()}};
    std::ifstream expected;
    SourceRuntimeMemory declarations;mount_native_tu15_arena_data(declarations);
    std::size_t declared_bytes=0;Json fields=Json::array();
    declarations.visit_committed([&](auto p,auto bytes){declared_bytes+=bytes.size();fields.push_back({{"address",p},{"bytes",bytes.size()},{"initial_sha256",digest(bytes)}});});
    struct AddedRange { std::uint32_t address; unsigned bytes; };
    constexpr std::array checkpoint_ranges{
        AddedRange{0x47b148u, 4u}, AddedRange{0x47b14cu, 4u}, AddedRange{0x47a8e0u, 20u},
        AddedRange{0x4f0432u, 6u}, AddedRange{0x4f0438u, 2u * 0x1288u}, AddedRange{0x4f2948u, 6u},
        AddedRange{0x4f2c68u, 8u}, AddedRange{0x50ebbcu, 16u}};
    unsigned checkpoint_bytes = 0u;
    for (const auto &range : checkpoint_ranges) {
        const auto field = std::ranges::find_if(fields, [&](const auto &row) { return row.at("address") == range.address; });
        check(field != fields.end() && field->at("bytes") == range.bytes, "Native checkpoint cold range differs");
        checkpoint_bytes += range.bytes;
    }
    // The existing arena cohort includes its opposite-end cursor at 4F2958.
    // The optional original comparison checks every byte of both groups.
    check(declared_bytes == 43567u + checkpoint_bytes && fields.size() == 22u + checkpoint_ranges.size(),
        "Native arena data includes unclassified storage");
    if(!reference.empty()) {
        const auto original=load_source_runtime_image(reference,SourcePhysicsContactImage::TitleUpdate15);
        declarations.visit_committed([&](auto p,auto bytes){check(std::ranges::equal(bytes,original.view(p,bytes.size())),"Native arena cold declaration differs from the authenticated reference at "+std::to_string(p));});
        std::ifstream input(fixture_path);fixture=Json::parse(input);
        check(fixture.at("source_sha256")=="21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd" &&
            fixture.at("instruction_patches").empty() && fixture.at("supplied_gameplay_results").empty(),"Arena fixture is not the unchanged authenticated CPU reference");
        const auto stores=fixture_path.parent_path()/fixture.at("store_file").get<std::string>();
        check(file_digest(stores)=="73ae9913a4e1be6066fff2fb3fad28cc156b2ca4f4e6eb0371a8c3cdb06a79ba","Original arena store stream fingerprint differs");
        expected.open(stores,std::ios::binary);check(bool(expected),"Missing original arena stores");
        report["original_instructions"]=fixture.at("executed_original_instructions");
    }
    std::size_t stores=0;NativeRuntimeAddress native_arena{};
    {
        NativeTu15HeapBootstrap process;auto& bank=process.memory();mount_native_tu15_arena_data(bank);
        Directory files;Schedule schedule;
        const auto observe=[&](const SourcePhysicsContactRecordStore& store){
            if(store.address>=0x60000000u && store.address<0x60200000u)return;
            if(expected.is_open()) {
                std::array<std::byte,25> raw{};check(bool(expected.read(reinterpret_cast<char*>(raw.data()),raw.size())),"Original arena store stream exhausted");
                const auto bytes=std::span(raw);std::ostringstream key;key<<std::hex<<std::setfill('0')<<std::setw(8)<<store.instruction;
                check(fixture.at("canonical_instruction_map").at(key.str())==integer(bytes.first(4)) &&
                    store.address==integer(bytes.subspan(4,4)) && store.before.size()==integer(bytes.subspan(8,1)) &&
                    integer(store.before)==integer(bytes.subspan(9,8)) && integer(store.written)==integer(bytes.subspan(17,8)),
                    "Native typed arena differs from original ordered store "+std::to_string(stores));
            }
            ++stores;
        };
        {
            SourcePhysicsGameArenaNative arena(bank,{files.path,0x60100000u,{0x27f,0x1f80},schedule.services()},{},observe);
            for(std::size_t i=0;i<steps.size();++i) {
                const auto& step=steps[i];constexpr auto sp=0x6000f000u;
                SourcePhysicsWorldRuntimeAbi abi{};abi.gp[4]=sp;abi.eflags=2;abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,0x1f80};
                put(arena.memory(),sp,0x60200000u);if(step.has_argument)put(arena.memory(),sp+4,step.argument);
                arena.run(step.entry,abi);check(abi.gp[4]==sp+4+(step.has_argument?4:0),"Native arena lost its source caller frame");
                check(stores==step.stores,"Native arena source write count differs");
                if(!fixture.is_null()) {
                    const auto& row=fixture.at("steps").at(i);const auto& final=row.at("exit_abi");
                    check(std::stoul(row.at("entry").get<std::string>(),nullptr,16)==step.entry &&
                        row.at("arguments")== (step.has_argument?Json::array({step.argument}):Json::array()),"Arena reference program differs");
                    auto gp=final.at("gp").get<decltype(abi.gp)>();
                    // The priority BOOL is the actual host outcome, ignored by
                    // this source caller. No original kernel clobber is claimed.
                    if(i==1){check(abi.gp[0]<=1,"Invalid native priority BOOL");gp[0]=abi.gp[0];}
                    check(abi.gp==gp && (abi.eflags&0xcd5u)==(final.at("eflags").get<std::uint32_t>()&0xcd5u),"Native arena returned GP/defined flags differ");
                    check(!abi.x87_depth && !abi.active_mmx && !abi.x87_status && abi.xmm==decltype(abi.xmm){},"Native arena changed retained FP state");
                }
                report["steps"].push_back({{"entry",step.entry},{"argument",step.has_argument?Json(step.argument):Json(nullptr)},{"returned_gp",abi.gp},{"ordered_stores",stores}});
            }
            if(expected.is_open()){char extra;check(!expected.read(&extra,1) && expected.eof(),"Unused original arena store suffix");}
            arena.stop();
            check(word(bank,0x4f2950u)==0x82d47000u && word(bank,0x4f2954u)==11188u &&
                word(bank,0x4f295cu)==2217386973u,"Native arena allocator/cursor/CRC differs from TU1.5");
            native_arena=bank.native_address(word(bank,0x4f2950u),0x3fe000u);
            check(native_arena.value>0xffffffffu,"Native arena backing was narrowed into a source pointer");
            const auto saved=arena.ownership_checkpoint();
            check(saved.files.size()==2 && saved.synchronization.objects.size()==3 && saved.physical.allocations.size()==1,
                "Native arena lacks its actual file, synchronization or page owners");
            for(unsigned i=0;i<2;++i)check(std::filesystem::file_size(files.path/("savegame"+std::to_string(i)+".bin"))==4239360u,"Native arena file job created the wrong extent");
            const auto physical_sha=digest(bank.view(0x80061000u,0x30e4000u));
            if(!fixture.is_null())check(physical_sha==fixture.at("final_banks").back().at("sha256").get<std::string>(),"Complete original physical arena differs");
            report["physical_sha256"]=physical_sha;report["physical_bytes"]=0x30e4000u;
            report["physical_bytes_compared"]=reference.empty()?0u:0x30e4000u;
            verify_checkpoint_file_write(arena, bank, files.path);
            report["checkpoint_file_write"] = {{"chunks", 2}, {"bytes", 0x40011u}, {"persistent_slots", 2}};
#if defined(__linux__)
            report["checkpoint_file_write"]["real_os_failure_completed_short"] = true;
#endif
            verify_checkpoint_write_queue(arena, bank, files.path);
            report["checkpoint_write_queue"] = {{"chunks", 2}, {"bytes", 0x40017u}, {"retry_passes", 1}};
        }
        bool released=false;try{bank.source_address(native_arena,1);}catch(const std::exception&){released=true;}
        check(released,"Native arena retained a released host address");
    }
    // Production startup composition uses an ungated real worker and the same
    // caller/storage policy as the native live world. No reference is passed.
    {
        Directory files,other_files;NativeTu15ArenaBootstrap startup(files.path),other(other_files.path);
        check(startup.heap().value>0xffffffffu && startup.arena().value>0xffffffffu,"Native startup lost its checked 64-bit owners");
        check(word(startup.memory(),0x4f2954u)==4748u && word(startup.memory(),0x4f295cu)==1696638025u &&
            integer(startup.memory().view(0x50ebccu,1))==1u,"Ungated native arena startup did not finish its source file jobs/CRC");
        check(word(startup.memory(),0x4ef1bcu)==0,"Native startup handed off with queued source jobs");
        // The ungated worker may recycle a previous job before or after the
        // main thread takes its next one. The resulting free-list order is
        // source scheduling state; require the complete owned free set.
        std::set<std::uint32_t> free_jobs;
        for(auto job=word(startup.memory(),0x4ef1b8u);job;job=word(startup.memory(),job+0x3cu)) {
            check(job>=0x4ecc38u && job<0x4ef1b8u && (job-0x4ecc38u)%0x40u==0 && free_jobs.insert(job).second,
                "Native startup free-job chain escapes its owner or cycles");
            check(word(startup.memory(),job+4u)==0xffffffffu,"Native startup retained an active source job");
        }
        check(free_jobs.size()==150,"Native startup handed off before recycling all source jobs");
        bool rejected=false;try{startup.memory().source_address(other.arena(),1);}catch(const std::exception&){rejected=true;}
        check(rejected,"Native startup accepted another arena owner's host address");
        rejected=false;try{put(startup.memory(),0x47c76cu,0);}catch(const std::exception&){rejected=true;}
        check(rejected,"Native startup made an immutable filename binding writable");
    }
    report["declared_bytes"]=declared_bytes;report["cold_fields"]=fields;report["ordered_stores"]=stores;
    report["native_64_bit_ownership"]=true;report["ungated_worker_startup"]=true;report["released_and_foreign_addresses_rejected"]=true;
    report["original_cpu_comparison"]=!reference.empty();report["passed"]=true;
    if(!capture.empty()){std::filesystem::create_directories(capture.parent_path());std::ofstream out(capture);out<<report.dump(2)<<'\n';check(bool(out),"Cannot write native arena evidence");}
    std::cout<<"Native TU1.5 arena bootstrap: "<<declared_bytes<<" classified cold/operand bytes; 13 complete calls, "<<stores
        <<" ordered writes; real worker, two files and checked 64-bit arena; "<<(reference.empty()?"no executable input":"unchanged original CPU comparison passed")<<'\n';
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
