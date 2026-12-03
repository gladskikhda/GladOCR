/*
 * macOS dev-build launcher.
 *
 * The build output "gladocr" is this launcher; the application binary itself
 * sits beside it as "gladocr.real". The launcher drops DYLD_FRAMEWORK_PATH and
 * DYLD_LIBRARY_PATH and execs the real binary, so the process loads exactly
 * the Qt the binary was linked against (its own LC_RPATH).
 *
 * It must be a Mach-O executable, not a shell script: Qt Creator launches the
 * app through "disclaim", and a process started that way may not exec an
 * interpreted file — a script wrapper dies with "Operation not permitted"
 * (exit 126) before the app ever starts.
 */
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mach-o/dyld.h>
#include <string>
#include <unistd.h>

#ifndef PATH_MAX
#define PATH_MAX 1024
#endif

namespace {

std::string directoryOf(const std::string &path)
{
    const std::size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

bool isExecutableFile(const std::string &path)
{
    return ::access(path.c_str(), X_OK) == 0;
}

}  // namespace

int main(int argc, char **argv)
{
    char self[PATH_MAX];
    uint32_t size = sizeof(self);
    if (_NSGetExecutablePath(self, &size) != 0) {
        std::fprintf(stderr, "gladocr-launcher: cannot resolve the launcher path\n");
        return 126;
    }

    char resolved[PATH_MAX];
    const std::string own = ::realpath(self, resolved) ? resolved : self;

    std::string real = directoryOf(own) + "/gladocr.real";
    if (!isExecutableFile(real)) {
        // The launcher may have been reached through a symlink; the real binary
        // then sits next to the link, not next to its target.
        const std::string beside = directoryOf(self) + "/gladocr.real";
        if (isExecutableFile(beside))
            real = beside;
    }

    ::unsetenv("DYLD_FRAMEWORK_PATH");
    ::unsetenv("DYLD_LIBRARY_PATH");

    char **args = static_cast<char **>(std::calloc(static_cast<size_t>(argc) + 1, sizeof *args));
    if (!args) {
        std::fprintf(stderr, "gladocr-launcher: out of memory\n");
        return 126;
    }
    args[0] = const_cast<char *>(real.c_str());
    for (int i = 1; i < argc; ++i)
        args[i] = argv[i];

    ::execv(real.c_str(), args);

    std::fprintf(stderr, "gladocr-launcher: cannot run %s: %s\n", real.c_str(), std::strerror(errno));
    std::free(args);
    return 126;
}
