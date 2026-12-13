#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "platform/native_crt_file_extent.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cerrno>
#include <cstdio>
#include <optional>
#include <system_error>

#if defined(_WIN32)
#include <io.h>
#include <sys/stat.h>
#elif defined(__linux__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace halo2::native_crt_file_services {
using Word = std::uint32_t;
using physics_step_detail::r;
using physics_step_detail::w;

enum class Operation {
    read, write, query_end, query_position, set_position,
    resize_query_position, resize_set_extent, resize_set_allocation, flush, close
};
struct Binding { Word site, target, resume; unsigned arguments; Operation operation; };

// These call frames belong to the original XAPI entries used by the CRT.
// The asynchronous WriteFile import has a different frame and completion ABI.
inline constexpr std::array bindings{
    Binding{0x2dc1c5u,0x800000dbu,0x2dc1cbu,8,Operation::read},
    Binding{0x2dc2a6u,0x800000ecu,0x2dc2acu,8,Operation::write},
    Binding{0x2dc309u,0x800000d3u,0x2dc30fu,5,Operation::resize_query_position},
    Binding{0x2dc33fu,0x800000e2u,0x2dc341u,5,Operation::resize_set_extent},
    Binding{0x2dc360u,0x800000e2u,0x2dc362u,5,Operation::resize_set_allocation},
    Binding{0x2dc3b4u,0x800000d3u,0x2dc3bau,5,Operation::query_end},
    Binding{0x2dc3dau,0x800000d3u,0x2dc3e0u,5,Operation::query_position},
    Binding{0x2dc437u,0x800000e2u,0x2dc43du,5,Operation::set_position},
    Binding{0x2dc5acu,0x800000c6u,0x2dc5b2u,2,Operation::flush},
    Binding{0x2dbe2eu,0x800000bbu,0x2dbe34u,1,Operation::close},
};

inline Word xapi_pc(SourcePhysicsContactImage image, Word title_update_pc) {
    using namespace native_crt_image;
    return image == SourcePhysicsContactImage::MapPack11 ? Addresses<SourcePhysicsContactImage::MapPack11>::xapi(title_update_pc)
                                                       : title_update_pc;
}

inline const Binding *binding(SourcePhysicsContactImage image, const SourcePhysicsContactRuntimeCall &call) {
    const auto found = std::ranges::find_if(bindings,[&](const Binding &row) {
        return xapi_pc(image, row.site) == call.instruction && row.target == call.target;
    });
    return found == bindings.end() ? nullptr : &*found;
}

inline bool recognizes_status(SourcePhysicsContactImage image, const SourcePhysicsContactRuntimeCall &call) {
    return call.target == 0x8000012du && call.instruction == xapi_pc(image, 0x2dbc88u);
}

inline void require(bool valid, const char *message) {
    if (!valid) throw std::invalid_argument(message);
}

// The synchronous original adapters treat this signed Win32 facility as a
// failure. The original ordinal 301 decodes its low word before looking up
// the kernel tables. Preserve the native error without fabricating that table.
inline constexpr Word file_error_facility = 0x80070000u;
inline Word error_status(int error) {
    switch (error) {
    case ENOENT: return file_error_facility | 2u;
    case ENOTDIR: return file_error_facility | 3u;
    case EMFILE: case ENFILE: return file_error_facility | 4u;
    case EBADF: return file_error_facility | 6u;
    case EACCES: case EPERM: case EROFS: case EISDIR: case ELOOP: return file_error_facility | 5u;
    case EEXIST: return file_error_facility | 80u;
    case ENOSPC: return file_error_facility | 112u;
    case EFBIG: return file_error_facility | 223u;
    case EINVAL: return file_error_facility | 87u;
    case EINTR: return file_error_facility | 995u;
    case EIO: return file_error_facility | 1117u;
    default: throw std::system_error(error, std::generic_category(), "Native CRT file operation");
    }
}

inline bool try_status(SourcePhysicsContactMemory &memory, SourcePhysicsContactImage image,
                      const SourcePhysicsContactRuntimeCall &call, SourcePhysicsContactRuntimeAbi &abi) {
    if (!recognizes_status(image,call)) return false;
    const auto sp = abi.gp[4];
    require(!call.tail && sp <= UINT32_MAX-8u && r(memory,sp,4)==xapi_pc(image,0x2dbc8eu),
            "Native CRT file-status conversion lost its caller frame");
    const auto status = r(memory,sp+4u,4);
    if ((status & 0xffff0000u) == file_error_facility) abi.gp[0] = status & 0xffffu;
    else if (status == 0xc000000du && sp <= UINT32_MAX-12u && r(memory,sp+8u,4)==xapi_pc(image,0x2dc679u))
        abi.gp[0] = 87u; // STATUS_INVALID_PARAMETER on the CreateFile disposition branch.
    else return false;
    abi.gp[4] += 8u;
    return true;
}

