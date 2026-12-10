#include "halo2/native_campaign_checkpoint_profile_file_tu15.hpp"

#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/source_runtime_memory.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include "platform/windows_api.hpp"
#else
#include "halo2/confined_file.hpp"
#include <sys/file.h>
#endif

namespace halo2 {
namespace {
using Word = std::uint32_t;
using physics_step_detail::r;
using physics_step_detail::w;

constexpr Word invalid = UINT32_MAX;
constexpr char filename[] = "auxilary.bin";
constexpr Word first_alias = 0xf4000100u;
constexpr Word end_alias = 0xf5000000u;

enum class Operation { open, write_open, size, header, seek, payload, trailer, close, write };
struct Binding { Word site, target, bytes; Operation operation; };
constexpr std::array bindings{
    Binding{0x2b76e3u, 0x2dc640u, 32u, Operation::open},
    Binding{0x2b7703u, 0x2dc131u, 24u, Operation::header},
    Binding{0x2b7631u, 0x2dc378u, 20u, Operation::seek},
    Binding{0x2b764bu, 0x2dc131u, 24u, Operation::payload},
    Binding{0x2b7539u, 0x2dc378u, 20u, Operation::seek},
    Binding{0x2b7554u, 0x2dc131u, 24u, Operation::trailer},
    Binding{0x2b75b3u, 0x2dbe2au, 8u, Operation::close},
    Binding{0x2b785cu, 0x2dc640u, 32u, Operation::write_open},
    Binding{0x2b7877u, 0x2dc605u, 12u, Operation::size},
    Binding{0x2b7931u, 0x2dc378u, 20u, Operation::seek},
    Binding{0x2b794bu, 0x2dc21eu, 24u, Operation::write},
    Binding{0x2b79f9u, 0x2dc378u, 20u, Operation::seek},
    Binding{0x2b7a17u, 0x2dc21eu, 24u, Operation::write},
    Binding{0x2b7a3cu, 0x2dc378u, 20u, Operation::seek},
    Binding{0x2b7a56u, 0x2dc21eu, 24u, Operation::write},
    Binding{0x2b7aafu, 0x2dc378u, 20u, Operation::seek},
    Binding{0x2b7aceu, 0x2dc21eu, 24u, Operation::write},
    Binding{0x2b7b53u, 0x2dc378u, 20u, Operation::seek},
    Binding{0x2b7b6eu, 0x2dc21eu, 24u, Operation::write},
    Binding{0x2b7b98u, 0x2dbe2au, 8u, Operation::close},
};

void require(bool valid, const char *message) {
    if (!valid) throw std::invalid_argument(message);
}

Word error_slot(SourceRuntimeMemory &memory, Word fs) {
    require(fs && fs <= invalid - 4u, "Checkpoint profile error needs the actual source TLS");
    const auto table = r(memory, fs + 4u, 4u);
    const auto index = r(memory, 0x48c920u, 4u);
    require(table && std::uint64_t(table) + std::uint64_t(index) * 4u <= invalid - 3u,
        "Checkpoint profile TLS index escapes its table");
    const auto value = r(memory, table + index * 4u, 4u);
    require(value && value <= invalid - 8u, "Checkpoint profile error needs an allocated source TLS row");
    memory.validate_mutable_view(value + 8u, 4u);
    return value + 8u;
}

#if defined(_WIN32)
struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~Handle() { if (*this) CloseHandle(value); }
    explicit operator bool() const { return value != INVALID_HANDLE_VALUE; }
    bool close() { return CloseHandle(std::exchange(value, INVALID_HANDLE_VALUE)) != 0; }
};
#else
struct Handle {
    int value = -1;
    ~Handle() { if (*this) ::close(value); }
    explicit operator bool() const { return value >= 0; }
    bool close() { return ::close(std::exchange(value, -1)) == 0; }
};

Word source_file_error(int error) {
    switch (error) {
    case ENOENT: case ENOTDIR: return 3u;
    case EACCES: case EPERM: case EROFS: return 5u;
    case EAGAIN: return 32u;
    case ENOSPC: return 112u;
    case EFBIG: return 223u;
    case EIO: return 1117u;
    default: throw std::system_error(error, std::generic_category(), "Checkpoint profile file");
    }
}
#endif
} // namespace

struct NativeCampaignCheckpointProfileFileTu15::Impl {
    SourceRuntimeMemory &memory;
    const std::thread::id executor = std::this_thread::get_id();
    const std::string source_name;
    const std::filesystem::path host_directory;
    Handle directory, file;
    Word next_alias = first_alias, alias = invalid, request = 0;
    bool writable = false;

