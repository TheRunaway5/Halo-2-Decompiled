#pragma once

#include "platform/native_crt_file_services.hpp"

#include <filesystem>
#include <map>
#include <string_view>
#include <utility>

#if defined(__linux__)
#include <fcntl.h>
#endif

namespace halo2::native_crt_file_services {

inline bool recognizes_create(SourcePhysicsContactImage image, const SourcePhysicsContactRuntimeCall &call) {
    return (call.instruction == xapi_pc(image, 0x2dc6a5u) && call.target == 0x80000121u) ||
           (call.instruction == xapi_pc(image, 0x2dc762u) && call.target == 0x800000beu);
}

struct FileCreateResult {
    Word status, alias = 0, information = 0;
};

// Independently opened CRT handles have their own aliases and lifetimes.
// The arena's two persistent checkpoint slots use the existing file owner.
class CrtFiles {
    struct File {
        int fd = -1;
        char slot;
        Word access, share;
        File(char slot, Word access, Word share) : slot(slot), access(access), share(share) {}
        ~File() {
#if defined(__linux__)
            if (fd >= 0) ::close(fd);
#endif
        }
    };
    std::map<Word, File> files_;
    Word next_ = 0xf4100001u;

public:
    CrtFiles() = default;
    CrtFiles(const CrtFiles &) = delete;
    CrtFiles &operator=(const CrtFiles &) = delete;

    std::optional<int> borrow(Word alias) const {
        const auto it = files_.find(alias);
        if (it == files_.end()) return std::nullopt;
        return it->second.fd;
    }

    bool retire(Word alias) {
        const auto it = files_.find(alias);
        if (it == files_.end() || it->second.fd < 0) return false;
        it->second.fd = -1;
        return true;
    }

