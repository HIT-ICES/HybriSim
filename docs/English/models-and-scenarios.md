# Models and Scenarios

[User Guide](README.md) · [Configuration Reference](configuration-reference.md) · [K8s Bridge](K8sBridge.md)

## Choosing a Scenario

System models under [Systems](../Systems/) define the network topology. `ScenarioDir` selects the policies and data pools under [Library/resources](../Library/resources/). The table below counts service groups by `mode` in `pod_policy.json`, with total replicas equal to the sum of `initial_count`. Some component names retain the historical `_real` suffix; actual execution mode is governed by the policy file.

| Model | Default `ScenarioDir` | Real Groups | Simulated Groups | Total Replicas |
|---|---|---:|---:|---:|
| TrainTicket | [trainticket](../Library/resources/trainticket/) | 46 | 0 | 46 |
| TrainTicketMulti | [trainticket-multi](../Library/resources/trainticket-multi/) | 46 | 0 | 75 |
| TrainTicketDistributed | [trainticket-distributed](../Library/resources/trainticket-distributed/) | 46 | 0 | 46 |
| TrainTicketDistributedMulti | [trainticket-distributed-multi](../Library/resources/trainticket-distributed-multi/) | 46 | 0 | 75 |
| TrainTicketMultiSemiSim | [trainticket-multi-semi-sim](../Library/resources/trainticket-multi-semi-sim/) | 40 | 6 | 75 |
| TrainTicketMultiAllSim | [trainticket-multi-all-sim](../Library/resources/trainticket-multi-all-sim/) | 0 | 46 | 75 |
| SockShop | [sock-shop](../Library/resources/sock-shop/) | 8 | 0 | 8 |
| SockShopMulti | [sock-shop-multi](../Library/resources/sock-shop-multi/) | 8 | 0 | 16 |
| SockShopMultiSemiSim | [sock-shop-multi-semi-sim](../Library/resources/sock-shop-multi-semi-sim/) | 6 | 2 | 16 |
| SockShopAllSim | [sock-shop-all-sim](../Library/resources/sock-shop-all-sim/) | 0 | 8 | 8 |
| SockShopMultiAllSim | [sock-shop-multi-all-sim](../Library/resources/sock-shop-multi-all-sim/) | 0 | 8 | 16 |

All built-in scenarios accept external HTTP requests. Train Ticket listens on `45688` with entry service `ts-gateway-service`. Sock Shop listens on `40999` with entry service `front-end`. AllSim scenarios run standalone. Whenever real service groups are present, deploy the application and [K8s Bridge](K8sBridge.md) first. SemiSim reuses the corresponding Multi cluster deployment, while policy files determine which services are simulated.

`TrainTicketMultiSemiSimReplay` and `SockShopMultiSemiSimReplay` replay simulated service latencies from calibrated samples while still requiring real services. Before running them, execute `python Library/prepare_replay.py` from the repository root to generate the two `-replay` resource directories.

### Train Ticket

- Multi divides the 46 service groups into 7 three-replica groups, 15 two-replica groups, and 24 single-replica groups using intra-group round-robin. MultiAllSim preserves all 75 replicas and 131 call edges.
- Distributed places the groups across 4 VMs on 2 physical machines, keeping replicas of the same group on the same VM. Placement affects only the model; actual Pod scheduling in the cluster is managed by Kubernetes.
- MultiSemiSim simulates 6 read-only services using response pools: `ts-train-food-service`, `ts-config-service`, `ts-station-service`, `ts-train-service`, `ts-route-service`, and `ts-price-service`. The remaining 40 services run live.

### Sock Shop

- Multi allocates replicas by traffic and processing cost: `front-end` handles all ingress requests (3 replicas); `carts` is slow and order-critical (4 replicas); high-frequency `catalogue`, orchestrating `orders`, and `user` each get 2 replicas; `payment`, `shipping`, and `queue-master` each get 1 replica.
- MultiSemiSim simulates only read-only `catalogue` and stateless `payment` (3 simulated replicas total). The remaining 13 replicas preserve request orchestration, cart/user/order state, and message-queue side effects. Databases, Redis, and RabbitMQ run in the cluster and are not modeled as separate service groups.

## How Requests Traverse Components

[UserRuntime](../Library/src/runtime/user_runtime.cpp) receives real HTTP requests or generates requests per policy. `IngressGateway` selects a service group based on the target service, and packets traverse [network queues](../Library/src/network/) through `NetworkGateway`, `PhysicalMachine` (PM), and `VirtualMachine` (VM) to the target service. The VM handles subnet routing and NAT; `Sidecar` dispatches downstream requests and correlates returning responses.

[HybridPodRuntime](../Library/src/runtime/hybrid_pod_runtime.cpp) selects a replica within the group per the [service policy](../Library/src/policy/pod_policy.cpp). Simulated replicas match the operation, complete local work under the [resource scheduler model](performance-and-calibration.md), and then invoke downstreams or generate a response. Real replicas trigger the Agent to call the bound Pod only after the modeled packet arrives. Modeled inter-service HTTP calls re-enter the simulated network via the Agent, and the original HTTP request completes only after the logical response returns.

**Calling and dispatching are configured separately.** Real service code or the simulated policy's `downstreams` determines whether and whom to call. `ingress` and `links` in `topology.json` choose among multiple groups sharing the same service name, while `selection_policy` chooses a replica within a group. Both round-robin cursors are independent. Outer random selection depends on event order; intra-group random selection depends on the logical request key.

## Deriving or Creating a System

