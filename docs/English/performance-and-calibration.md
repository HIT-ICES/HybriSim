# Performance and Calibration of Simulated Services

[User Guide](README.md) · [Resources and Execution Cost](configuration-reference.md#resources-and-execution-cost) · [Scenario List](models-and-scenarios.md#choosing-a-scenario)

[HybridPodRuntime](../Library/src/runtime/hybrid_pod_runtime.cpp) advances in model time, allocating CPU independently to each simulated replica. **All five bundled AllSim and SemiSim scenarios carry Grade C calibration**, suitable for functional testing and preliminary load-trend analysis. Latency samples alone cannot uniquely identify per-request CPU core-seconds; predicting the impact of CPU quota or replica count changes requires independent measurements.

## Capacity and Request Processing

Let a replica's `capacity_cores` be $C$ and its per-request cap `max_cores_per_request` be $M$. When $n$ runnable requests are active on the same replica ($n > 0$), the [scheduler](../Library/src/runtime/simulated_resource_scheduler.cpp) allocates processing rate as follows:

~~~text
Total replica rate = min(C, n × M)
Rate per request   = min(C / n, M)
~~~

Rates are measured in CPU core-seconds per model second. The scheduler tracks progress using a virtual service clock and completion tags, maintaining completion order in a priority queue with `O(log n)` push/pop complexity. Requests share capacity without spawning a thread per request or scanning every request on each fixed tick. Adding replicas increases independent processing capacity, though actual throughput also depends on routing and downstream bottlenecks.

1. Select a replica per the service policy and match the operation by HTTP method and path. Operations can override the service-level `performance`.
2. Sample `service_demand` (core-seconds) and `intrinsic_delay` (model seconds) using the scenario seed and logical request key. Supported distributions are `fixed`, `uniform`, truncated `normal`, and `empirical`.
3. After completing local service demand, release the CPU and then wait for `intrinsic_delay`. The scheduler defines contention wait as $\max(0,\; \text{actual local duration} - \text{service\_demand} / \min(C, M))$.
4. If downstream calls are configured, send them per policy and wait for responses. Once a downstream returns, proceed to the next call or generate the final response. Ingress service demand is charged only once.

Diagnostic metrics include utilization, running and contending request counts, wait times, and completed core-seconds. When analyzing latency, separate local work, contention, intrinsic wait, and downstream critical paths.

## Policy and Calibration Files

At runtime, HybriSim reads `simulated.resource` from `policy/pod_policy.json`, service- or operation-level `performance`, and the JSONL pools referenced by the policy. To change response content, edit the actual template pointed to by `response_pool.jsonl_path`. The files below document data provenance; editing them alone does not alter C++ runtime behavior.

| File | Contents |
|---|---|
| `operation_profiles.json` | Operation name, method, path/matching rule, latency samples, and cleaning notes |
| `service_samples.json` | AllSim probes and response snapshots (an array for Train Ticket; an object with `samples` and `provenance` for Sock Shop) |
| `latency_measurements.json` | Latency measurements and sampling conditions for the two Sock Shop AllSim scenarios |
| `delay_calibration.csv` | Raw AllSim quantiles, local duration after subtracting downstreams, service demand estimates, and truncated sample counts |
| `cpu_resource_profile.json` | Capacity source, demand conversion, calibration quality grade, and known limitations |
| `service_selection.json` | Services chosen for simulation in SemiSim, counts of remaining real services, and selection rationale |

Cross-reference [policy](../Library/resources/trainticket-multi-all-sim/policy/pod_policy.json), [operation samples](../Library/resources/trainticket-multi-all-sim/operation_profiles.json), and [capacity provenance](../Library/resources/trainticket-multi-all-sim/cpu_resource_profile.json) by service name and operation name. Operation records in Train Ticket MultiAllSim use `target_service`, whereas SemiSim and Sock Shop use `service_name`. Sock Shop CSV files additionally include `operation_name` and `alias_of`.

### Train Ticket

- MultiAllSim read queries retain sanitized Direct response templates and 100 equiprobable latency samples. Dynamic account and order paths use scoped prefixes. The gateway passes through original requests and downstream responses.
- Capacities come from CPU limits in the Multi deployment. Low-load durations were converted to core-seconds using the reference capacity (capped at 1 core). `ts-train-food-service` uses `service_demand_scale=0.44`. `station-all`, `route-by-ids`, and `contacts-account` add a 20 ms non-CPU wait with 4% probability; all other operations default to zero intrinsic wait.
- In MultiSemiSim, `config-all`, `station-all`, `route-by-ids`, and `train-food-get` reuse the R8 calibration from MultiAllSim. Unique exact-match operations use their own empirical samples while retaining reference snapshots. These parameters affect only the local processing of simulated services.

### Sock Shop

- Single-replica and multi-replica AllSim share calibration data. Response templates come from persistent-HTTP sampling of the Direct deployment. When updating common non-order operations, each was warmed up 10 times and measured 300 times, keeping 100 equiprobable samples after tail cleaning. Order, payment, and shipping probes reuse earlier data. MultiSemiSim reuses the corresponding simulated services' operations, response pools, and resource demands.
- Each replica is currently modeled at 1 core, with provisional values for unmeasured services. Calibrating `front-end` local demand subtracted one aligned downstream duration. Based on 4,000-user Direct vs. AllSim load trends after fixing timer resolution, `service_demand_scale` is set to `1.0` for `front-end` and `0.4` for `catalogue`, with zero intrinsic delay.

## Calibration Methodology and Scope

Version 2 of `cpu_resource_profile.json` records the evidence level in `provenance.quality_grade`. `service_demand_scale` documents the ratio used to convert low-load duration into CPU-contending work; the converted values are already stored in the policy file, so the runtime does not multiply by this factor again.

Low-load samples estimate baseline durations. For mixed operations, average service demand can be estimated by combining per-operation completion counts with container CPU busy time over the same sampling windows:

~~~text
CPU busy core-seconds ≈ Σ(operation completions × average service demand per operation)
~~~

Before estimating intrinsic delay, subtract separately modeled network time, downstream critical paths, and local CPU service time. Calibration and evaluation should use independent runs or pre-split non-overlapping time windows.

| Calibration Grade | Available Evidence | Interpretive Scope |
|---|---|---|
| A | Request-aligned CPU time and wait stages | Joint distribution of individual stages is observable |
| B | Operation counts, low-load latency, and container CPU time | Means can be estimated; tail distributions still rely on extra assumptions |
| C | End-to-end latency only | CPU service and other waits cannot be uniquely separated |

Validate throughput, utilization, and quantile trends against medium- and high-load observations not used in fitting. Interpreting P95 and P99 also requires accounting for actual request rate, sample size, database waits, lock contention, and garbage collection. The model does not use pressure thresholds or global latency multipliers to fit tails.

## Related Work

- [qnet: A Queueing Network Model Extraction Tool](https://www.usenix.org/legacy/event/sysml/tech/full_papers/sutton/sutton_html/) — queueing networks and resource demand
- [Performance Prediction for Service-Oriented Systems](https://www.usenix.org/publications/library/proceedings/nsdi05/tech/full_papers/stewart/stewart_html/nsdi05.html) — predicting performance from execution-time distributions and call structure
- [µqSim](https://people.csail.mit.edu/delimitrou/papers/2019.ispass.qsim.pdf) — microservice stages, queues, and call topologies
- [PerfSim](https://arxiv.org/abs/2103.08983) — building discrete-event models from endpoint, resource, and network observations
- [The Tail at Scale](https://research.google/pubs/the-tail-at-scale/) — tail latency and high-percentile response behavior