#if defined(_WIN32) || defined(__APPLE__) || defined(__linux__)
inline std::int64_t seek(int fd, std::int64_t offset, int origin) {
#if defined(_WIN32)
    return ::_lseeki64(fd, offset, origin);
#else
    return ::lseek(fd, offset, origin);
#endif
}

inline std::int64_t extent(int fd) {
#if defined(_WIN32)
    struct _stati64 info{};
    return ::_fstati64(fd, &info) == 0 ? info.st_size : -1;
#else
    struct stat info{};
    return ::fstat(fd, &info) == 0 ? info.st_size : -1;
#endif
}

inline std::int64_t write(int fd, std::span<const std::byte> bytes) {
    std::int64_t count;
    const std::byte empty{};
    do {
#if defined(_WIN32)
        count = ::_write(fd, bytes.empty()?&empty:bytes.data(), unsigned(bytes.size()));
#else
        count = ::write(fd, bytes.empty()?&empty:bytes.data(), bytes.size());
#endif
    } while (count < 0 && errno == EINTR);
    return count;
}

inline std::int64_t read(int fd, std::span<std::byte> bytes) {
    std::int64_t count;
    std::byte empty{};
    do {
#if defined(_WIN32)
        count = ::_read(fd, bytes.empty() ? &empty : bytes.data(), unsigned(bytes.size()));
#else
        count = ::read(fd, bytes.empty() ? &empty : bytes.data(), bytes.size());
#endif
    } while (count < 0 && errno == EINTR);
    return count;
}

inline void publish_read(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRecordObserver &observer,
                         Word site, Word destination, std::span<const std::byte> bytes) {
    if (bytes.empty()) return;
    if (!observer) {
        memory.write(destination, bytes);
        return;
    }
    SourcePhysicsContactRecordStore store{site, destination, std::vector<std::byte>(bytes.size()),
                                          {bytes.begin(), bytes.end()}};
    memory.read(destination, store.before);
    memory.write(destination, store.written);
    observer(store);
}

inline int flush(int fd) {
    int result;
    do {
#if defined(_WIN32)
        result = ::_commit(fd);
#else
        result = ::fsync(fd);
#endif
    } while (result < 0 && errno == EINTR);
    return result;
}

inline int close(int fd) {
#if defined(_WIN32)
    return ::_close(fd);
#else
    // Linux releases the descriptor even if close reports EINTR.
    return ::close(fd);
#endif
}
#endif

