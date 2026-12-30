# HybriSim 使用指南

HybriSim 用 Modelica 描述网络和服务部署，用 C++ 处理 HTTP、模拟服务和统计。首次运行可选择 `TrainTicketMultiAllSim`。它在 Windows 上模拟全部 46 个服务组、75 个副本，只需外部客户端发起请求，无需 Kubernetes。

| 我想做什么 | 查阅 |
|---|---|
| 选择内置场景、派生模型、增加用户或服务 | [模型与场景](模型与场景.md) |
| 查找 JSON 字段、默认值、环境变量和请求格式 | [配置参考](配置参考.md) |
| 接入 Kubernetes 中的真实服务 | [K8s Bridge 部署与协议](K8sBridge.md) |
| 理解服务需求、CPU 容量和校准依据 | [性能与校准](性能与校准.md) |
| 查询运行中的统计数据或读取结果文件 | [统计与归档](统计与归档.md) |

## 构建运行时

Windows 环境需要 MWORKS Sysplorer 2025b、Git、CMake 3.20 及以上。默认工具链为 MSYS2 MinGW64 的 GCC（C++20）和 Ninja，另需支持 Parquet 的 DuckDB 1.4 及以上（MSYS2 包 `mingw-w64-x86_64-duckdb`）。[CMake](../Library/CMakeLists.txt) 首次配置需联网获取 nlohmann/json、spdlog 和 libhv。

[构建脚本](../Library/build.ps1) 的 `$NinjaToolchainRoot` 应与 MinGW64 安装目录一致。在项目根目录打开 PowerShell，运行构建脚本。

~~~powershell
.\Library\build.ps1
~~~

默认生成 Release 版 `Library/bin/libhybrisim_runtime.dll`，并按 `$NinjaRuntimeDlls` 清单复制依赖、核对 SHA-256。[Modelica 外部函数](../Functions/) 按逻辑名 `hybrisim_runtime` 加载库。移动工程后需重新构建，因为[资源定位](../Library/src/utils/file.cpp)依赖编译时的源码路径。

| 可选参数 | 用途 |
|---|---|
| `-BuildType RelWithDebInfo` | 保留调试符号 |
| `-Generator VS` | 使用 Visual Studio，生成的 DLL 可能没有 `lib` 前缀 |
| `-Reconfigure` | 变更工具链或 CMake 配置后重建缓存 |
| `-OutputDir` | 自定义输出目录，需让求解器从该目录加载运行时和依赖 |
| `-SafeCheckConfig ON` | 默认开启，保留对数组、端口、时延和模式的检查 |

## 运行第一个场景

1. 在 Sysplorer 打开根目录的 [package.mo](../package.mo)，或将项目加入 Modelica 库路径。
2. 打开 [hybrisim.Systems.TrainTicketMultiAllSim](../Systems/TrainTicketMultiAllSim.mo)，沿用 `ScenarioDir = "trainticket-multi-all-sim"`。模型默认采用 Euler，仿真时间 0 至 10 秒，`IntegratorStep` 和 `Interval` 均为 0.0001 秒，`ZeroCrossing=false`。步长应不大于 `TICK_TIME`。
3. 翻译模型并启用实时仿真。可提前在 PowerShell 准备好下面的车站查询命令，在仿真运行期间发送请求。

~~~powershell
curl.exe http://127.0.0.1:45688/1/ts-gateway-service/api/v1/stationservice/stations
~~~

请求经网关转发到车站服务。`/health` 只反映入口监听状态。要查看实际流量，可观察以下变量。

| 位置 | 观察项 |
|---|---|
| `user` | `StatusTotalPkgsSent`、`StatusTotalResponsesReceived`、`StatusTotalTimeouts` |
| `ingressGateway` | `StatusTotalRequestsDispatched` |
| PodGroup | `StatusTotalIngressRequests`、`StatusTotalUpstreamResponses` |
| VM、PM、NetworkGateway | 队列长度、丢包数、转发字节数 |

相对输出路径以 **Sysplorer 进程工作目录** 为基准。此场景将统计归档写到 `logs/stats/statistics_*.parquet`，符合落盘条件的报文写到 `logs/pkgs/packet_data_*.jsonl`。可在对应策略中指定绝对输出路径。

## 日志与启动排障

`hybrisim::util::LoggerFactory` 在消息前加 `[source]`，空来源默认为 `main`。线程安全的控制台和 `logs/hybrisim.log` 会立即刷新已启用级别的消息。文件达到 5 MiB 后轮转，最多保留 3 个历史文件。

| 构建参数及默认值 | CMake 选项 | 级别与用途 |
|---|---|---|
| `-WarnLog ON` | `HYBRISIM_ENABLE_WARN_LOG` | `warn` 用于丢弃、超时和回退 |
| `-InfoLog OFF` | `HYBRISIM_ENABLE_INFO_LOG` | `info` 用于生命周期、配置和恢复 |
| `-DebugLog OFF` | `HYBRISIM_ENABLE_DEBUG_LOG` | `debug` 记录内部状态，`trace` 跟踪每个 tick 或包 |

INFO 依赖 WARN，DEBUG 依赖 INFO。组合不满足依赖时 CMake 会报错。以上级别使用 `HYBRISIM_*_LOG` 宏，禁用时连参数求值一并移除。`error`（操作失败）和 `critical`（即将终止）始终可用，直接调用同名成员方法。

| 现象 | 优先排查 |
|---|---|
| 找不到 DLL 或入口点 | 确认求解器加载了本次输出。`CMakeCache.txt` 中的编译器、生成器和 DuckDB 应来自匹配的工具链。用 `objdump -p` 查看直接和间接依赖，留意 `PATH` 中的同名 DLL，尤其是 `libduckdb.dll` 和 `libgcc_s_seh-1.dll` |
| `nanosleep64` 或 `pthread_cond_timedwait64` | `libwinpthread-1.dll` |
| `__cxa_call_terminate` | `libstdc++-6.dll` |
| `nghttp2_option_set_no_rfc9113_leading_and_trailing_ws_validation` | `libnghttp2-14.dll` |
| `cannot open resource json/file` | 场景目录、`default` 回退文件和 `jsonl_path` 的相对路径 |
| `item not found` | 组件名和策略名的大小写，参见[模型与场景](模型与场景.md) |
| `Listener failed to bind port` | 真实用户的 `listener_port` 是否有效、重复或已被占用 |
| Pod IP 或 MapPort 断言失败 | VM 子网、组内地址数、同一 VM 的地址范围和映射端口是否冲突 |
| 修改配置后未生效 | 停止模型并重新初始化。修改 Modelica 常量后需重新翻译 |
