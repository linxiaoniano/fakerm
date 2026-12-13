#include "fake_shells.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
struct Node
{
    bool directory = false;
    std::string contents;
};

class MiniRoot
{
public:
    MiniRoot()
    {
        directories_ = {"/", "/bin", "/dev", "/etc", "/home", "/home/guest", "/lib",
                        "/proc", "/root", "/sbin", "/tmp", "/usr", "/usr/bin", "/usr/sbin",
                        "/var", "/var/log"};
        for (const auto &directory : directories_)
            nodes_[directory] = {true, {}};

        add_file("/etc/hostname", "mini\n");
        add_file("/etc/issue", "Mini Linux 1.0 \\n \\l\n");
        add_file("/etc/os-release", "NAME=\"Mini Linux\"\nID=minilinux\nVERSION_ID=\"1.0\"\n");
        add_file("/etc/passwd", "root:x:0:0:root:/root:/bin/bash\nguest:x:1000:1000:Guest:/home/guest:/bin/sh\n");
        add_file("/etc/group", "root:x:0:\nguest:x:1000:\n");
        add_file("/etc/profile", "# Mini rootfs profile\nexport PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin\n");
        add_file("/etc/hosts", "127.0.0.1 localhost\n127.0.1.1 mini\n");
        add_file("/etc/resolv.conf", "nameserver 127.0.0.53\noptions edns0\n");
        add_file("/etc/fstab", "/dev/rootfs / ext4 defaults 0 1\n");
        add_file("/root/.profile", "# Welcome to the mini rootfs.\n");
        add_file("/root/.bashrc", "# ~/.bashrc: executed by bash(1) for non-login shells.\nexport PS1='\\u@\\h:\\w# '\n");
        add_file("/home/guest/README", "This is an in-memory miniature root filesystem.\nNo host files or commands are accessible here.\n");
        add_file("/var/log/boot.log", "[  OK  ] Started mini rootfs.\n[  OK  ] Reached target Multi-User System.\n");
        add_file("/proc/version", "Linux version 6.1.0-mini (builder@localhost) #1 SMP x86_64 GNU/Linux\n");
        add_file("/proc/cpuinfo", "processor : 0\nvendor_id : GenuineIntel\nmodel name : Mini Virtual CPU\nflags : fpu tsc sse sse2\n");
        add_file("/proc/meminfo", "MemTotal:        1048576 kB\nMemFree:          917504 kB\nMemAvailable:     917504 kB\n");
        add_file("/proc/mounts", "/dev/rootfs / ext4 rw,relatime 0 0\nproc /proc proc rw,nosuid,nodev,noexec,relatime 0 0\n");
        for (const char *device : {"console", "null", "random", "tty", "zero"})
            add_file(std::string("/dev/") + device, {});
        for (const char *name : {"sh", "bash", "zsh", "cat", "cd", "cp", "echo", "env", "grep", "head", "hostname", "id", "ls", "mkdir", "mv", "pwd", "rm", "rmdir", "touch", "uname", "wc", "which"})
            add_file(std::string("/bin/") + name, "[mini builtin]\n");
    }

    static MiniRoot &instance()
    {
        static MiniRoot root;
        return root;
    }

    static std::string normalize(const std::string &cwd, std::string path)
    {
        if (path.empty())
            path = cwd;
        if (path == "~")
            path = "/root";
        else if (path.rfind("~/", 0) == 0)
            path = "/root/" + path.substr(2);
        if (path.front() != '/')
            path = cwd + "/" + path;

        std::vector<std::string> components;
        std::istringstream input(path);
        std::string part;
        while (std::getline(input, part, '/'))
        {
            if (part.empty() || part == ".")
                continue;
            if (part == "..")
            {
                if (!components.empty())
                    components.pop_back();
                continue;
            }
            components.push_back(part);
        }

        std::string result;
        for (const auto &component : components)
            result += "/" + component;
        return result.empty() ? "/" : result;
    }

