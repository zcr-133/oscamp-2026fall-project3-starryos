# GitHub / 上游可用材料调研（ROS2 与推理两侧）

> 2026-11-30。目的：在「容器里没有 ROS2、没有交叉 gcc」的前提下，找出现成可用的上游材料，避免从零交叉编译。
> 每条都写明**它解决什么**、**对我们的用法**、**已核实程度**。

## 结论先行

| 问题 | 现成方案 | 已核实程度 |
|---|---|---|
| 1A 的 ROS2 节点怎么编到 riscv64 | **ZigROS**（zig build 编整条 rcl/rclcpp + CycloneDDS，静态单文件，zig 自带 musl 与 libc 头，`riscv64-linux-musl` 是标准 target）| **已实测成功**（2026-11-30，见下方 §1.1） |
| 1A 的备选（Rust/C 侧） | **nano-ros**（no_std ROS2 client，Rust 为主，C/C++ API，Linux host + CycloneDDS 已经 CI 验证）| 未实测 |
| 1C 的轻量中间件 | **micro-ROS / Micro-XRCE-DDS**（rcl + rmw_microxrcedds，UDP/串口，静态内存池）| 未实测 |
| 方向二的推理引擎 | **sherpa-onnx riscv64 预编译包里的 `libonnxruntime.so.1.14.1`**（13 MB，RV64+RVC、双精度 ABI，自带 glibc loader）| **已下载核实依赖** |
| 方向二的轻量替代 | **ncnn**（官方 `linux-riscv64` CI workflow + toolchain 文件）| 未实测 |

## 一、ROS2 侧

### 1. zig-robotics/zigros（首选）

- 仓库：https://github.com/zig-robotics/zigros
- 做什么：用 zig build 编**整条 rcl / rclcpp 栈**，目标就是静态、单可执行文件、边缘部署。把 ROS2 伪装成一个库，`build.zig.zon` 加依赖即可，不需要 colcon / rosdep / docker。
- 支撑 rcl 与 rclcpp 应用（含 C / C++ 接口代码生成）；只支持 `rmw_cyclonedds_cpp` 与 `rcl_logging_spdlog`，静态构建下只允许单 typesupport；运行时不需要 python，构建期需要（empy 生成代码）。
- 对我们的用法：`b.standardTargetOptions` 意味着任意 zig target —— `riscv64-linux-musl` 理论上直接可编。产物是标准静态 ELF，放进 StarryOS rootfs 即可，不需要 loader。
- 风险：项目年轻（约 60 star，0.3.0 需 zig 0.15.1），未声明 riscv 支持，必须实测；静态 musl 二进制在 StarryOS 上能否启动也需验证（我们已有 musl **动态** PASS 的基线，静态应更简单，但未验证）。
- 若成立的价值：**绕开「源码交叉编译 rclcpp + rcl + rmw + DDS 整链」**，这是 1A 工作量差异最大的一步。

#### 1.1 实测结果（2026-11-30，已验证）

环境：zig 0.15.1（`~/zigdl/zig-x86_64-linux-0.15.1`，注意下载文件名从 0.14 起改为 `zig-x86_64-linux-<ver>.tar.xz`，旧写法 `zig-linux-x86_64-<ver>` 会 404）、zigros 克隆在 `~/zigros`（764 KB，含 rcl/rclcpp/rmw_cyclonedds 源码 + `examples/example_node`）。

```text
cd ~/zigros/examples/example_node
~/zigdl/zig-x86_64-linux-0.15.1/zig build -Dtarget=riscv64-linux-musl -Doptimize=ReleaseSafe
→ Build Summary: 215/218 steps succeeded; 1 failed
   error: ld.lld: linking module flags 'target-abi': IDs have conflicting values:
     '"lp64d"' from main.o, and '[5 x i8] c"lp64d"' from ld-temp.o
```

**唯一失败点是 LTO**：zig 生成的 `main.o` 与 clang 编出的 C++ 目标在 module flag 的原生字符串形式上不一致。把 `examples/example_node/build.zig` 里的 `pub_sub_node.want_lto = true;` 改成 `false` 后重跑：

```text
EXIT=0
-rwxr-xr-x 5,112,376 node
ELF 64-bit LSB executable, UCB RISC-V, RVC, double-float ABI, statically linked, stripped
readelf -d → There is no dynamic section in this file   （纯静态，无 loader 依赖）
```

即：**rcl + rclcpp + rmw_cyclonedds_cpp + rcl_logging_spdlog + rosidl 代码生成 全部在 riscv64-linux-musl 下编译通过**，产物是 4.9 MB 单文件静态 ELF。已归档到 `工作/输出/zigros/ros2_node_riscv64_static`，构建日志在 `适配记录/日志/zigros-example_node-riscv64-musl-20261130.log`。

**尚未验证**：该二进制在 StarryOS 上能否启动并完成节点发现（下一步：仿 `musl-dynamic-smoke` 建 `apps/starry/ros2-minimal`，把二进制放进 rootfs 跑）。已知待关注点：CycloneDDS 需要 socket/multicast/UDP 与文件系统配置，StarryOS 的网络栈（`-netdev user` 已在 voice-commands 的 qemu 配置里用过）是否够用需实测。

### 2. NEWSLabNTU/nano-ros（备选）

