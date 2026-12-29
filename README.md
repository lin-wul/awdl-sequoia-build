# Intel AC 8265 的 AirDrop 诊断与 Sequoia 驱动构建

本仓库记录 MateBook X Pro 2018（MACH-W29、Intel AC 8265）在 macOS Sequoia 15.8.5 上的 AWDL 排查过程。**D4 修复了接收时误拒正常 A-MSDU 聚合帧的问题；Mac → iPhone 的发送速度仍待排查。** D6 只增加诊断，D7 是尚未实测的单变量方案。

[构建工作流](.github/workflows/build.yml) 固定上游 ForbiddenItlwm 修订版 `0540614764c49abba36532c0d2d7cf01e68df804`，运行 [diag](diag) 中的测试，通过 [apply.py](diag/apply.py) 应用改动，仅构建并校验 Sequoia x86_64 驱动，不提供整套 EFI。

## 接收：从序号缺口到软件拆包

V1.7-beta 下双方可以互相发现，Mac 能向 iPhone 发送，但反向传照片时常超时，进度条满后也可能无法结束。测试与内置盘的稳定版 V1.6 分开进行。此前开启接收端 Block Ack（`-itlawdlrxba`）曾出现 `firmware-sw-error`，后续保持关闭。

| 阶段 | 方法与结果 |
| --- | --- |
| D1 | 记录到 414 个序号缺口和 413 次 `RxMalformed`。总数接近，无法证明是同一批帧。 |
| D2 | 将拒收原因分为 19 类，按发送端、TID 和序号关联。累计 1,124 次异常均为 A-MSDU 拒收，1,105 个缺口全部匹配。上游解析器遇到 QoS 聚合标志会直接返回不支持。 |
| D3 | 保留拒收策略，只检查帧结构。用 1.4 MB 照片复测，343 个被拒聚合帧均能完整解析，共 694 个子帧，地址、长度和载荷检查无异常。339 个缺口中有 338 个匹配 A-MSDU，传输最终失败。 |
| D4 | 同一照片几秒内收到且可打开。159 个聚合帧全部拆分，321 个子帧交给原生接口；`Missing`、`BadAmsdu`、`AmsduFailed`、`RxMalformed` 和固件故障增量均为 0。 |

D4 仅处理 AC 8265 旧接收路径中符合条件的单播 A-MSDU。保留信道、地址、对端和同步检查，先验证整帧，再将子帧逐个重建为普通 QoS 帧，清除聚合标志后交给原有 `itlAWDLObserveData()` 接口。此修复不依赖开启接收端 Block Ack。

## 双向测速与发送配置

全零 ZIP 回传时曾显示约 101 MB/s，但 AWDL 流量远低于文件大小，不能据此估算无线吞吐。下表只比较成功传输的同一份 **100,000,000 字节不可压缩随机 ZIP**（ZIP 存储模式）。速率按文件大小和传输耗时计算，1 MB 为 1,000,000 字节，不是无线物理层速率。

| 阶段 | 方向 | 耗时 | 平均速率 | RSSI |
| --- | --- | ---: | ---: | ---: |
| D4 | Mac → iPhone | 94.178 秒 | 1.062 MB/s | −42 dBm |
| D4 | iPhone → Mac | 48.016 秒 | 2.08 MB/s | — |
| D5 | Mac → iPhone | 147.073 秒 | 0.680 MB/s | −43 dBm |
| D6 | Mac → iPhone | 91.416 秒 | 1.094 MB/s | −41 dBm |

D4 的随机 ZIP 首次发送失败，重试成功。反向接收也曾在连接终止后留下 0 字节文件，当时没有拆包失败、异常拒收或固件故障。后续回传成功，**0 字节问题暂缓排查**，原因未定。

D4 默认单播请求速率为 24 Mbps。D5 复用 D4 驱动，只追加 `-itlawdliwmht`，请求单流、20 MHz、MCS7。本次发送比 D4 慢约 36%。虽然发送端 Block Ack 已协商且队列有积压，但聚合帧和聚合批次计数仍为 0。

## D6：有队列积压，但未观察到多帧响应

D6 沿用 D5 收发策略，新增 29 个发送诊断字段，覆盖调度、对端队列和固件响应。上述发送从 **17:36:18.193 到 17:37:49.609**。下表为本轮计数增量及深度峰值；字段含义见 [Tx8265Stats.hpp](diag/Tx8265Stats.hpp)。

| 观察点 | 结果 |
| --- | --- |
| 提交路径 | `PeerSubmitted` 88,131，`Fallback` 436 |
| 提交标志 | `AggStart` 88,131，`StaRate` 0 |
| 提交后队列深度 | `DepthAtLeast8` 84,886 次，峰值 192 |
| 固件响应 | `Singles` 88,131，`Multis` 0，`Ht` 88,131 |
| 单帧响应中的失败与重试 | `NoAck`、`Retried`、RTS 失败均为 0 |
| 共存层与固件 | `CoexDataFailed` 增加 61，固件故障为 0 |

`AggStart` 是提交标志，不代表固件已聚合发送。多数对端提交后队列深度至少为 8，但固件只报告单帧响应。共存层失败和单帧响应计数的统计范围不同，不能将 61 次失败直接解释成无线重试。

17:36:54 至 17:37:13 的采样点上，提交数不变、队列为空。仅凭这些采样无法确定停顿原因，也不能认定队列始终有数据可发。**D6 是纯诊断版本，单次测速快于 D5 不证明性能已优化。**

## 复测方法与 D7 计划

D6 实验使用的 AWDL 相关启动参数如下，仅列出与本次排查有关的部分：

```text
-itlawdliwm -itlawdliwmtx -itlawdlrxdiag -itlawdliwmba -itlawdliwmawsync -itlawdliwmht
```

确认驱动加载、AWDL 信道（本次为 149）和功能开关。传输前、传输中、结束后分别采样，同一次启动内计算累计计数差值，峰值与开关单独记录。

```sh
kmutil showloaded | grep -i ForbiddenItlwm
ioreg -l -w0 | grep -E '"ITLAWDLIwm8265|"ITLAWDLIwm(Ht|Lq|BaEnabled|BaAccepted|RxBaEnabled|Mimo2x2|Vht80)|"ITLAWDLCoex(Channel|DataFailed|Faults|RxMalformed)"'
```

**D7 尚未实测。** 计划沿用 D6 驱动，仅追加 `-itlv80lq`，保留发送端 Block Ack、HT 和其他设置。先核对 LQ 速率表是否启用、`StaRate` 是否增加，以验证发送请求是否使用 `STA_RATE`。再用同一随机 ZIP 重复 Mac → iPhone 测试，对比多帧响应、队列深度、停顿和端到端速率。