    bool exists(const std::string &path) const { return nodes_.contains(path); }
    bool is_directory(const std::string &path) const
    {
        auto it = nodes_.find(path);
        return it != nodes_.end() && it->second.directory;
    }
    const Node *get(const std::string &path) const
    {
        auto it = nodes_.find(path);
        return it == nodes_.end() ? nullptr : &it->second;
    }

    std::vector<std::string> children(const std::string &directory) const
    {
        std::vector<std::string> result;
        const std::string prefix = directory == "/" ? "/" : directory + "/";
        for (const auto &[path, node] : nodes_)
        {
            (void)node;
            if (path == directory || path.rfind(prefix, 0) != 0)
                continue;
            const std::string remainder = path.substr(prefix.size());
            if (remainder.find('/') == std::string::npos)
                result.push_back(remainder);
        }
        return result;
    }

    const std::map<std::string, Node> &nodes_for_find() const { return nodes_; }

    bool make_directory(const std::string &path, bool parents)
    {
        if (path == "/")
            return true;
        if (exists(path))
            return is_directory(path);
        const auto parent = parent_path(path);
        if (!is_directory(parent))
        {
            if (!parents || !make_directory(parent, true))
                return false;
        }
        nodes_[path] = {true, {}};
        return true;
    }

    bool touch(const std::string &path)
    {
        auto it = nodes_.find(path);
        if (it != nodes_.end())
            return !it->second.directory;
        if (!is_directory(parent_path(path)))
            return false;
        nodes_[path] = {false, {}};
        return true;
    }

    bool write_file(const std::string &path, const std::string &contents, bool append)
    {
        if (!exists(path) && !touch(path))
            return false;
        auto it = nodes_.find(path);
        if (it == nodes_.end() || it->second.directory)
            return false;
        if (append)
            it->second.contents += contents;
        else
            it->second.contents = contents;
        return true;
    }

    bool remove(const std::string &path, bool recursive)
    {
        if (path == "/" || !exists(path))
            return false;
        if (is_directory(path))
        {
            const auto descendants = children(path);
            if (!recursive && !descendants.empty())
                return false;
            if (recursive)
            {
                for (const auto &child : descendants)
                    remove(path == "/" ? "/" + child : path + "/" + child, true);
            }
        }
        nodes_.erase(path);
        return true;
    }

    static std::string parent_path(const std::string &path)
    {
        if (path == "/")
            return "/";
        const auto slash = path.find_last_of('/');
        return slash == 0 ? "/" : path.substr(0, slash);
    }

    static std::string basename(const std::string &path)
    {
        if (path == "/")
            return "/";
        return path.substr(path.find_last_of('/') + 1);
    }

private:
    void add_file(const std::string &path, const std::string &contents)
    {
        nodes_[path] = {false, contents};
    }

    std::map<std::string, Node> nodes_;
    std::vector<std::string> directories_;
};

std::vector<std::string> tokenize(const std::string &line, bool &valid)
{
    std::vector<std::string> tokens;
    std::string token;
    char quote = 0;
    bool escaped = false;
    bool started = false;
    valid = true;

    for (char ch : line)
    {
        if (escaped)
        {
            token.push_back(ch);
            escaped = false;
            started = true;
        }
        else if (ch == '\\' && quote != '\'')
        {
            escaped = true;
            started = true;
        }
        else if (quote != 0)
        {
            if (ch == quote)
                quote = 0;
            else
                token.push_back(ch);
            started = true;
        }
        else if (ch == '\'' || ch == '"')
        {
            quote = ch;
            started = true;
        }
        else if (ch == '>')
        {
            if (started)
            {
                tokens.push_back(token);
                token.clear();
                started = false;
            }
            if (!tokens.empty() && tokens.back() == ">")
                tokens.back() = ">>";
            else
                tokens.emplace_back(">");
        }
        else if (std::isspace(static_cast<unsigned char>(ch)))
        {
            if (started)
            {
                tokens.push_back(token);
                token.clear();
                started = false;
            }
        }
        else
        {
            token.push_back(ch);
            started = true;
        }
    }

    if (escaped)
        token.push_back('\\');
    if (quote != 0)
    {
        valid = false;
        return {};
    }
    if (started)
        tokens.push_back(token);
    return tokens;
}