- 仓库：https://github.com/NEWSLabNTU/nano-ros ｜书：https://newslabntu.github.io/nano-ros-book/
- 做什么：面向 MCU/RTOS 的 **no_std ROS2 client**（Rust 写，提供 rclc 风格 C API 与 rclcpp 风格 C++ 层），可插拔 Zenoh / XRCE-DDS / CycloneDDS 后端，与标准 ROS2 图互通（`ros2 topic echo` 能看到节点数据）。
- 已验证矩阵（README 自动生成）：Linux host（Cyclone DDS）、FreeRTOS POSIX（Cyclone DDS / Zenoh）、NuttX RISC-V、ThreadX RISC-V64、Zephyr 等都在 CI 里 replay 通过。
- 对我们的用法：其 freestanding 模式（no_std + zenoh-pico）可产出裸机/RTO 固件式节点，与 StarryOS 的「不带完整 ROS2」思路契合；Linux host 模式则需要系统侧有 ROS2 Humble 的 `rmw_cyclonedds_cpp`（我们容器没有）。
- 另见第三方对三条路线的取舍讨论：https://github.com/autowarefoundation/autoware-safety-island/issues/25

### 3. micro-ROS / Micro-XRCE-DDS（1C 备选）

- 文档：https://micro.ros.org/docs/tutorials/core/first_application_linux ｜静态库教程：`create_custom_static_library`
- 做什么：把 rcl 搬到 MCU —— 静态内存池、UDP/串口传输、通过 agent 与 DDS 世界桥接。官方支持 NuttX / Zephyr / FreeRTOS，也有 POSIX 平台。
- 对我们的用法：1C 若选「不用完整 DDS，而是轻量中间件」，这是最成熟的一条；代价是要跑 agent 进程做桥接。
- 参考：用 zenoh-pico 作微控制器后端的实现 https://github.com/esol-community/rmw_zenoh_pico

### 4. 不推荐

- `ros2/cross_compile`（https://index.ros.org/p/cross_compile）：靠 QEMU 模拟构建，只支持 raspbian / ubuntu-arm64，且长期少维护，不适合 riscv64 + 自研 OS。

## 二、推理侧

### 5. sherpa-onnx riscv64 预编译包（已核实）⭐

- 发布页：https://huggingface.co/csukuangfj/sherpa-onnx-libs/tree/main/riscv64 ｜国内镜像 `hf-mirror.com`
- 实测（下载 1.12.22，14.9 MB，33 个文件）：
  - `lib/libonnxruntime.so.1.14.1` —— 13 MB，`ELF 64-bit LSB shared object, UCB RISC-V, RVC, double-float ABI`
  - `lib/ld-linux-riscv64xthead-lp64d.so.1` —— 1.2 MB，**随包自带的 glibc 动态加载器**
  - `NEEDED`：`libdl.so.2` `librt.so.1` `libatomic.so.1` `libpthread.so.0` `libstdc++.so.6` `libm.so.6` `libgomp.so.1` `libgcc_s.so.1` `libc.so.6` + 自带 loader
  - glibc 符号版本要求 ≤ **2.33**
- 对我们的用法：**ONNX Runtime 在 riscv64 上有现成二进制**，方向二不必自己交叉编译 ORT。链路 = `libonnxruntime.so` + 官方 `onnxruntime_c_api.h`（取 1.14.1 同版本头文件）+ 我们自写的 YOLO 前后处理 C 代码 + 随包 glibc 运行库，部署方式与 `sg2002-voice-commands` 完全相同（它已证明这套「包内 loader」可行）。
- 注意：包内没有头文件，也没有 `libsherpa-onnx.so`（这版只发 bin + libonnxruntime）。

### 6. onnxruntime 官方对 riscv64 的支持不完整

- https://github.com/microsoft/onnxruntime/issues/32465 —— 请求激活仓库里已有的 RISCV64 QEMU 构建/测试路径，**仍 open**。
- 含义：自己交叉编译 ORT 门槛高（工具链、算子、CI 都没打通），优先用第 5 条的现成二进制。

### 7. Tencent/ncnn（轻量替代）

- https://github.com/Tencent/ncnn/blob/master/.github/workflows/linux-riscv64.yml ｜`toolchains/riscv64-unknown-elf.toolchain.cmake`
- 官方有 riscv64 的 CI workflow 与交叉工具链文件，构建脚本化程度高；体积比 ORT 小得多，YOLO 端侧部署常见。
- 对我们的用法：若 `libonnxruntime.so` 在 QEMU / StarryOS 上跑不起来（例如 `libgomp` 线程或 glibc 2.33 依赖受限），ncnn 是第二选择；代价是模型要转 ncnn 格式，后处理接口不变。

### 8. sherpa 官方 riscv64 交叉编译指南

- https://k2-fsa.github.io/sherpa/onnx/install/riscv64-embedded-linux.html
- 用 Xuantie GCC 工具链、`./build-riscv64-linux-gnu.sh`，官方说明**目前只支持共享库**（static 待支持）。
- 与 tgoskits `apps/starry/sg2002-voice-commands/build-runtime.sh` 的做法一致（它把 Ubuntu 的 `*_riscv64-cross` deb 解成 sysroot、用 clang/LLD 交叉编译、bundle 里带私有 glibc）。

## 三、待验证（按优先级）

1. **ZigROS → `riscv64-linux-musl` 静态 talker**：能否编出、能否在 StarryOS 上跑。若成立，1A 的核心难点消解。
2. **`libonnxruntime.so.1.14.1` 能否在 StarryOS 上加载**：先做宿主侧 QEMU 验证（`qemu-riscv64` + 自带 loader + 一组 glibc 库），再进 StarryOS；重点看 `libgomp` 的线程/内存需求。
3. **nano-ros 的 Linux host 起手式**在无 ROS2 系统上是否可简化（否则只能走 freestanding 模式）。
