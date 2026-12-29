# Intel AC 8265 的 AirDrop 诊断与 Sequoia 驱动构建

本仓库记录 MateBook X Pro 2018（MACH-W29、Intel AC 8265）在 macOS Sequoia 15.8.5 上的 AWDL 排查过程。D4 修复了接收时误拒正常 A-MSDU 聚合帧的问题。D7 启用 LQ 速率表后观察到多帧响应，D8 增开 2×2 MIMO 后双向传输成功，但 Mac → iPhone 仍有间歇停顿和 ASK 解析失败。**D9 仅增加诊断，尚未实测。**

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
| D7 首测 | Mac → iPhone | 57.087 秒 | 1.75 MB/s | −40 dBm |
| D7 复测 | Mac → iPhone | 43.200 秒 | 2.31 MB/s | −34 dBm |
| D8 首测 | Mac → iPhone | 21.351 秒 | 4.68 MB/s | −43 dBm |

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

## D7 与 D8：验证速率表和双流发送

两轮配置都沿用 D6 驱动，保持 HT 和发送端 Block Ack 开启，VHT80 和接收端 Block Ack 关闭。D7 仅在 D6 基础上追加 `-itlv80lq`；D8 仅在 D7 基础上追加 `-itlawdliwm2x2`。

三次发送均成功，固件故障增量均为 0。与 D6 不同，D7 两次测试都观察到使用 `STA_RATE` 的提交和固件多帧响应，D8 也延续了这一现象。

| 测试 | 传输时间 | `StaRate` | `Multis` | `MultiFrames` | BA 已确认帧数 |
| --- | --- | ---: | ---: | ---: | ---: |
| D7 首测 | 17:49:48.371–17:50:45.458 | 75,027 | 10,935 | 96,391 | 74,475 |
| D7 复测 | 17:52:11.562–17:52:54.762 | 80,929 | 10,392 | 100,324 | 80,445 |
| D8 首测 | 17:58:50.817–17:59:12.168 | 84,522 | 8,562 | 115,455 | 84,191 |

`Multis` 统计多帧响应次数，`MultiFrames` 累计这些响应中的发送帧次，未去重。BA 确认数与发送帧次的比值不能用来推算文件丢包率。

D8 首测的监测窗口包含少量背景流量。窗口内 `Full` 增加 390，`CoexDataFailed` 增加 6，采样到的固件速率标志为 `57615` 和 `57613`。传输期间流量持续推进，系统记录的速率为 4,695,765 B/s。按文件大小和耗时计算，**D8 首测速率约为 D7 最快一次的 2.02 倍**。各次 RSSI 不同，单次提速不代表稳定表现。

### D8 复测：停顿和路径迁移

同一份 100,000,000 字节测试件，以下速率取自 sharingd（十进制 MB/s）。Mac → iPhone 为 2.67，iPhone → Mac 为 6.42，回传文件哈希与已有测试件一致。

随后三轮 Mac → iPhone 分别为 **9.55、10.48、1.16 MB/s**。第三轮最长进度间隔 32.18 秒，其中一个 20 秒窗口内 `ActiveTicks` +2,707、`NoPacket` +2,653、`PeerSubmitted` +3。可见调度仍在运行，多数活跃轮次没有取到首包；无法仅凭这些计数确定上层停顿原因。

关闭 iPhone 的 iCloud Drive 后仍有停顿，耗时 98.18 秒，速率 1.02 MB/s。QUIC 两次触发黑洞检测，19:55:46.685 将 awdl0 标为 `lossy` 并迁移至 en1，最终路径为 `localWiFi`。**这不是纯 AWDL 速率，迁移也不能证明驱动是原因。**

## D9：定位 ASK 解析失败和传输停顿

D8 下，iPhone 打开 Wi-Fi 但未关联路由器时，Mac → iPhone 首轮在 ASK 阶段报 `resolveFailure`，随后出现 `missingEndpoint`，传输 0 字节。反向发送成功，再次正向发送仍报 `resolveFailure`。重试时看到 awdl0 IPv6 mDNS 组播查询，相应日志中未见回包，**不能据此认定无线丢包**。

D9 暂停吞吐优化，保留 D8 收发、聚合、速率和调度策略。沿用 D8 参数，不启用 VHT80 或接收端 BA：

```text
-itlawdliwm -itlawdliwmtx -itlawdlrxdiag -itlawdliwmba -itlawdliwmawsync -itlawdliwmht -itlv80lq -itlawdliwm2x2
```

