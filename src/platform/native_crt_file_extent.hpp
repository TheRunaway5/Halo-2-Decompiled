#pragma once

#include <cstdint>

#if defined(_WIN32)
#include "windows_api.hpp"

#include <io.h>
#elif defined(__linux__) || defined(__APPLE__)
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#endif

namespace halo2::native_crt_file_extent {

// These return Win32 errors for the synchronous XAPI file-status adapter.
#if defined(_WIN32)
inline unsigned set_end(int fd, std::int64_t size) {
    if (fd < 0) return ERROR_INVALID_HANDLE;
    if (size < 0) return ERROR_INVALID_PARAMETER;
    const auto handle = reinterpret_cast<HANDLE>(::_get_osfhandle(fd));
    if (handle == INVALID_HANDLE_VALUE) return ERROR_INVALID_HANDLE;
    FILE_END_OF_FILE_INFO info{};
    info.EndOfFile.QuadPart = size;
    return ::SetFileInformationByHandle(handle, FileEndOfFileInfo, &info, sizeof(info))
               ? ERROR_SUCCESS : ::GetLastError();
}

inline unsigned set_allocation_at_end(int fd, std::int64_t size) {
    if (fd < 0) return ERROR_INVALID_HANDLE;
    if (size < 0) return ERROR_INVALID_PARAMETER;
    const auto handle = reinterpret_cast<HANDLE>(::_get_osfhandle(fd));
    if (handle == INVALID_HANDLE_VALUE) return ERROR_INVALID_HANDLE;
    LARGE_INTEGER end{};
    if (!::GetFileSizeEx(handle, &end)) return ::GetLastError();
    if (end.QuadPart != size) return ERROR_INVALID_PARAMETER;
    FILE_ALLOCATION_INFO info{};
    info.AllocationSize.QuadPart = size;
    return ::SetFileInformationByHandle(handle, FileAllocationInfo, &info, sizeof(info))
               ? ERROR_SUCCESS : ::GetLastError();
}
#elif defined(__linux__) || defined(__APPLE__)
namespace detail {

inline unsigned file_error(int error) {
    switch (error) {
    case EBADF: return 6; // ERROR_INVALID_HANDLE
    case EACCES: case EPERM: case EROFS: return 5; // ERROR_ACCESS_DENIED
    case ENOSPC: case EDQUOT: return 112; // ERROR_DISK_FULL
    case EFBIG: case EOVERFLOW: return 223; // ERROR_FILE_TOO_LARGE
    case EINVAL: case EISDIR: case ESPIPE: return 87; // ERROR_INVALID_PARAMETER
    case ENOSYS: case EOPNOTSUPP: return 50; // ERROR_NOT_SUPPORTED
    default: return 1117; // ERROR_IO_DEVICE
    }
}

inline unsigned validate_extent(int fd, std::int64_t size, struct stat &info) {
    if (fd < 0) return 6;
    if (size < 0) return 87;
    if (!std::in_range<off_t>(size)) return 223;
    int flags;
    do { flags = ::fcntl(fd, F_GETFL); } while (flags < 0 && errno == EINTR);
    if (flags < 0) return file_error(errno);
    if (::fstat(fd, &info) < 0) return file_error(errno);
    if (!S_ISREG(info.st_mode)) return 87;
    if ((flags & O_ACCMODE) == O_RDONLY) return 5;
    return 0;
}

} // namespace detail

inline unsigned set_end(int fd, std::int64_t size) {
    struct stat info{};
    if (const auto error = detail::validate_extent(fd, size, info)) return error;
    int result;
    do { result = ::ftruncate(fd, static_cast<off_t>(size)); } while (result < 0 && errno == EINTR);
    return result == 0 ? 0 : detail::file_error(errno);
}

// The original XAPI routine requests the queried position for both file
// information calls. This handles only allocation at that already-set EOF.
inline unsigned set_allocation_at_end(int fd, std::int64_t size) {
    struct stat info{};
    if (const auto error = detail::validate_extent(fd, size, info)) return error;
    if (info.st_size != size) return 87;
    if (size == 0) return 0;
    int result;
#if defined(__linux__)
    do {
        result = ::fallocate(fd, FALLOC_FL_KEEP_SIZE, 0, static_cast<off_t>(size));
    } while (result < 0 && errno == EINTR);
#else
    // Darwin's allocation primitive extends the existing physical length.
    // st_blocks expresses the current allocation in units of 512 bytes.
    constexpr std::uint64_t unit = 512;
    const auto covered = static_cast<std::uint64_t>(info.st_blocks);
    if (covered >= (static_cast<std::uint64_t>(size) + unit - 1) / unit) return 0;
    fstore_t request{F_ALLOCATEALL, F_PEOFPOSMODE, 0,
                     static_cast<off_t>(static_cast<std::uint64_t>(size) - covered * unit), 0};
    do { result = ::fcntl(fd, F_PREALLOCATE, &request); } while (result < 0 && errno == EINTR);
#endif
    return result == 0 ? 0 : detail::file_error(errno);
}
#endif

} // namespace halo2::native_crt_file_extent
