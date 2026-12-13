#include "fake_shells.hpp"
#include "docker_shell.hpp"

#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace
{
void print_simulated_rm_output()
{
#if _DIRTY_APPLE
    std::puts("rm: cannot remove '/dev/console': Operation not permitted");
    std::puts("rm: cannot remove '/dev/tty': Resource busy");
    std::puts("rm: cannot remove '/System/Library': Operation not permitted");
    std::puts("rm: cannot remove '/Library/Preferences': Operation not permitted");
#else
    std::puts("rm: cannot remove '/dev/console': Device or resource busy");
    std::puts("rm: cannot remove '/dev/null': Operation not permitted");
    std::puts("rm: cannot remove '/proc/1': Operation not permitted");
    std::puts("rm: cannot remove '/sys/kernel': Operation not permitted");
#endif
}
}

int main(int argc, char *argv[])
{
    std::setlocale(LC_ALL, "");

    bool shell_only = false;
    bool package_manager_mode = false;
    bool docker_bash = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string argument(argv[i]);
        if (argument == "--shell")
            shell_only = true;
        else if (argument == "--docker-bash")
            docker_bash = true;
        else if (argument == "--pkg-manager-mode")
            package_manager_mode = true;
        else
        {
            std::fprintf(stderr, "usage: %s [--shell | --docker-bash] [--pkg-manager-mode]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }

    if (docker_bash)
    {
        if (argc != 2)
        {
            std::fprintf(stderr, "--docker-bash cannot be combined with other options.\n");
            return EXIT_FAILURE;
        }
        return run_embedded_docker_bash();
    }

    if (!shell_only)
        print_simulated_rm_output();
    if (!package_manager_mode)
        fake_shell();
    return EXIT_SUCCESS;
}
