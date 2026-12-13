# fakerm

这是一个适合舞台演示的终端模拟器，内置小型、**仅驻留内存**的类 Linux 根文件系统。它不使用 `chroot`，
不读取宿主机目录，也不执行宿主机命令。退出程序后，模拟 shell 中的所有改动都会消失。

## 构建

```shell
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release
```

然后可以在 `./build/fakerm` 找到可执行文件。

可执行文件内嵌了压缩后的 amd64 和 arm64 Bash-only Docker 镜像。在装有 Docker 的 Linux amd64/arm64 主机上，使用显式参数启动：

```shell
./build/fakerm --docker-bash
```

程序会明确提示正在启动容器，将内嵌镜像加载到 Docker 本地镜像缓存，并以无网络、无宿主机 bind mount、只读根文件系统、移除 capabilities、UID 65534 运行。Docker 仍会提供 `/dev`、`/proc` 和容器元数据等标准运行时挂载。需要有权限访问 Docker daemon；Docker socket 权限本身非常高。加载镜像可能更新本地固定 tag。可执行文件会因为内嵌两个架构的镜像而增加约 6 MB（压缩后）。

## 用法

### 直接运行

```shell
./build/fakerm          # 输出几行模拟报错，然后进入虚拟 shell
./build/fakerm --shell  # 直接进入虚拟 shell
```

虚拟 shell 以模拟的 `root` 用户从 `/` 开始，包含 `/bin`、`/etc`、`/home`、`/proc`、`/root`、`/tmp`、`/usr` 和 `/var` 等虚拟目录。
可以试试 `pwd`、`ls -la /`、`cat /etc/os-release`、`mkdir -p /tmp/demo`、`touch /tmp/demo/note`、`find / -name '*.log'`。
运行 `help` 查看支持的命令；其他命令只会显示“command not found”。`rm` 只会修改临时的内存文件树。

## macOS 构建

安装 Xcode Command Line Tools 和 CMake 后，也可以在 macOS 上构建同一个模拟器：

```shell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/fakerm --shell
```

仓库里的 `.deb` 注入工具属于独立的旧功能，运行这个模拟器不需要它。请勿在真实系统上安装修改过的软件包。

## 许可证

The Unlicense