    bool has_open_files() const {
        return std::ranges::any_of(files_, [](const auto &entry) { return entry.second.fd >= 0; });
    }

#if defined(__linux__)
    FileCreateResult open(const std::filesystem::path &directory, char slot, Word access, Word share,
                          Word disposition, Word attributes) {
        const auto denied = FileCreateResult{file_error_facility | 5u};
        constexpr Word read = 1u, write = 2u;
        const bool overwrite = disposition >= 4u;
        if (overwrite && !(access & write)) return denied;
        for (const auto &[alias,file] : files_) {
            if (file.slot == slot && file.fd >= 0 && ((access & ~file.share) || (file.access & ~share)))
                return {file_error_facility | 32u};
        }
        const auto path = directory / (slot == '0' ? "savegame0.bin" : "savegame1.bin");
        const auto flags = (access == (read | write) ? O_RDWR : (access & write ? O_WRONLY : O_RDONLY)) |
                           O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK;
        const mode_t mode = attributes & 1u ? 0400 : 0600;
        // Allocate ownership before opening. A failed request leaves the
        // alias available and the RAII record closes any acquired descriptor.
        if (next_ == 0xf4200000u) return {file_error_facility | 4u};
        auto pending = files_.try_emplace(next_, slot, access, share).first;
        auto &file = pending->second;
        const auto reject = [&](int error) -> FileCreateResult {
            files_.erase(pending);
            return {error_status(error)};
        };
        const auto open_host = [&](int extra) {
            int fd;
            do { fd = ::open(path.c_str(), flags | extra, mode); } while (fd < 0 && errno == EINTR);
            return fd;
        };
        bool created = false;
        if (disposition == 1u || disposition == 4u) {
            file.fd = open_host(0);
        } else {
            do {
                file.fd = open_host(O_CREAT | O_EXCL);
                created = file.fd >= 0;
                if (created || errno != EEXIST || disposition == 2u) break;
                file.fd = open_host(0);
            } while (file.fd < 0 && errno == ENOENT);
        }
        if (file.fd < 0) return reject(errno);
        struct stat info{};
        if (::fstat(file.fd, &info)) return reject(errno);
        if (!S_ISREG(info.st_mode)) return reject(EACCES);
        if (overwrite && !created && ::ftruncate(file.fd, 0)) return reject(errno);
        return {0, next_++, created ? 2u : (overwrite ? 3u : 1u)};
    }
#endif
};

// RtlInitAnsiString and NtCreateFile are reached at two different frames.
// Validate the stack and caller-owned outputs before touching the host file.
template<class RetainedSlot>
bool try_create_call(SourceRuntimeMemory &bank, SourcePhysicsContactMemory &memory,
    SourcePhysicsContactImage image, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe,
    CrtFiles &files, const std::filesystem::path &directory, RetainedSlot retained_slot) {
#if defined(__linux__)
    if (!recognizes_create(image, call)) return false;
    const bool name = call.target == 0x80000121u;
    const auto bp = abi.gp[5], sp = abi.gp[4], bytes = name ? 12u : 40u;
    require(!call.tail && bp >= 0x20u && bp <= UINT32_MAX - 0x20u && sp <= UINT32_MAX - bytes &&
            r(memory, sp, 4) == xapi_pc(image, name ? 0x2dc6abu : 0x2dc768u),
            "Native CRT file creation lost its caller frame");
    const auto arg = [&](unsigned n) { return r(memory, sp + 4u + n * 4u, 4u); };
    const auto store = [&](Word to, unsigned size, Word value) { w(memory, observe, call.instruction, to, size, value); };
    if (name) {
        const auto destination = arg(0), source = arg(1);
        require(destination == bp - 0xcu && source == r(memory, bp + 8u, 4),
                "CRT ANSI name lost its source frame");
        bank.validate_mutable_view(destination, 8u);
        Word length = 0;
        if (source) {
            for (; length < 0xffffu && source <= UINT32_MAX - length; ++length)
                if (!r(memory, source + length, 1)) break;
            require(length < 0xffffu && source <= UINT32_MAX - length, "CRT ANSI name exceeds its 16-bit extent");
        }
        store(destination, 2u, length);
        store(destination + 2u, 2u, source ? length + 1u : 0u);
        store(destination + 4u, 4u, source);
    } else {
        const auto handle = arg(0), access = arg(1), object = arg(2), io = arg(3);
        const auto attributes = arg(5), share = arg(6), disposition = arg(7), options = arg(8);
        require(handle == bp - 4u && object == bp - 0x20u && io == bp - 0x14u && !arg(4) &&
                disposition == r(memory, bp + 0xcu, 4) && share == r(memory, bp + 0x10u, 4) &&
                r(memory, object, 4) == 0xfffffffdu && r(memory, object + 4u, 4) == bp - 0xcu &&
                r(memory, object + 8u, 4) == 0x40u, "CRT file creation lost its source object attributes");
        bank.validate_mutable_view(handle, 4u);
        bank.validate_mutable_view(io, 8u);
        const auto length = r(memory, bp - 0xcu, 2), source = r(memory, bp - 8u, 4);
        FileCreateResult result{file_error_facility | 3u};
        if (length == std::string_view("n:\\savegame0.bin").size() && source) {
            require(r(memory, bp - 0xau, 2) == length + 1u, "CRT ANSI name capacity differs");
            const auto text = bank.view(source, length + 1u);
            std::string filename;
            for (const auto byte : text.first(length)) {
                auto c = std::to_integer<char>(byte);
                if (c >= 'A' && c <= 'Z') c = char(c + 'a' - 'A');
                filename.push_back(c);
            }
            if (text.back() == std::byte{} && (filename == "n:\\savegame0.bin" || filename == "n:\\savegame1.bin")) {
                const auto slot = filename[11];
                const auto access_mode = ((access >> 31u) & 1u) | ((access >> 29u) & 2u);
                if ((access & 0x3fffffffu) != 0x100080u || !access_mode || (share & ~7u) ||
                    disposition < 1u || disposition > 5u || (attributes != 0u && attributes != 1u && attributes != 0x80u) ||
                    options != 0x60u) result = {file_error_facility | 87u};
                else if (retained_slot(slot)) result = {file_error_facility | 32u};
                else result = files.open(directory, slot, access_mode, share, disposition, attributes);
            }
        }
        if (!result.status) store(handle, 4u, result.alias);
        store(io, 4u, result.status);
        store(io + 4u, 4u, result.information);
        abi.gp[0] = result.status;
    }
    abi.gp[4] += bytes;
    return true;
#else
    return false;
#endif
}

} // namespace halo2::native_crt_file_services