    Impl(SourceRuntimeMemory &memory, std::string source_directory, const std::filesystem::path &path)
        : memory(memory), source_name(std::move(source_directory) + filename), host_directory(path) {
        require(host_directory.is_absolute() && source_name.size() < 256u &&
                source_name.find('\0') == std::string::npos,
            "Checkpoint profile requires the selected original row and an absolute host directory");
#if defined(_WIN32)
        directory.value = CreateFileW(host_directory.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        require(directory && GetFileInformationByHandle(directory.value, &info) &&
                (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == FILE_ATTRIBUTE_DIRECTORY,
            "Checkpoint profile requires an owned host directory");
#else
        directory.value = open_confined_file(host_directory, false);
        struct stat info{};
        require(::fstat(directory.value, &info) == 0 && S_ISDIR(info.st_mode),
            "Checkpoint profile requires an owned host directory");
#endif
    }

    void require_executor() const {
        require(std::this_thread::get_id() == executor, "Checkpoint profile file requires its retained executor");
    }

    Word open_file(bool write) {
#if defined(_WIN32)
        file.value = CreateFileW((host_directory / filename).c_str(), write ? GENERIC_WRITE : GENERIC_READ,
            0, nullptr, OPEN_ALWAYS,
            FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        const auto result = GetLastError();
        if (!file) return result;
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(file.value, &info) || GetFileType(file.value) != FILE_TYPE_DISK ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
            file.close();
            return 5u;
        }
        return result == ERROR_ALREADY_EXISTS ? 183u : 0u;
#else
        const int flags = (write ? O_WRONLY : O_RDONLY) | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK;
        auto open = [&](int extra) {
            int fd;
            do { fd = ::openat(directory.value, filename, flags | extra, 0600); } while (fd < 0 && errno == EINTR);
            return fd;
        };
        file.value = open(O_CREAT | O_EXCL);
        const bool created = bool(file);
        if (!file && errno == EEXIST) file.value = open(0);
        if (!file) return errno == ELOOP ? 5u : source_file_error(errno);
        struct stat info{};
        if (::fstat(file.value, &info) || !S_ISREG(info.st_mode)) {
            file.close();
            return 5u;
        }
        int locked;
        do { locked = ::flock(file.value, LOCK_EX | LOCK_NB); } while (locked < 0 && errno == EINTR);
        if (locked < 0) {
            const auto error = errno;
            file.close();
            return source_file_error(error);
        }
        return created ? 0u : 183u;
#endif
    }

    Word seek(Word position, Word fs, const SourcePhysicsContactRecordObserver &observe) {
        if (position >= 0x80000000u) {
            w(memory, observe, 0x2dbc7bu, error_slot(memory, fs), 4u, 131u);
            return invalid;
        }
#if defined(_WIN32)
        LARGE_INTEGER offset{};
        offset.QuadPart = position;
        if (SetFilePointerEx(file.value, offset, nullptr, FILE_BEGIN)) return position;
        const auto error = GetLastError();
#else
        if (::lseek(file.value, position, SEEK_SET) >= 0) return position;
        const auto error = source_file_error(errno);
#endif
        w(memory, observe, 0x2dbc7bu, error_slot(memory, fs), 4u, error);
        return invalid;
    }

    Word size(Word fs, const SourcePhysicsContactRecordObserver &observe) {
        Word result = invalid;
        Word error = 0u;
#if defined(_WIN32)
        LARGE_INTEGER length{};
        if (GetFileSizeEx(file.value, &length)) result = Word(length.QuadPart);
        else error = GetLastError();
#else
        struct stat info{};
        int status;
        do { status = ::fstat(file.value, &info); } while (status < 0 && errno == EINTR);
        if (!status) result = Word(info.st_size);
        else error = source_file_error(errno);
#endif
        if (result == invalid) w(memory, observe, 0x2dbc7bu, error_slot(memory, fs), 4u, error);
        return result;
    }

    Word read(Word destination, Word length, Word count, Word fs, const SourcePhysicsContactRecordObserver &observe) {
        memory.validate_mutable_view(count, 4u);
        if (length) memory.validate_mutable_view(destination, length);
        std::vector<std::byte> buffer(length);
        w(memory, observe, 0x2dc143u, count, 4u, 0u);
        Word done = 0;
        Word error = 0;
        if (length) {
#if defined(_WIN32)
            DWORD transferred = 0;
            if (ReadFile(file.value, buffer.data(), length, &transferred, nullptr)) done = transferred;
            else error = GetLastError();
#else
            ssize_t result;
            do { result = ::read(file.value, buffer.data(), buffer.size()); } while (result < 0 && errno == EINTR);
            if (result >= 0) done = Word(result);
            else error = source_file_error(errno);
#endif
        }
        if (error) {
            w(memory, observe, 0x2dbc7bu, error_slot(memory, fs), 4u, error);
            return 0u;
        }
        if (done) memory.write(destination, std::span(buffer).first(done));
        w(memory, observe, (length && !done) ? 0x2dc1f6u : 0x2dc1ebu, count, 4u, done);
        return 1u;
    }

    Word write(Word source, Word length, Word count, Word fs, const SourcePhysicsContactRecordObserver &observe) {
        memory.validate_mutable_view(count, 4u);
        const auto data = length ? memory.view(source, length) : std::span<const std::byte>{};
        w(memory, observe, 0x2dc230u, count, 4u, 0u);
        Word done = 0;
        Word error = 0;
        if (length) {
#if defined(_WIN32)
            DWORD transferred = 0;
            if (WriteFile(file.value, data.data(), length, &transferred, nullptr)) done = transferred;
            else error = GetLastError();
#else
            ssize_t result;
            do { result = ::write(file.value, data.data(), data.size()); } while (result < 0 && errno == EINTR);
            if (result >= 0) done = Word(result);
            else error = source_file_error(errno);
#endif
        }
        if (error) {
            w(memory, observe, 0x2dbc7bu, error_slot(memory, fs), 4u, error);
            return 0u;
        }
        w(memory, observe, 0x2dc2ccu, count, 4u, done);
        return 1u;
    }
};

NativeCampaignCheckpointProfileFileTu15::NativeCampaignCheckpointProfileFileTu15(SourceRuntimeMemory &memory,
    std::string source_directory, const std::filesystem::path &host_directory)
    : impl_(std::make_unique<Impl>(memory, std::move(source_directory), host_directory)) {}

NativeCampaignCheckpointProfileFileTu15::~NativeCampaignCheckpointProfileFileTu15() = default;

bool NativeCampaignCheckpointProfileFileTu15::quiescent() const {
    impl_->require_executor();
    return !impl_->file;
}

bool NativeCampaignCheckpointProfileFileTu15::try_call(SourcePhysicsContactMemory &bank,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsWorldRuntimeAbi &abi,
    const SourcePhysicsContactRecordObserver &observe) {
    const auto binding = std::ranges::find(bindings, call.instruction, &Binding::site);
    if (binding == bindings.end()) return false;
    auto &owner = *impl_;
    owner.require_executor();
    const bool writer = binding->site >= 0x2b7820u;
    const bool write_open = binding->operation == Operation::write_open;
    const auto sp = abi.gp[4], request = abi.gp[writer ? 6 : 3];
    const Word handle_offset = writer ? 0x14u : 0x10u;
    const auto arg = [&](Word index) { return r(bank, sp + index * 4u, 4u); };
    require(&bank == &owner.memory && !call.tail && call.target == binding->target &&
            sp <= invalid - binding->bytes && arg(0) == binding->site + 5u && request <= invalid - 0x20u,
        "Checkpoint profile file lost its original signed-worker frame");
    (void)owner.memory.view(request, 0x20u);

    Word result = invalid;
    if (binding->operation == Operation::open || write_open) {
        const auto state = r(bank, request + 0x1cu, 4u);
        const Word access = write_open ? 0x40000000u : 0x80000000u;
        require(!owner.file && owner.next_alias < end_alias && r(bank, request + handle_offset, 4u) == invalid &&
                state <= invalid - 0x108u && arg(1) == state + 8u && arg(2) == access && !arg(3) &&
                !arg(4) && arg(5) == 4u && !arg(6) && !arg(7),
            "Checkpoint open requires its original profile request and OPEN_ALWAYS arguments");
        const auto name = owner.memory.view(arg(1), owner.source_name.size() + 1u);
        require(name.back() == std::byte{} && std::ranges::equal(name.first(name.size() - 1u),
                std::as_bytes(std::span(owner.source_name))),
            "Checkpoint file name differs from the selected original profile");
        const auto tls = error_slot(owner.memory, abi.fs_base);
        const auto error = owner.open_file(write_open);
        w(bank, observe, 0x2dbc7bu, tls, 4u, error);
        if (owner.file) {
            result = owner.alias = owner.next_alias++;
            owner.request = request;
            owner.writable = write_open;
        }
    } else {
        require(owner.file && owner.writable == writer && request == owner.request && arg(1) == owner.alias &&
                r(bank, request + handle_offset, 4u) == owner.alias,
            "Checkpoint operation has no live file for this signed request");
        switch (binding->operation) {
        case Operation::open:
        case Operation::write_open: break;
        case Operation::size:
            require(!arg(2) && !r(bank, request, 4u) && r(bank, request + 0x21u, 1u) == 1u,
                "Checkpoint size query requires its original no-header request");
            result = owner.size(abi.fs_base, observe);
            break;
        case Operation::seek:
            require(!arg(3) && !arg(4), "Checkpoint seek requires the original FILE_BEGIN frame");
            if (writer) {
                const auto phase = r(bank, request, 4u);
                const auto header = r(bank, request + 8u, 4u);
                switch (binding->site) {
                case 0x2b7931u:
                    require(phase <= 1u && arg(2) == abi.gp[7] && arg(2) < header,
                        "Blank checkpoint header seek lost its scratch position");
                    break;
                case 0x2b79f9u:
                    require(phase == 1u && r(bank, request + 0x21u, 1u) == 1u && arg(2) == abi.gp[3],
                        "Checkpoint zero-fill seek lost its original scratch position");
                    break;
                case 0x2b7a3cu:
                    require(phase == 1u && arg(2) == header, "Checkpoint payload seek differs from its signed request");
                    break;
                case 0x2b7aafu:
                    require(phase == 2u && !arg(2), "Checkpoint header replacement must seek to zero");
                    break;
                case 0x2b7b53u:
                    require(phase == 3u && arg(2) == header + r(bank, request + 0x10u, 4u),
                        "Checkpoint digest seek differs from its signed request");
                    break;
                }
            }
            result = owner.seek(arg(2), abi.fs_base, observe);
            break;
        case Operation::close: {
            const bool closed = owner.file.close();
            owner.request = 0;
            owner.alias = invalid;
            owner.writable = false;
            if (!closed) throw std::runtime_error("Closing the retained checkpoint profile file failed");
            result = 1u;
            break;
        }
        case Operation::header:
        case Operation::payload:
        case Operation::trailer:
            require(sp <= invalid - 0x60u && arg(4) == sp + 0x5cu && !arg(5),
                "Checkpoint read requires its original synchronous count output");
            if (binding->operation == Operation::header)
                require(arg(2) == r(bank, request, 4u) && arg(3) == r(bank, request + 4u, 4u),
                    "Checkpoint header read disagrees with the signed request");
            else if (binding->operation == Operation::payload)
                require(arg(2) == abi.gp[5] && arg(3) == abi.gp[7],
                    "Checkpoint payload read disagrees with the signed worker chunk");
            else
                require(arg(2) == sp + 0x2cu && arg(3) == 20u,
                    "Checkpoint trailer read disagrees with the signed worker digest buffer");
            result = owner.read(arg(2), arg(3), arg(4), abi.fs_base, observe);
            break;
        case Operation::write: {
            const auto phase = r(bank, request, 4u);
            const auto offset = binding->site == 0x2b794bu || binding->site == 0x2b7a17u ? 0x48u : 0x44u;
            require(sp <= invalid - offset - 4u && arg(4) == sp + offset && !arg(5),
                "Checkpoint write requires its original synchronous count output");
            switch (binding->site) {
            case 0x2b794bu:
                require(phase <= 1u && arg(2) == r(bank, 0x50eba4u, 4u) && arg(3) == abi.gp[5] &&
                        arg(3) <= r(bank, 0x50eba8u, 4u), "Blank checkpoint header write lost its scratch frame");
                break;
            case 0x2b7a17u:
                require(phase == 1u && r(bank, request + 0x21u, 1u) == 1u && arg(2) == r(bank, 0x50eba4u, 4u) &&
                        arg(3) == abi.gp[5] && arg(3) <= r(bank, 0x50eba8u, 4u),
                    "Checkpoint zero-fill write lost its original scratch frame");
                break;
            case 0x2b7a56u:
                require(phase == 1u && arg(2) == r(bank, request + 0xcu, 4u) && arg(3) == r(bank, request + 0x10u, 4u),
                    "Checkpoint payload write differs from its signed request");
                break;
            case 0x2b7aceu:
                require(phase == 2u && arg(2) == r(bank, request + 4u, 4u) && arg(3) == r(bank, request + 8u, 4u),
                    "Checkpoint header write differs from its signed request");
                break;
            case 0x2b7b6eu:
                require(phase == 3u && arg(2) == sp + 0x2cu && arg(3) == 20u,
                    "Checkpoint digest write differs from its worker buffer");
                break;
            }
            result = owner.write(arg(2), arg(3), arg(4), abi.fs_base, observe);
            break;
        }
        }
    }
    abi.gp[0] = result;
    abi.gp[4] = sp + binding->bytes;
    return true;
}

} // namespace halo2