std::vector<std::string> split_commands(const std::string &line)
{
    std::vector<std::string> result;
    std::string command;
    char quote = 0;
    bool escaped = false;
    for (char ch : line)
    {
        if (escaped)
        {
            command.push_back(ch);
            escaped = false;
        }
        else if (ch == '\\' && quote != '\'')
        {
            command.push_back(ch);
            escaped = true;
        }
        else if (quote != 0)
        {
            command.push_back(ch);
            if (ch == quote)
                quote = 0;
        }
        else if (ch == '\'' || ch == '"')
        {
            quote = ch;
            command.push_back(ch);
        }
        else if (ch == ';')
        {
            result.push_back(command);
            command.clear();
        }
        else
            command.push_back(ch);
    }
    result.push_back(command);
    return result;
}

class MiniShell
{
public:
    MiniShell()
    {
        environment_ = {{"HOME", "/root"}, {"HOSTNAME", "mini"}, {"PATH", "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"},
                        {"PS1", "\\u@\\h:\\w# "}, {"PWD", "/"}, {"SHELL", "/bin/bash"}, {"TERM", "xterm-256color"}, {"USER", "root"}};
    }

    void loop()
    {
        std::cout << "Mini rootfs shell (virtual; commands cannot access the host). Type 'help'.\n";
        std::string line;
        while (true)
        {
            print_prompt();
            if (!std::getline(std::cin, line))
                break;
            history_.push_back(line);
            for (const auto &command : split_commands(line))
            {
                bool valid = false;
                auto args = tokenize(command, valid);
                if (!valid)
                {
                    std::cerr << "bash: syntax error: unmatched quote\n";
                    continue;
                }
                if (args.empty())
                    continue;

                std::size_t redirect = args.size();
                for (std::size_t i = 0; i < args.size(); ++i)
                {
                    if (args[i] == ">" || args[i] == ">>")
                    {
                        redirect = i;
                        break;
                    }
                }
                if (redirect == args.size())
                {
                    if (!execute(args))
                        return;
                    continue;
                }
                if (redirect == 0 || redirect + 2 != args.size())
                {
                    std::cerr << "bash: syntax error near unexpected token '>'\n";
                    continue;
                }

                const bool append = args[redirect] == ">>";
                const std::string destination = args[redirect + 1];
                args.resize(redirect);
                std::ostringstream captured;
                std::cout.flush();
                auto *original_buffer = std::cout.rdbuf(captured.rdbuf());
                const bool keep_running = execute(args);
                std::cout.flush();
                std::cout.rdbuf(original_buffer);
                if (!MiniRoot::instance().write_file(resolve(destination), captured.str(), append))
                    std::cerr << "bash: " << destination << ": No such file or directory\n";
                if (!keep_running)
                    return;
            }
        }
        std::cout << '\n';
    }

private:
    void print_prompt() const
    {
        const auto host = environment_.at("HOSTNAME");
        const auto shown_path = cwd_ == environment_.at("HOME") ? "~" : cwd_;
        std::cerr << environment_.at("USER") << '@' << host << ':' << shown_path << "# ";
        std::cerr.flush();
    }

    std::string resolve(const std::string &path) const { return MiniRoot::normalize(cwd_, path); }

