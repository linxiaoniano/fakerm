#include "fake_shells.hpp"
#include "utils.hpp"

#include <cerrno>
#include <clocale>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <system_error>
#include <unistd.h>

static void visit(const std::string &dir)
{
    DIR *d = opendir(dir.c_str());
    if (d == nullptr) {
#if _DIRTY_APPLE
        std::fprintf(stderr, "rm: cannot remove '%s': %s\n", dir.c_str(), std::strerror(errno));
#endif
        return;
    }

    struct dirent *dir_info;
    while ((dir_info = readdir(d)) != nullptr) {
        const std::string name(dir_info->d_name);
        if (name == "." || name == "..") {
            continue;
        }

        const std::string path = dir + "/" + name;
#if _DIRTY_APPLE
        // /System/Volumes/Data is the mounted data volume; walking it would
        // duplicate the whole filesystem (and may recurse back through firmlinks).
        if (path == "/System/Volumes") {
            continue;
        }
#endif
        if (dir_info->d_type == DT_DIR) {
            ::visit(path);
            continue;
        }

        if (startswith(path, "/dev")) {
            const int error = rand_decision(1) ? EBUSY : EPERM;
            std::fprintf(stderr, "rm: cannot remove '%s': %s\n", path.c_str(), std::strerror(error));
        } else if (startswith(path, "/sys")) {
            std::fprintf(stderr, "rm: cannot remove '%s': %s\n", path.c_str(), std::strerror(EPERM));
        } else if (startswith(path, "/proc")) {
            const int error = rand_decision(3) ? EACCES : EPERM;
            std::fprintf(stderr, "rm: cannot remove '%s': %s\n", path.c_str(), std::strerror(error));
        }
#if _DIRTY_APPLE
        else if (startswith(path, "/System/") || startswith(path, "/Library/") ||
                 startswith(path, "/Applications/") || startswith(path, "/Users/")) {
            std::fprintf(stderr, "rm: cannot remove '%s': %s\n", path.c_str(), std::strerror(EPERM));
        }
#endif
    }
    closedir(d);
}

void sig_handler(int sig)
{
    fake_shell();
}

static void report_lock_error()
{
    std::fprintf(stderr, "cannot read lock file\n");
    std::fprintf(stderr, "please confirm that you are running as root\n");
}

int main(int argc, char *argv[])
{
    if (geteuid() != 0)
    {
        report_lock_error();
        return EXIT_FAILURE;
    }

    std::setlocale(LC_ALL, "");

    bool enter_shell = true;
    std::srand((unsigned int)std::time(NULL));
    std::signal(SIGINT, sig_handler);
    struct sigaction sa {};
    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGTSTP, &sa, NULL);
    try
    {
        if (argc > 1)
        {
            if (std::string(argv[1]) == "--pkg-manager-mode")
            {
                enter_shell = false;
            }
        }

        usleep(randint(5000, 10000));
        visit("/dev");
        sleep(2);
#if _DIRTY_APPLE
        visit("/System");
        visit("/Library");
        visit("/Applications");
        visit("/Users");
#else
        visit("/proc");
        sleep(3);
        visit("/sys");
#endif

        if (enter_shell)
        {
            fake_shell();
        }

        return EXIT_SUCCESS;
    }
    catch (const std::system_error &e)
    {
        std::string msg = "error: " + std::string(e.what()) + ": " + e.code().message();
        std::fprintf(stderr, "%s\n", msg.c_str());
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "error: %s\n", e.what());
    }
    catch (...)
    {
        std::fprintf(stderr, "error: unknown error\n");
    }

    return EXIT_FAILURE;
}
