# 项目三交付文档：StarryOS 应用生态 —— ROS2 兼容移植与 AI 推理适配

2026 秋冬季开源操作系统训练营（OSCamp）项目实践阶段 · 项目三（[stage/9](https://opencamp.cn/os2edu/camp/2026fall/stage/9)）。

本仓库保存文档类交付物（交付说明、端到端演示、项目总结、兼容问题清单、1D 勘察与实验日志）。
四个可运行 app 的源码与判据脚本在 `rcore-os/tgoskits` 的 `apps/starry/` 下，随 PR 提交：

- PR：<https://github.com/rcore-os/tgoskits/pull/3485>
- 四个 app：`apps/starry/ros2-minimal`、`apps/starry/ros2-crossproc`、`apps/starry/yolo-detect`、`apps/starry/yolo-ros2`
- 进度总结 Issue：<https://github.com/rcore-os/tgoskits/issues/3486>

## 阅读顺序（给评阅人）

1. [`交付/00-交付说明.md`](交付/00-交付说明.md) —— 交付物索引与判读约定（先看这份）
2. [`交付/02-项目总结报告.md`](交付/02-项目总结报告.md) —— 里程碑达成、技术路线、清单统计、性能与限制
3. [`交付/01-端到端演示.md`](交付/01-端到端演示.md) —— 三进程链路、逐帧时间轴、判据输出、复现命令
4. [`适配记录/兼容问题清单.md`](适配记录/兼容问题清单.md) —— 39 条兼容问题（按四级分层，建议从索引表读起）
5. [`适配记录/1D传感器驱动可行性勘察.md`](适配记录/1D传感器驱动可行性勘察.md) —— 1D（传感器驱动）为何登记为环境受限、如何补验

## 目录

| 路径 | 内容 |
|---|---|
| `交付/00-交付说明.md` | 交付物索引、判读约定、环境前提 |
| `交付/01-端到端演示.md` | M4 端到端：`yolo-ros2` 三进程逐帧时间轴（8.84 / 8.32 / 8.61 s）、判据、复现命令 |
| `交付/02-项目总结报告.md` | 项目总结：M1–M4、六项技术决策、清单统计、性能、未覆盖项 |
| `交付/figures/` | `yolo-ros2-timeline.{svg,png}`：三帧端到端时序图（真实日志数据） |
| `适配记录/兼容问题清单.md` | 39 条兼容问题，每条含现象、定位、层级、是否上升为内核需求 |
| `适配记录/1D传感器驱动可行性勘察.md` | 1D 三条设备通路逐条判定（相机 V4L2/UVC、串口、网络）与补验路径 |
| `适配记录/张量契约.md` | ONNX 输入输出张量契约与预处理口径 |
| `适配记录/GitHub可用材料调研.md` | 上游可复用资产调研 |
| `适配记录/日志/` | 35 份原始实验日志（25 份 12-02 + 6 份 12-21 复验 + 4 份 12-25 评审修复复验，含失败轮现场） |
| `资产来源.md` | 老项目资产的来源与复用边界（只读引用，未回写） |
| `zigros-sources/` | 四个静态节点的 ZigROS 源码副本（基于 `zig-robotics/zigros@37a16f2`）与构建命令 |

## 结论摘要

- **四条链路在 StarryOS（riscv64 / QEMU）上跑通并脚本化验收**：同进程 ROS2（`ros2-minimal`）、跨进程 ROS2 与 QoS/规模（`ros2-crossproc`）、ncnn 静态单文件 YOLO（`yolo-detect`）、图像话题 → 推理 → 检测结果话题三进程多帧（`yolo-ros2`，3 帧 / 15 检测 / 0 丢帧，与基线逐字节一致）。
- **兼容问题清单 39 条**，按「应用 → 运行时 → 内核 → 工具链与宿主」四级分层，无一条上升为内核需求（遵循选题说明「不改内核、做上层」的边界）。
- **未开展的项**（详见总结报告第 7 节）：1D 传感器驱动（QEMU 无 UVC 模型、无第二路串口 → 登记为环境受限，并附获得板卡后的四步补验路径）；1B SLAM（依赖顺序 1A → 1C / 1D → 1B，以 1D 话题为输入，1D 未具备条件）；ACT 模仿学习（选题说明列为扩展参考）。

## 复验记录（2026-12-21，`dev` `e7d8bd0cf`）

提交 PR 前在 rebase 后的最新 `dev` 上把四条链路重跑一遍，全部通过：

| app | 判据 | 整轮耗时 | 退出码 |
|---|---|---|---:|
| `ros2-minimal` | `ROS2_MINIMAL_COUNTS time=15 service=14` → `ROS2_MINIMAL_TEST_PASSED` | `done (49.80s)` | 0 |
| `ros2-crossproc` | 七组用例全过 → `ROS2_CROSSPROC_TEST_PASSED`（`two_proc rx=21` / `three_proc rx=20 svc=19` / `best_effort rx=10` / `incompatible rx=0 + 1 事件` / `deadline rx=5 + 12 事件` / `scale rx=34/15/11` / `auto_index rx=10`） | `done (195.76s)` | 0 |
| `yolo-detect` | `det_count=5 bus_count=1 best_score=0.8352 repeatable=yes`（旧：P6 头解析修正前，见下方 12-25 节） → `YOLO_TEST_PASSED` | `done (28.86s)` | 0 |
| `yolo-ros2` | `multi_source_pub=3 detector_rx=3 det_lines=15 drops=0 det_matches_baseline=yes` → `YOLO_ROS2_MULTI_TEST_PASSED` | `done (113.68s)` | 0 |

复验期间发现并处理的一件事：`ros2-crossproc` 的判据窗口由固定 40 s 改为事件驱动（每秒轮询，达标继续，上限不变）。
宿主繁忙时 DDS 发现延迟会从 ~1 s 变到 10 s 以上，固定窗口下 `three_proc_topic_service` 与 `qos_best_effort`
出现过一次假失败（`rx=14` / `rx=7`），链路本身正常；失败轮与修复后通过的日志都在 `适配记录/日志/`
（文件名以 `dev-e7d8bd0cf-` 开头）。

## 评审修复复验（2026-12-25，commit `3d58b58a7`）

2026-12-21 自动评审（PR #3485）提出 3 条阻塞 + 3 条建议 + 正文项，修复后四条链路在 `dev e7d8bd0cf` 上重跑：

| app | 判据 | 整轮耗时 | 退出码 |
|---|---|---|---:|
| `ros2-minimal` | `ROS2_MINIMAL_COUNTS time=10 service=9` → `ROS2_MINIMAL_TEST_PASSED`（`validate.sh` 事件驱动，20 s 上限） | `done (25.14s)` | 0 |
| `ros2-crossproc` | 七组全过（`qos_incompatible rx=0 incompat_events=1` 现为硬判据） → `ROS2_CROSSPROC_TEST_PASSED` | `done (167.91s)` | 0 |
| `yolo-detect` | `det_count=5 bus_count=1 best_score=0.8451 repeatable=yes` → `YOLO_TEST_PASSED` | `done (26.97s)` | 0 |
| `yolo-ros2` | `multi_source_pub=3 detector_rx=3 det_lines=15 drops=0 det_matches_baseline=yes` → `YOLO_ROS2_MULTI_TEST_PASSED` | `done (109.30s)` | 0 |

- 修复 P6 PPM 头解析（少消费一个空白字节导致像素错位 1 字节，兼容问题清单第 39 条）：`expected_det.txt` 由错位输入改为正确输入，最高分 **0.8451**（原 0.8352），`cls=5 x1=27.10`（原 17.87）；修正后与宿主 ORT 逐框 IoU 0.9998 / 0.9696 / 0.9993 / 0.9991 / 0.9978。
- `yolo-ros2` 构建可重建（`src/main.cpp` + `build.zig.zon` + `build-node.sh`，ncnn 路径用 `-Dncnn-src/-Dncnn-build` 或环境变量）；仓库内新增 `apps/starry/ros2-yolo-notes/`（兼容问题清单 39 条 + 张量契约）。
- 日志：`适配记录/日志/dev-e7d8bd0cf-fix-*.log`（4 份）。