    bool execute(const std::vector<std::string> &args)
    {
        const std::string &cmd = args[0];
        auto &root = MiniRoot::instance();

        if (cmd == "exit" || cmd == "logout")
            return false;
        if (cmd == "wtf")
        {
            std::cout << "just a joke.\n";
            return false;
        }
        if (cmd == "help")
        {
            std::cout << "Mini shell builtins: cd pwd ls cat echo printf touch mkdir rm rmdir cp mv "
                         "head wc grep find whoami id uname hostname env export unset which clear history ps df free mount.\n"
                         "Only the embedded in-memory rootfs is affected; other commands are not executed.\n";
            return true;
        }
        if (cmd == "pwd")
        {
            std::cout << cwd_ << '\n';
            return true;
        }
        if (cmd == "cd")
        {
            const std::string target = args.size() > 1 ? args[1] : environment_.at("HOME");
            const auto path = resolve(target);
            if (!root.is_directory(path))
            {
                std::cerr << "bash: cd: " << target << ": No such file or directory\n";
                return true;
            }
            cwd_ = path;
            environment_["PWD"] = cwd_;
            return true;
        }
        if (cmd == "ls" || cmd == "ll" || cmd == "la")
            return command_ls(args);
        if (cmd == "cat")
            return command_cat(args);
        if (cmd == "echo" || cmd == "printf")
            return command_echo(args, cmd == "printf");
        if (cmd == "touch")
            return command_touch(args);
        if (cmd == "mkdir")
            return command_mkdir(args);
        if (cmd == "rm")
            return command_rm(args);
        if (cmd == "rmdir")
            return command_rmdir(args);
        if (cmd == "cp" || cmd == "mv")
            return command_copy_move(args, cmd == "mv");
        if (cmd == "whoami")
        {
            std::cout << environment_.at("USER") << '\n';
            return true;
        }
        if (cmd == "id")
        {
            std::cout << "uid=0(root) gid=0(root) groups=0(root)\n";
            return true;
        }
        if (cmd == "hostname")
        {
            std::cout << environment_.at("HOSTNAME") << '\n';
            return true;
        }
        if (cmd == "uname")
        {
            if (args.size() > 1 && args[1] == "-a")
                std::cout << "Linux mini 6.1.0-mini #1 SMP x86_64 GNU/Linux\n";
            else
                std::cout << "Linux\n";
            return true;
        }
        if (cmd == "env" || cmd == "printenv")
        {
            for (const auto &[name, value] : environment_)
                std::cout << name << '=' << value << '\n';
            return true;
        }
        if (cmd == "export")
            return command_export(args);
        if (cmd == "unset")
        {
            if (args.size() > 1)
                environment_.erase(args[1]);
            return true;
        }
        if (cmd == "which" || cmd == "command")
        {
            const std::string name = args.size() > 1 ? args.back() : std::string{};
            if (is_builtin(name))
                std::cout << "/usr/bin/" << name << '\n';
            else
                std::cerr << name << " not found\n";
            return true;
        }
        if (cmd == "clear")
        {
            std::cout << "\033[H\033[J";
            return true;
        }
        if (cmd == "history")
        {
            for (std::size_t i = 0; i < history_.size(); ++i)
                std::cout << "  " << i + 1 << "  " << history_[i] << '\n';
            return true;
        }
        if (cmd == "head")
            return command_head(args);
        if (cmd == "wc")
            return command_wc(args);
        if (cmd == "grep")
            return command_grep(args);
        if (cmd == "find")
            return command_find(args);
        if (cmd == "ps")
        {
            std::cout << "  PID TTY          TIME CMD\n    1 ??         0:00.01 /sbin/init\n    7 ttys000    0:00.00 /bin/bash\n   11 ttys000    0:00.00 ps\n";
            return true;
        }
        if (cmd == "df")
        {
            std::cout << "Filesystem     1K-blocks  Used Available Use% Mounted on\n/dev/rootfs       262144  32768    229376  13% /\n";
            return true;
        }
        if (cmd == "free")
        {
            std::cout << "              total        used        free      shared  buff/cache   available\nMem:         1048576      131072      917504           0           0      917504\nSwap:              0           0           0\n";
            return true;
        }
        if (cmd == "mount")
        {
            std::cout << "/dev/rootfs on / type mini (rw,relatime)\nproc on /proc type proc (simulated)\n";
            return true;
        }
        if (cmd == "date")
        {
            std::cout << "Thu Jan  1 00:00:00 UTC 1970\n";
            return true;
        }
        if (cmd == "true")
            return true;
        if (cmd == "false")
            return true;
        if (cmd == "alias")
        {
            std::cout << "bash: alias: no aliases defined\n";
            return true;
        }

        if (cmd == "bash" || cmd == "sh" || cmd == "zsh")
        {
            std::cout << "Starting nested virtual shell; type 'exit' to return.\n";
            MiniShell nested;
            nested.cwd_ = cwd_;
            nested.environment_ = environment_;
            nested.loop();
            return true;
        }

        std::cerr << cmd << ": command not found\n";
        return true;
    }