// Callers hold the same lock used to borrow, publish and retire their handles.
// A missing alias lets the next resource owner try the call.
template<class Borrow, class Retire>
bool try_call(SourceRuntimeMemory &bank, SourcePhysicsContactMemory &memory, SourcePhysicsContactImage image,
              const SourcePhysicsContactRuntimeCall &call, SourcePhysicsContactRuntimeAbi &abi,
              const SourcePhysicsContactRecordObserver &observer, Borrow borrow, Retire retire) {
    if (try_status(memory, image, call, abi)) return true;
    const auto *row = binding(image, call);
    if (!row) return false;
    const auto sp = abi.gp[4];
    const auto bp = abi.gp[5];
    const auto bytes = 4u * (row->arguments + 1u);
    require(!call.tail && sp <= UINT32_MAX-bytes && r(memory,sp,4)==xapi_pc(image,row->resume),
            "Native CRT file operation lost its caller frame");
    const auto arg = [&](unsigned n) { return r(memory, sp + 4u + n * 4u, 4u); };
    const auto alias = arg(0);
    const auto descriptor = borrow(alias);
    if (!descriptor) return false;
#if defined(_WIN32) || defined(__APPLE__) || defined(__linux__)
    Word status = 0, transferred = 0;
    Word result = 0;
    switch (row->operation) {
    case Operation::read: {
        result = arg(4);
        require(bp >= 8u && result == bp - 8u && !arg(1) && !arg(2) && !arg(3) && !arg(7),
                "Native CRT read needs its synchronous file frame");
        bank.validate_mutable_view(result, 8u);
        if (*descriptor < 0) {
            status = error_status(EBADF);
            break;
        }
#if defined(__linux__)
        const auto open_flags = ::fcntl(*descriptor, F_GETFL);
        if (open_flags >= 0 && (open_flags & O_ACCMODE) == O_WRONLY) {
            status = error_status(EACCES);
            break;
        }
#endif
        const auto destination = arg(5), size = arg(6);
        if (size) bank.validate_mutable_view(destination, size);
        std::vector<std::byte> buffer(size);
        const auto count = read(*descriptor, buffer);
        if (count < 0) status = error_status(errno);
        else if (count == 0 && size != 0) status = 0xc0000011u; // STATUS_END_OF_FILE
        else {
            transferred = Word(count);
            publish_read(memory, observer, call.instruction, destination,
                         std::span(buffer).first(transferred));
        }
        break;
    }
    case Operation::write: {
        result = arg(4);
        require(bp >= 8u && result == bp-8u && !arg(1) && !arg(2) && !arg(3) && !arg(7),
                "Native CRT write needs its synchronous file frame");
        bank.validate_mutable_view(result, 8u);
        if (*descriptor < 0) {
            status = error_status(EBADF);
            break;
        }
#if defined(__linux__)
        const auto open_flags = ::fcntl(*descriptor, F_GETFL);
        if (open_flags >= 0 && (open_flags & O_ACCMODE) == O_RDONLY) {
            status = error_status(EACCES);
            break;
        }
#endif
        const auto source = arg(5), size = arg(6);
        const auto bytes_to_write = size ? bank.view(source,size) : std::span<const std::byte>{};
        const auto count = write(*descriptor,bytes_to_write);
        if (count < 0) status = error_status(errno);
        else transferred = Word(count);
        break;
    }
    case Operation::query_end:
    case Operation::query_position:
    case Operation::set_position: {
        const bool ending = row->operation == Operation::query_end;
        const auto info = arg(2), length = ending?0x38u:8u;
        result = arg(1);
        require(bp >= 0x48u && result == bp-0x10u && info == bp-(ending?0x48u:8u) &&
                arg(3) == length && arg(4) == (ending?0x22u:0xeu),
                "Native CRT file information lost its source range and class");
        bank.validate_mutable_view(result, 8u);
        if (*descriptor < 0) {
            status = error_status(EBADF);
            break;
        }
        if (row->operation == Operation::set_position) {
            const auto position = std::bit_cast<std::int64_t>(std::uint64_t(r(memory,info,4)) |
                                                          (std::uint64_t(r(memory,info+4u,4))<<32u));
            if (seek(*descriptor,position,SEEK_SET) < 0) status = error_status(errno);
        } else {
            // SetFilePointer reads only EndOfFile from class 34 and only
            // CurrentByteOffset from class 14.
            const auto destination = info + (ending?0x28u:0u);
            bank.validate_mutable_view(info,length);
            const auto position = ending ? extent(*descriptor) : seek(*descriptor,0,SEEK_CUR);
            if (position < 0) status = error_status(errno);
            else {
                w(memory,observer,call.instruction,destination,4u,Word(position));
                w(memory,observer,call.instruction,destination+4u,4u,Word(std::uint64_t(position)>>32u));
                transferred = length;
            }
        }
        break;
    }
    case Operation::resize_query_position:
    case Operation::resize_set_extent:
    case Operation::resize_set_allocation: {
        const auto operation = row->operation;
        const bool query = operation == Operation::resize_query_position;
        const bool set_extent = operation == Operation::resize_set_extent;
        const auto info = arg(2), offset = query ? 8u : set_extent ? 0x10u : 0x18u;
        result = arg(1);
        require(bp >= 0x20u && result == bp - 0x20u && info == bp - offset &&
                arg(3) == 8u && arg(4) == (query ? 14u : set_extent ? 20u : 19u),
                "Native CRT resize lost its source range and file information class");
        bank.validate_mutable_view(result, 8u);
        if (*descriptor < 0) {
            status = error_status(EBADF);
            break;
        }
        if (query) {
            bank.validate_mutable_view(info, 8u);
            const auto position = seek(*descriptor, 0, SEEK_CUR);
            if (position < 0) status = error_status(errno);
            else {
                w(memory, observer, call.instruction, info, 4u, Word(position));
                w(memory, observer, call.instruction, info + 4u, 4u, Word(std::uint64_t(position) >> 32u));
                transferred = 8u;
            }
        } else {
            const auto position = std::bit_cast<std::int64_t>(std::uint64_t(r(memory, info, 4u)) |
                                                            (std::uint64_t(r(memory, info + 4u, 4u)) << 32u));
            const auto error = set_extent ? native_crt_file_extent::set_end(*descriptor, position)
                                          : native_crt_file_extent::set_allocation_at_end(*descriptor, position);
            if (error) status = file_error_facility | error;
        }
        break;
    }
    case Operation::flush:
        result = arg(1);
        require(bp >= 8u && result == bp-8u,"Native CRT flush lost its I/O status cell");
        bank.validate_mutable_view(result, 8u);
        if (*descriptor < 0) status = error_status(EBADF);
        else if (flush(*descriptor) < 0) status = error_status(errno);
        break;
    case Operation::close:
        if (*descriptor < 0) status = error_status(EBADF);
        else {
            if (!retire(alias)) return false;
            if (close(*descriptor) < 0) status = error_status(errno);
        }
        break;
    }
    if (result) {
        w(memory,observer,call.instruction,result,4u,status);
        w(memory,observer,call.instruction,result+4u,4u,transferred);
    }
    abi.gp[0] = status;
    abi.gp[4] += bytes;
    return true;
#else
    return false;
#endif
}

} // namespace halo2::native_crt_file_services
