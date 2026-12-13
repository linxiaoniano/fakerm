#include "docker_shell.hpp"

#include "embedded_images.hpp"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <vector>

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace
{
bool decode_base64(const char *input, std::size_t length, std::vector<unsigned char> &output)
{
    static constexpr signed char invalid = -1;
    static constexpr signed char table[256] = {
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 62, -1, -1, -1, 63,
        52, 53, 54, 55, 56, 57, 58, 59, 60, 61, -1, -1, -1, -2, -1, -1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14,
        15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, -1, -1, -1, -1, -1,
        -1, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
        41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    };

    output.clear();
    output.reserve(length * 3 / 4);
    unsigned int accumulator = 0;
    int bits = 0;
    for (std::size_t i = 0; i < length; ++i)
    {
        const auto value = table[static_cast<unsigned char>(input[i])];
        if (value == -2)
            break;
        if (value == invalid)
            return false;
        accumulator = (accumulator << 6) | static_cast<unsigned char>(value);
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            output.push_back(static_cast<unsigned char>((accumulator >> bits) & 0xff));
        }
    }
    return true;
}

int wait_for(pid_t child)
{
    int status = 0;
    while (waitpid(child, &status, 0) < 0)
    {
        if (errno == EINTR)
            continue;
        std::perror("waitpid");
        return 1;
    }
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return 1;
}

pid_t spawn_docker(char *const argv[], int input_fd, int extra_fd = -1)
{
    const pid_t child = fork();
    if (child != 0)
        return child;

    if (input_fd >= 0)
    {
        if (dup2(input_fd, STDIN_FILENO) < 0)
        {
            std::perror("dup2");
            _exit(126);
        }
        close(input_fd);
    }
    if (extra_fd >= 0 && extra_fd != input_fd)
        close(extra_fd);
    std::signal(SIGPIPE, SIG_DFL);
    if (getuid() == geteuid() && geteuid() != 0)
        execvp("docker", argv);
    static constexpr const char *candidates[] = {
        "/usr/bin/docker",
        "/usr/local/bin/docker",
        "/opt/homebrew/bin/docker",
        "/opt/local/bin/docker",
        "/snap/bin/docker",
        "/Applications/Docker.app/Contents/Resources/bin/docker",
    };
    for (const char *candidate : candidates)
        execv(candidate, argv);
    std::fprintf(stderr, "Cannot start Docker CLI: %s\n", std::strerror(errno));
    _exit(127);
}

int load_archive(const char *base64, std::size_t length)
{
    std::vector<unsigned char> archive;
    if (!decode_base64(base64, length, archive))
    {
        std::fprintf(stderr, "Embedded Docker image data is invalid.\n");
        return 1;
    }

    int pipe_fds[2];
    if (pipe(pipe_fds) != 0)
    {
        std::perror("pipe");
        return 1;
    }
    for (const int fd : pipe_fds)
    {
        const int flags = fcntl(fd, F_GETFD);
        if (flags < 0 || fcntl(fd, F_SETFD, flags | FD_CLOEXEC) < 0)
        {
            const int error = errno;
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            errno = error;
            std::perror("fcntl");
            return 1;
        }
    }

    char *const argv[] = {const_cast<char *>("docker"), const_cast<char *>("load"), nullptr};
    const pid_t child = spawn_docker(argv, pipe_fds[0], pipe_fds[1]);
    close(pipe_fds[0]);
    if (child < 0)
    {
        close(pipe_fds[1]);
        std::perror("fork");
        return 1;
    }

    const auto old_sigpipe = std::signal(SIGPIPE, SIG_IGN);
    std::size_t offset = 0;
    int write_error = 0;
    while (offset < archive.size())
    {
        const ssize_t count = write(pipe_fds[1], archive.data() + offset, archive.size() - offset);
        if (count > 0)
        {
            offset += static_cast<std::size_t>(count);
            continue;
        }
        if (count < 0 && errno == EINTR)
            continue;
        write_error = count == 0 ? EIO : errno;
        break;
    }
    close(pipe_fds[1]);
    std::signal(SIGPIPE, old_sigpipe);

    const int status = wait_for(child);
    if (write_error != 0)
    {
        std::fprintf(stderr, "Could not stream embedded image to Docker: %s\n", std::strerror(write_error));
        return status == 0 ? 1 : status;
    }
    if (status != 0)
    {
        std::fprintf(stderr, "Docker could not load the embedded image. Check Docker daemon access.\n");
        return status;
    }
    return 0;
}

int run_container(const char *image)
{
    std::vector<char *> argv;
    const auto add = [&argv](const char *value) { argv.push_back(const_cast<char *>(value)); };
    add("docker");
    add("run");
    add("--rm");
    add("--interactive");
    if (isatty(STDIN_FILENO) && isatty(STDOUT_FILENO))
        add("--tty");
    add("--network");
    add("none");
    add("--read-only");
    add("--cap-drop");
    add("ALL");
    add("--security-opt");
    add("no-new-privileges");
    add("--pids-limit");
    add("16");
    add("--memory");
    add("128m");
    add("--cpus");
    add("1");
    add("--user");
    add("65534:65534");
    add("--workdir");
    add("/");
    add("--entrypoint");
    add("/bin/bash");
    add(image);
    add("--noprofile");
    add("--norc");
    if (isatty(STDIN_FILENO) && isatty(STDOUT_FILENO))
        add("-i");
    else
        add("-s");
    argv.push_back(nullptr);

    const pid_t child = spawn_docker(argv.data(), -1);
    if (child < 0)
    {
        std::perror("fork");
        return 1;
    }
    return wait_for(child);
}
} // namespace

int run_embedded_docker_bash()
{
    const char *image;
    const char *base64;
    std::size_t length;
#if defined(__aarch64__) || defined(__arm64__)
    image = "bash-only-demo:arm64";
    base64 = embedded_images::arm64_base64;
    length = embedded_images::arm64_size;
#elif defined(__x86_64__) || defined(_M_X64)
    image = "bash-only-demo:amd64";
    base64 = embedded_images::amd64_base64;
    length = embedded_images::amd64_size;
#else
    std::fprintf(stderr, "Embedded Bash container supports Linux amd64 and arm64 only.\n");
    return 2;
#endif

    std::fprintf(stderr,
                 "Launching the embedded Bash-only Docker container (%s).\n"
                 "It has no host bind mounts or network and runs as UID 65534. Docker supplies standard runtime mounts.\n"
                 "Docker daemon access is required and is highly privileged. The image remains in Docker's local cache; loading may update its tag.\n",
                 image);
    const int load_status = load_archive(base64, length);
    if (load_status != 0)
        return load_status;
    return run_container(image);
}