    static bool is_builtin(const std::string &name)
    {
        static const std::vector<std::string> builtins = {"bash", "cat", "cd", "clear", "cp", "echo", "env", "find", "grep", "head", "history", "hostname", "id", "ls", "mkdir", "mount", "mv", "ps", "pwd", "rm", "rmdir", "touch", "uname", "wc", "whoami"};
        return std::find(builtins.begin(), builtins.end(), name) != builtins.end();
    }

    bool command_ls(const std::vector<std::string> &args)
    {
        bool all = args[0] == "la";
        bool long_format = args[0] == "ll";
        std::string target = ".";
        for (std::size_t i = 1; i < args.size(); ++i)
        {
            if (args[i].size() > 1 && args[i][0] == '-')
            {
                all = all || args[i].find('a') != std::string::npos;
                long_format = long_format || args[i].find('l') != std::string::npos;
            }
            else
                target = args[i];
        }
        auto &root = MiniRoot::instance();
        const auto path = resolve(target);
        if (!root.exists(path))
        {
            std::cerr << "ls: cannot access '" << target << "': No such file or directory\n";
            return true;
        }
        if (!root.is_directory(path))
        {
            std::cout << MiniRoot::basename(path) << '\n';
            return true;
        }
        auto names = root.children(path);
        if (all)
        {
            names.insert(names.begin(), {".", ".."});
        }
        if (long_format)
        {
            std::cout << "total " << names.size() * 4 << '\n';
            for (const auto &name : names)
            {
                if (name == "." || name == "..")
                {
                    std::cout << "drwxr-xr-x  " << (name == "." ? 2 : 1) << " root root 4096 Jan  1 00:00 " << name << '\n';
                    continue;
                }
                const auto *node = root.get(path == "/" ? "/" + name : path + "/" + name);
                const auto permissions = node && node->directory ? "drwxr-xr-x" : "-rw-r--r--";
                const std::size_t size = node && !node->directory ? node->contents.size() : 4096;
                std::cout << permissions << "  " << (node && node->directory ? 2 : 1) << " root root " << size << " Jan  1 00:00 " << name << '\n';
            }
        }
        else
        {
            for (const auto &name : names)
                std::cout << name << "  ";
            if (!names.empty())
                std::cout << '\n';
        }
        return true;
    }

    bool command_cat(const std::vector<std::string> &args)
    {
        if (args.size() == 1)
        {
            std::cerr << "cat: missing operand\n";
            return true;
        }
        for (std::size_t i = 1; i < args.size(); ++i)
        {
            const auto path = resolve(args[i]);
            const auto *node = MiniRoot::instance().get(path);
            if (!node)
                std::cerr << "cat: " << args[i] << ": No such file or directory\n";
            else if (node->directory)
                std::cerr << "cat: " << args[i] << ": Is a directory\n";
            else
                std::cout << node->contents;
        }
        return true;
    }

    bool command_echo(const std::vector<std::string> &args, bool printf_mode)
    {
        bool newline = true;
        std::size_t start = 1;
        if (!printf_mode && start < args.size() && args[start] == "-n")
        {
            newline = false;
            ++start;
        }
        for (std::size_t i = start; i < args.size(); ++i)
        {
            if (i != start)
                std::cout << ' ';
            std::cout << args[i];
        }
        if (newline)
            std::cout << '\n';
        return true;
    }

    bool command_touch(const std::vector<std::string> &args)
    {
        if (args.size() < 2)
        {
            std::cerr << "touch: missing file operand\n";
            return true;
        }
        for (std::size_t i = 1; i < args.size(); ++i)
        {
            const auto path = resolve(args[i]);
            if (!MiniRoot::instance().touch(path))
                std::cerr << "touch: cannot touch '" << args[i] << "': No such file or directory\n";
        }
        return true;
    }