新字段前缀为 `ITLAWDLIwm8265D9`，仅在 AC 8265 旧路径开启 `-itlawdlrxdiag` 时发布。复用已有 IORegistry 发布周期，不逐帧打日志，不保存载荷、服务名或设备地址。

| 字段（省略前缀） | 口径 |
| --- | --- |
| `Tx` / `Rx` + `Unicast`、`Multicast`、`Broadcast` | 按 802.11 目的地址互斥分类，六字节全 FF 单列广播。TX 为非 ROC 数据帧成功映射并提交到环；RX 为可解析的数据 MPDU，含后续拒收，D4 可拆聚合帧算一次。 |
| `TxMdns`、`TxMulticastMdns`、`RxMdns` | IPv6 直接承载 UDP、长度一致、至少容纳 DNS 头、源或目的端口为 5353 的候选报文。第二项是发送组播子集。接收按数据报计，合格 A-MSDU 按子帧计。不解析 DNS 或 QUIC 内容，不覆盖 IPv6 扩展头、分片或不可解析帧。 |
| `MulticastOK`、`MulticastFailed`、`MulticastLastStatus`、`MulticastNoStatus` | 所有组播，不限 mDNS。仅在当前代 monitor 队列有效回收范围内，单帧响应索引与在用组播数据槽匹配才计成功或失败，保留最近匹配状态码。一起回收但未匹配的组播记无状态；未完成、重置或多帧响应不推算结果。**固件成功不等于对端收到，组播不要求单播 ACK。** |
| `RxMdnsHandedOff`、`RxMdns` + `WrongChannel`、`WrongAddress`、`ListenOnly`、`UnknownPeer`、`NoBuffer` | 分别表示调用原生观察接口，或在信道、地址、只监听访问、对端缓存、缓冲区分支被拦截。交接不代表系统解析成功。更早被过滤或无法安全辨认的包不归因给 mDNS；结合 `CoexRxMalformed` 和 D2、D4 字段看。 |
| `SampleUS`、`ListenChannel`、`ScheduleUsable`、`PeerChannel`、`InAwStart`、`NextAwUS` | 发布时的单调时钟微秒、监听信道、对端时序是否已知且新鲜、预测信道、是否处于同信道 AW 开头 2 ms、距下次同信道 AW 开始的微秒数。不可用时预测值为 0/否，等待值 0 也可能是未找到窗口。结合 `IwmAwSyncKnown/StaleUS/Present/Defer/Late/Resets` 看；这是调度器快照，不是实测对端在线，也不是忙时发送限制。 |

### 复测与时间对齐

固定位置、信道和 iPhone 联网状态，先记录空闲基线，再分别测试首次发送、重试、反向发送和同一随机 ZIP 长传。记下每次点击、ASK、停顿和结束的本机时间。一个终端持续采样，结束后再留数秒，按 Ctrl-C 停止：

```sh
kmutil showloaded | grep -i ForbiddenItlwm
while :; do
  date '+%Y-%m-%d %H:%M:%S %z'
  ioreg -l -w0 | grep -E '"ITLAWDLIwm(8265(D9|Tx|Amsdu)|AwSync|Tx(Queued|AggQueued|SubmitErrors|NoStatus|AgeMS|DataAgeMS)|Ht|Lq|BaEnabled|BaAccepted|RxBaEnabled|Mimo2x2|Vht80)|"ITLAWDLCoex(Channel|DataFailed|Faults|RxMalformed)"'
  sleep 1
done | tee d9-samples.txt
```

另一个终端用本机统一日志定位事件，只摘录时间和事件类别，不导出原始日志、地址或名称：

```sh
log stream --style compact --level info --predicate 'process == "sharingd" AND (eventMessage CONTAINS[c] "resolveFailure" OR eventMessage CONTAINS[c] "missingEndpoint" OR eventMessage CONTAINS[c] "lossy" OR eventMessage CONTAINS[c] "migrat" OR eventMessage CONTAINS[c] "QUIC")'
```

用 `date` 的本地时间与 sharingd 时间对齐，`SampleUS` 只用于判断快照是否刷新、计算间隔，不能直接当墙钟。仅比较同一启动、同一计数周期内的增量，跨重置或回绕重新取基线。ASK 先看组播提交、匹配响应及接收交接/拒收；停顿则看事件前后数秒的提交、队列深度、失败、延迟和窗口变化。采样并非原子快照，可能漏过短暂变化；背景流量、其他对端和日志隐私过滤都会影响判断，无法据此关联到某一条查询或 QUIC 包。