1. Copy a complete scenario with a similar topology, keeping all JSONL data pools referenced by its policies. Edit the copy and point the model's `ScenarioDir` parameter to the new directory. The runtime falls back to `default` on a **per-file** basis, so overridden files must keep all other entries required by the model.
2. To fix an entry point, follow the `extends` pattern in [TrainTicketMultiAllSim](../Systems/TrainTicketMultiAllSim.mo) and register the derived model in [Systems/package.order](../Systems/package.order). It will inherit existing initialization and termination events.
3. When modeling from scratch, expose `ScenarioDir`, keep exactly one `final parameter Integer _scenarioInit = Functions.ScenarioConfig.Set(ScenarioDir);`, and call `Functions.Statistics.FlushAll()` and `Functions.PacketData.FlushAll()` inside the single system-level `when terminal()` block.

[Scenario initialization](../Library/src/config/scenario_config.cpp) waits for previous async tasks to exit, clears users, services, listeners, queues, NAT tables, statistics, and packet state, then selects the resource directory, loads `sim_config.json`, sets the random seed, and validates listener ports. A single process can run multiple scenarios sequentially. Policies are cached per scenario, so re-initialize after editing them.

### Adding Users or Services

| Change | Required Policy and Model Updates |
|---|---|
| Add a user | Add an entry in `user_policy.json`, and connect `User` and `IngressGateway` so both `UserName` values match the same `users[].user_name`. Simulated users need a request pool and target service; real users need a unique listener port |
| Add a service group | Register the group in `pod_policy.json`, increment `PodCount` on its host VM, connect the new `podSolts` port to `Sidecar`, and connect `PodGroup`. Assign addresses and ports per [Modelica Parameters](#modelica-parameters) |
| Route requests to a service | Entry URLs or `target_service_name` must match a policy `service_name`. Configure `ingress` for entry traffic and `links` for inter-service calls. Simulated callers use `downstreams`; real callers use the Bridge intercept URL |
| Add replicas | Update `initial_count` and reserve sufficient addresses within the group. Real services must have the same number of `Ready` endpoints on the named port. Adding replicas does not require increasing `PodCount` |

### Modelica Parameters

Component definitions live in [Models](../Models/). Names are case-sensitive.

| Component | Parameters and Constraints |
|---|---|
| User | `OutstandingBufferCapacity` defaults to `2048` and caps only a simulated user's `outstanding_buffer_size`. C++ allocates buffers per policy; real users have no such table and queries return `0` |
| NetworkGateway | `Ip[4]` is the network address; `MaskLevel` is `0..32`. `LowerPortNum` must be at least `1`. `LowerPortBandwidth[]` must be positive (bit/s), and `LowerPortPropagationDelay[]` non-negative (model seconds). Both array lengths must match the port count; connect each PM to a downlink matching its subnet |
| PhysicalMachine | `UpperPortNum` and `LowerPortNum` specify upstream and VM port counts. `UpperPortIp[,]` and `UpperPortMaskLevel[]` set upstream addresses and masks. `DefaultUpstreamIndex` is 1-based (`0` means no default route). `EnableLocalForwarding` allows direct forwarding between VMs on the same PM |
| VirtualMachine | `PodCount` counts connected groups. `Ip[4]` matches each group's `VmIp[4]`. `SubnetIp[4]` and `SubnetMask` define the NAT subnet. Each group's `map_port` must be unique within the VM and in `1..49151`; `49152..65535` is reserved for dynamic NAT |
| PodGroup | `PodGroupName` maps to `pod_groups[].pod_group_name`. `IpRangeStart[4]` through `IpRangeEnd[4]` is a non-overlapping closed interval within the subnet; `initial_count` addresses are assigned from the start. Remaining addresses are reserved only—no autoscaling occurs at runtime. `SourcePort` is `1..65535` |
| Sidecar | No user parameters; dispatches per `links` and correlates responses |

PM and VM estimate resource usage from queue lengths using `CpuBase`, `MemBase`, `CpuPerUpQueueItem`, `CpuPerDownQueueItem`, `MemPerUpQueueItem`, and `MemPerDownQueueItem`. PodGroup uses `MemBase`, `MemPerActiveSession`, `MemPerQueuedRequest`, and `MemPerQueuedResponse`. These values are for observation only; `CpuCapacity` and `MemCapacity` do not affect state calculations or throttling. Simulated replica processing capacity is configured via `simulated.resource`.

## Time, Load, and Instance Limits

- Model time drives simulated user pacing and timeouts, service execution and intrinsic waits, simulated downstream timeouts, NAT reclamation, and statistics filtering. Host wall-clock time drives real HTTP timeouts, Bridge handshakes and draining, and background packet flushing. Pausing or accelerating simulation does not rescale wall-clock timers.
- The [root package](../package.mo) defines `TICK_TIME = 0.0001` s, `MAX_PKGS_PER_TICK = 5` packets dequeued per queue per tick, and `STATS_REPORT_INTERVAL = 1.0` s. Re-translate after modifying these constants.
- Approximate simulated input rate is `count / mean(interval)`. Estimate in-flight capacity as request rate multiplied by response time, while checking source port counts, queues, and per-tick dequeue caps. `runtime_worker_count` controls only host compute threads.

The following process-wide caps apply to simultaneously active instances. Exceeding them requires adjusting the C++ storage implementation.

| Object | Process-Wide Limit |
|---|---:|
| `UserRuntime` (`Models.User` instances) | 64 |
| `HybridPodRuntime` (`Models.PodGroup` instances) | 64 |
| NAT tables (typically one per VM) | 16 |
| VM route indices | 256 |
| `NetQueue` | 256 |
| `VirtualNetQueue` | 256 |
| C++ `RealArray` and `IntegerArray` | 256 each |
| Entry capacity per dynamic ring queue | 65,536 (starts at 4, doubles on growth) |