    bool command_mkdir(const std::vector<std::string> &args)
    {
        bool parents = false;
        std::vector<std::string> targets;
        for (std::size_t i = 1; i < args.size(); ++i)
        {
            if (args[i] == "-p")
                parents = true;
            else if (args[i].size() > 1 && args[i][0] == '-')
                continue;
            else
                targets.push_back(args[i]);
        }
        if (targets.empty())
        {
            std::cerr << "mkdir: missing operand\n";
            return true;
        }
        for (const auto &target : targets)
        {
            const auto path = resolve(target);
                if (MiniRoot::instance().exists(path))
                {
                    if (!(parents && MiniRoot::instance().is_directory(path)))
                        std::cerr << "mkdir: cannot create directory '" << target << "': File exists\n";
                }
                else if (!MiniRoot::instance().make_directory(path, parents))
                    std::cerr << "mkdir: cannot create directory '" << target << "': File exists or parent is missing\n";
        }
        return true;
    }

    bool command_rm(const std::vector<std::string> &args)
    {
        bool recursive = false;
        bool force = false;
        std::vector<std::string> targets;
        for (std::size_t i = 1; i < args.size(); ++i)
        {
            if (args[i].size() > 1 && args[i][0] == '-')
            {
                recursive = recursive || args[i].find('r') != std::string::npos || args[i].find('R') != std::string::npos;
                force = force || args[i].find('f') != std::string::npos;
            }
            else
                targets.push_back(args[i]);
        }
        if (targets.empty() && !force)
        {
            std::cerr << "rm: missing operand\n";
            return true;
        }
        for (const auto &target : targets)
        {
            const auto path = resolve(target);
            const auto *node = MiniRoot::instance().get(path);
            if (!node)
            {
                if (!force)
                    std::cerr << "rm: cannot remove '" << target << "': No such file or directory\n";
                continue;
            }
            if (node->directory && !recursive)
            {
                std::cerr << "rm: cannot remove '" << target << "': Is a directory\n";
                continue;
            }
            if (!MiniRoot::instance().remove(path, recursive))
                std::cerr << "rm: cannot remove '" << target << "': Directory not empty\n";
        }
        return true;
    }

    bool command_rmdir(const std::vector<std::string> &args)
    {
        if (args.size() < 2)
        {
            std::cerr << "rmdir: missing operand\n";
            return true;
        }
        for (std::size_t i = 1; i < args.size(); ++i)
        {
            const auto path = resolve(args[i]);
            if (!MiniRoot::instance().is_directory(path) || !MiniRoot::instance().remove(path, false))
                std::cerr << "rmdir: failed to remove '" << args[i] << "': Directory not empty or unavailable\n";
        }
        return true;
    }

    bool command_copy_move(const std::vector<std::string> &args, bool move)
    {
        if (args.size() != 3)
        {
            std::cerr << (move ? "mv" : "cp") << ": expected one source and one destination\n";
            return true;
        }
        auto &root = MiniRoot::instance();
        const auto source = resolve(args[1]);
        auto destination = resolve(args[2]);
        if (source == destination)
            return true;
        const auto *node = root.get(source);
        if (!node || node->directory)
        {
            std::cerr << (move ? "mv" : "cp") << ": cannot stat '" << args[1] << "': No such file or directory\n";
            return true;
        }
        if (root.is_directory(destination))
            destination = MiniRoot::normalize(destination, MiniRoot::basename(source));
        if (!root.write_file(destination, node->contents, false))
            std::cerr << (move ? "mv" : "cp") << ": cannot create '" << args[2] << "': No such file or directory\n";
        else if (move)
            root.remove(source, false);
        return true;
    }

    bool command_export(const std::vector<std::string> &args)
    {
        if (args.size() == 1)
        {
            for (const auto &[name, value] : environment_)
                std::cout << "declare -x " << name << "=\"" << value << "\"\n";
            return true;
        }
        for (std::size_t i = 1; i < args.size(); ++i)
        {
            const auto equal = args[i].find('=');
            if (equal == std::string::npos)
                environment_.try_emplace(args[i], "");
            else
                environment_[args[i].substr(0, equal)] = args[i].substr(equal + 1);
        }
        return true;
    }

