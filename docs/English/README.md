# HybriSim User Guide

HybriSim describes network topologies and service deployments in Modelica and handles HTTP traffic, simulated services, and statistics in C++. For your first run, start with `TrainTicketMultiAllSim`. It simulates all 46 service groups and 75 replicas on Windows using only an external client to send requests—no Kubernetes cluster required.

| Goal | Reference |
|---|---|
| Choose a built-in scenario, derive a model, or add users/services | [Models and Scenarios](models-and-scenarios.md) |
| Look up JSON fields, defaults, environment variables, and request formats | [Configuration Reference](configuration-reference.md) |
| Connect real services running in Kubernetes | [K8s Bridge Deployment and Protocol](K8sBridge.md) |
| Understand service demand, CPU capacity, and calibration basis | [Performance and Calibration](performance-and-calibration.md) |
| Query live statistics or read archived result files | [Statistics and Archiving](statistics-and-archiving.md) |

## Building the Runtime

On Windows, you need MWORKS Sysplorer 2025b, Git, and CMake 3.20 or later. The default toolchain is MSYS2 MinGW64 GCC (C++20) with Ninja, plus DuckDB 1.4 or later with Parquet support (MSYS2 package `mingw-w64-x86_64-duckdb`). The initial [CMake](../Library/CMakeLists.txt) configuration requires internet access to fetch `nlohmann/json`, `spdlog`, and `libhv`.

Ensure `$NinjaToolchainRoot` in the [build script](../Library/build.ps1) matches your MinGW64 installation directory. Open PowerShell in the repository root and run:

~~~powershell
.\Library\build.ps1
~~~

By default, this builds the Release binary `Library/bin/libhybrisim_runtime.dll`, copies dependencies listed in `$NinjaRuntimeDlls`, and verifies their SHA-256 hashes. The [Modelica external functions](../Functions/) load the library by the logical name `hybrisim_runtime`. Rebuild after moving the project directory, because [resource resolution](../Library/src/utils/file.cpp) relies on the compile-time source path.

| Optional Parameter | Purpose |
|---|---|
| `-BuildType RelWithDebInfo` | Keep debug symbols |
| `-Generator VS` | Use Visual Studio (the generated DLL may omit the `lib` prefix) |
| `-Reconfigure` | Rebuild the CMake cache after changing toolchain or CMake options |
| `-OutputDir` | Custom output directory (ensure the solver loads the runtime and dependencies from it) |
| `-SafeCheckConfig ON` | Enabled by default; retains checks for arrays, ports, delays, and modes |

## Running Your First Scenario

1. Open the root [package.mo](../package.mo) in Sysplorer, or add the project directory to your Modelica library path.
2. Open [hybrisim.Systems.TrainTicketMultiAllSim](../Systems/TrainTicketMultiAllSim.mo), keeping `ScenarioDir = "trainticket-multi-all-sim"`. The model defaults to `Euler`, simulation time `0` to `10` s, `IntegratorStep = 0.0001` s, `Interval = 0.0001` s, and `ZeroCrossing = false`. The step size must not exceed `TICK_TIME`.
3. Translate the model and enable real-time simulation. You can prepare the following station query command in PowerShell and send requests while the simulation is running:

~~~powershell
curl.exe http://127.0.0.1:45688/1/ts-gateway-service/api/v1/stationservice/stations
~~~

The request is forwarded through the gateway to the station service. `/health` only reflects whether the listener is up. To observe actual traffic, inspect the following variables:

| Component | Variables to Watch |
|---|---|
| `user` | `StatusTotalPkgsSent`, `StatusTotalResponsesReceived`, `StatusTotalTimeouts` |
| `ingressGateway` | `StatusTotalRequestsDispatched` |
| PodGroup | `StatusTotalIngressRequests`, `StatusTotalUpstreamResponses` |
| VM, PM, NetworkGateway | Queue length, dropped packet count, forwarded byte count |

Relative output paths are resolved against the **Sysplorer process working directory**. This scenario writes statistics archives to `logs/stats/statistics_*.parquet` and qualifying packet snapshots to `logs/pkgs/packet_data_*.jsonl`. You can specify absolute output paths in the corresponding policy files.

## Logging and Startup Troubleshooting

`hybrisim::util::LoggerFactory` prefixes each message with `[source]` (defaulting to `main` when empty). Thread-safe console output and `logs/hybrisim.log` flush enabled log levels immediately. The log file rotates at 5 MiB, keeping up to 3 historical files.

| Build Parameter & Default | CMake Option | Levels and Purpose |
|---|---|---|
| `-WarnLog ON` | `HYBRISIM_ENABLE_WARN_LOG` | `warn` for drops, timeouts, and fallbacks |
| `-InfoLog OFF` | `HYBRISIM_ENABLE_INFO_LOG` | `info` for lifecycle, configuration, and recovery |
| `-DebugLog OFF` | `HYBRISIM_ENABLE_DEBUG_LOG` | `debug` for internal state, `trace` for per-tick or per-packet traces |

`INFO` depends on `WARN`, and `DEBUG` depends on `INFO`; CMake errors out if the combination violates these dependencies. These levels use `HYBRISIM_*_LOG` macros, so disabling a level also removes argument evaluation. `error` (operation failures) and `critical` (imminent termination) are always enabled and invoked directly via the corresponding member methods.

| Symptom | What to Check First |
|---|---|
| Missing DLL or entry point | Confirm the solver loaded the latest build output. Compiler, generator, and DuckDB in `CMakeCache.txt` must come from matching toolchains. Inspect direct and indirect dependencies with `objdump -p`, and watch for conflicting DLLs on `PATH`, especially `libduckdb.dll` and `libgcc_s_seh-1.dll` |
| `nanosleep64` or `pthread_cond_timedwait64` | `libwinpthread-1.dll` |
| `__cxa_call_terminate` | `libstdc++-6.dll` |
| `nghttp2_option_set_no_rfc9113_leading_and_trailing_ws_validation` | `libnghttp2-14.dll` |
| `cannot open resource json/file` | Scenario directory, `default` fallback files, and relative `jsonl_path` entries |
| `item not found` | Case sensitivity of component and policy names; see [Models and Scenarios](models-and-scenarios.md) |
| `Listener failed to bind port` | Whether a real user's `listener_port` is valid, duplicated, or already in use |
| Pod IP or MapPort assertion failure | VM subnet, address count within a group, overlapping address ranges on the same VM, and mapped port conflicts |
| Configuration changes did not take effect | Stop the model and re-initialize. Changes to Modelica constants require re-translating the model |
