// Run one authenticated i386 instruction on physical hardware and print its
// pre-fault and post-fault architectural registers. The child owns only an
// instruction image and a private stack page used by the test.
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <signal.h>
#include <stdexcept>
#include <sys/ptrace.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {
void require(bool value, const char *message) {
    if (!value) throw std::runtime_error(message);
}

void request(__ptrace_request operation, pid_t child, void *packet = nullptr) {
    require(ptrace(operation, child, nullptr, packet) != -1, "Stack probe ptrace request failed");
}
}

int main(int argc, char **argv) try {
    require(argc == 9, "Supply i386 image, original PC, EAX, ECX, ESP, EFLAGS, fault address and fault code");
    const auto word = [&](int index) { return std::uint32_t(std::strtoul(argv[index], nullptr, 0)); };
    const auto pc = word(2);
    const pid_t child = fork();
    require(child >= 0, "Stack probe fork failed");
    if (!child) {
        if (ptrace(PTRACE_TRACEME, 0, nullptr, nullptr) == -1) _exit(111);
        execl(argv[1], argv[1], nullptr);
        _exit(112);
    }
    struct Cleanup {
        pid_t child;
        ~Cleanup() { kill(child, SIGKILL); waitpid(child, nullptr, 0); }
    } cleanup{child};
    int status{};
    require(waitpid(child, &status, 0) == child && WIFSTOPPED(status), "Missing i386 image entry stop");
    request(PTRACE_CONT, child);
    require(waitpid(child, &status, 0) == child && WIFSTOPPED(status) && WSTOPSIG(status) == SIGTRAP,
            "Missing i386 mapped stack stop");
    user_regs_struct gp{};
    request(PTRACE_GETREGS, child, &gp);
    gp.rip = pc;
    gp.rax = word(3);
    gp.rcx = word(4);
    gp.rsp = word(5);
    gp.eflags = word(6);
    request(PTRACE_SETREGS, child, &gp);
    request(PTRACE_SINGLESTEP, child);
    require(waitpid(child, &status, 0) == child && WIFSTOPPED(status) && WSTOPSIG(status) == SIGSEGV,
            "Stack access did not raise actual SIGSEGV");
    request(PTRACE_GETREGS, child, &gp);
    siginfo_t details{};
    request(PTRACE_GETSIGINFO, child, &details);
    require(gp.rip == pc && reinterpret_cast<std::uintptr_t>(details.si_addr) == word(7) && details.si_code == int(word(8)),
            "Stack fault site, address or code differs");
    std::printf("[%u,%u,%u,%u,%u,%d]\n", std::uint32_t(gp.rip), std::uint32_t(gp.rax),
                std::uint32_t(gp.rcx), std::uint32_t(gp.rsp), std::uint32_t(gp.eflags), details.si_code);
    return 0;
} catch (const std::exception &error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