    bool command_head(const std::vector<std::string> &args)
    {
        if (args.size() < 2)
        {
            std::cerr << "head: missing file operand\n";
            return true;
        }
        std::size_t count = 10;
        std::size_t index = 1;
        if (args.size() > 3 && args[1] == "-n")
        {
            try { count = std::stoul(args[2]); } catch (...) { count = 10; }
            index = 3;
        }
        const auto *node = MiniRoot::instance().get(resolve(args[index]));
        if (!node || node->directory)
        {
            std::cerr << "head: cannot open '" << args[index] << "' for reading\n";
            return true;
        }
        std::istringstream lines(node->contents);
        std::string line;
        while (count-- && std::getline(lines, line))
            std::cout << line << '\n';
        return true;
    }

    bool command_wc(const std::vector<std::string> &args)
    {
        if (args.size() < 2)
        {
            std::cerr << "wc: missing file operand\n";
            return true;
        }
        for (std::size_t i = 1; i < args.size(); ++i)
        {
            const auto *node = MiniRoot::instance().get(resolve(args[i]));
            if (!node || node->directory)
            {
                std::cerr << "wc: " << args[i] << ": open failed\n";
                continue;
            }
            std::size_t lines = std::count(node->contents.begin(), node->contents.end(), '\n');
            std::istringstream words(node->contents);
            std::size_t word_count = 0;
            std::string word;
            while (words >> word)
                ++word_count;
            std::cout << lines << ' ' << word_count << ' ' << node->contents.size() << ' ' << args[i] << '\n';
        }
        return true;
    }

    bool command_grep(const std::vector<std::string> &args)
    {
        if (args.size() < 3)
        {
            std::cerr << "grep: usage: grep PATTERN FILE\n";
            return true;
        }
        const auto *node = MiniRoot::instance().get(resolve(args.back()));
        if (!node || node->directory)
        {
            std::cerr << "grep: " << args.back() << ": No such file or directory\n";
            return true;
        }
        const std::string pattern = args[args.size() - 2];
        std::istringstream lines(node->contents);
        std::string line;
        std::size_t number = 0;
        while (std::getline(lines, line))
        {
            ++number;
            if (line.find(pattern) != std::string::npos)
            {
                if (std::find(args.begin() + 1, args.end() - 2, "-n") != args.end() - 2)
                    std::cout << number << ':';
                std::cout << line << '\n';
            }
        }
        return true;
    }

    bool command_find(const std::vector<std::string> &args)
    {
        std::string target = ".";
        std::string name_filter;
        for (std::size_t i = 1; i < args.size(); ++i)
        {
            if (args[i] == "-name" && i + 1 < args.size())
                name_filter = args[++i];
            else if (args[i][0] != '-')
                target = args[i];
        }
        const auto path = resolve(target);
        auto &root = MiniRoot::instance();
        if (!root.exists(path))
        {
            std::cerr << "find: '" << target << "': No such file or directory\n";
            return true;
        }
        for (const auto &[entry, node] : root.nodes_for_find())
        {
            (void)node;
            if (entry == path || (entry.size() > path.size() && entry.rfind(path == "/" ? "/" : path + "/", 0) == 0))
            {
                const auto base = MiniRoot::basename(entry);
                if (name_filter.empty() || name_filter == base || (name_filter.front() == '*' && base.size() >= name_filter.size() - 1 && base.substr(base.size() - (name_filter.size() - 1)) == name_filter.substr(1)))
                {
                    if (target == ".")
                    {
                        const auto relative = entry == path ? std::string{} : entry.substr(path == "/" ? 1 : path.size() + 1);
                        std::cout << (relative.empty() ? "." : "./" + relative) << '\n';
                    }
                    else
                        std::cout << entry << '\n';
                }
            }
        }
        return true;
    }

    std::string cwd_ = "/";
    std::map<std::string, std::string> environment_;
    std::vector<std::string> history_;
};
} // namespace

void fake_sh(const std::string &)
{
    MiniShell().loop();
}

void fake_shell() { fake_sh(); }
