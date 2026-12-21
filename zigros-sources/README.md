# ZigROS 节点源码（ROS2 与 YOLO 节点的上游基线）

`apps/starry/` 下的四个静态 `node` 二进制由 [zig-robotics/zigros](https://github.com/zig-robotics/zigros)
（commit `37a16f2`，release 0.3.0）的 `examples/` 用 zig 0.15.1 编译得到：

| 目录 | 对应二进制 | 说明 |
|---|---|---|
| `example_node/` | `ros2-minimal/node`、`ros2-crossproc/node` | 在 `zcr-133` 的本地副本上修改过（QoS 参数：`--reliability/--depth/--keep-all/--durability/--deadline-ms/--period-ms/--qos-events`；ros2-crossproc 的 `main.cpp` 与之逐字一致） |
| `yolo_node/` | `yolo-ros2/node` | 与 `apps/starry/yolo-ros2/main.cpp`、`build.zig`、`msg/` 为同一份源码（此处为 ZigROS 侧工作副本，`main.cpp` 与提交进仓库的版本相差 37 行注释/日志文案） |

构建命令（需要 Zig 0.15.1，`-Doptimize=ReleaseFast` 关掉 CycloneDDS 的 `q_thread.c` 断言）：

```sh
cd examples/example_node   # 或 examples/yolo_node
zig build -Dtarget=riscv64-linux-musl -Doptimize=ReleaseFast -j8
riscv64-linux-gnu-strip -o node zig-out/bin/<binary>   # 119 MB → 4.2~5.5 MB
```

`yolo_node` 另需静态编好的 ncnn（`libncnn.a`，见 `build.zig` 中的 `ncnn_src` / `ncnn_build` 路径）。
