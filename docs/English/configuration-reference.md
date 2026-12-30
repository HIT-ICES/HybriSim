# Configuration Reference

[User Guide](README.md) · [Models and Scenarios](models-and-scenarios.md) · [Scenario Resources](../Library/resources/)

## Files and Override Order

Input resources use relative paths. The runtime searches `Library/resources/{ScenarioDir}/` first and falls back to [default](../Library/resources/default/) only when a file does not exist. An empty `ScenarioDir` also selects `default`. Using the scenario directory name directly is recommended, though the runtime does not strictly restrict it to a single directory level. **Fallback operates per whole file**, so any overridden file must contain all entries required by the scenario.

| Configuration | Default Relative Path | Path Override Variable |
|---|---|---|
| [Runtime and Connection](#runtime-and-connection) | `sim_config.json` | `CNS_SIM_CONFIG_FILE` |
| [Users and Requests](#users-and-requests) | `policy/user_policy.json` | `CNS_USER_POLICY_FILE` |
| [Services and Replicas](#services-and-replicas) | `policy/pod_policy.json` | `CNS_POD_POLICY_FILE` |
| [Service Dispatch](#service-dispatch) | `policy/topology.json` | `CNS_TOPOLOGY_FILE` |
| [Address Translation](#address-translation) | `policy/nat_policy.json` | `CNS_NAT_POLICY_FILE` |
| [Statistics](#statistics) | `policy/stats_policy.json` | None |
| [Packet Persistence](#packet-persistence) | `policy/packet_data_policy.json` | None |
| [Distributions and Data Pools](#distributions-and-data-pools) | `jsonl_path` in policies | None |

- `CNS_*` override values must also be relative resource paths. Re-initialize the scenario after changing policies, data pools, or override paths.
- JSON does not support comments. Duplicate keys, missing required fields, type mismatches, or out-of-range values typically fail loading and may terminate the solver. Runtime, Bridge, user, and service group objects accept only documented fields. `mode` must be explicitly `real` or `simulated`, and fields specific to the two modes cannot be mixed. Use exact enum spellings from the tables below.
- Set `HYBRISIM_REQUEST_TRACE_FILE` to append request events. The path is fixed the first time tracing is used in the process; tracing is disabled by default.

## Runtime and Connection

The root object of `sim_config.json` may be empty in AllSim scenarios. `bridge` may also be omitted when real users exist but all services are simulated.

| Key | Type | Default | Range / Semantics |
|---|---|---:|---|
| `random_seed` | non-negative int (`uint64`) | `5489` | Resets the deterministic RNG on scenario initialization |
| `runtime_worker_count` | integer | `256` | `1..8192`; shared worker threads for simulated Pod compute and packet prep (real HTTP waits do not occupy this pool) |
| `runtime_max_queued_tasks` | integer | `65536` | `1..10000000`; wait-queue capacity for the global worker pool |
| `packet_fixed_overhead_bytes` | integer | `40` | `0..65535`; fixed wire bytes added to each modeled packet |
| `bridge` | object | Required with real `PodGroup` | Session, auth, capacity, and threading config between MWORKS and the K8s Bridge Agent |

A modeled packet's wire size is the sum of body bytes, encoded headers, and fixed overhead; `method`, `path`, and `status` are excluded. The host compute thread pool is independent of the HTTP connection pool managed by the Agent.

### bridge

| Key | Type | Default | Range / Semantics |
|---|---|---:|---|
| `control_host` | non-empty string | None | K8s node address hosting the Agent Control NodePort; overridden by `HYBRISIM_BRIDGE_HOST` |
| `control_port` | integer | `30090` | `1..65535` |
| `namespace` | non-empty string | None | Namespace containing real target Services for this scenario |
| `token_file` | non-empty string | None | Shared auth token file; inject via `HYBRISIM_BRIDGE_TOKEN_FILE` and keep out of git |
| `lane_count` | integer | `4` | `1..16`; full-duplex lanes advertised to the Agent during handshake |
| `connect_timeout_ms` | integer | `5000` | `100..120000`; per-lane TCP connect timeout |
| `handshake_timeout_ms` | integer | `10000` | `100..120000`; total timeout for registration, Pod binding, and session activation |
| `drain_timeout_ms` | integer | `2000` | `0..120000`; cancel and drain limit when switching scenarios |
| `max_frame_bytes` | integer | `16777216` | `4096..268435456`; max size of a single wire frame |
| `max_body_bytes` | integer | `16777216` | `1..268435456`; max request or response body size |
| `send_queue_frames_per_lane` | integer | `8192` | `1..1000000`; bounded send queue per lane |
| `completion_threads` | integer | `4` | `1..64`; threads dispatching protocol completions into the runtime |
| `completion_queue_capacity` | integer | `32768` | `1..1000000`; bounded completion queue |

`HYBRISIM_BRIDGE_CLIENT_INSTANCE` optionally sets the client identifier. Windows manages multiple persistent connections over a single IOCP; bundled scenarios typically use 4 or 8 lanes. See [K8s Bridge](K8sBridge.md) for tokens, endpoint binding, and session lifecycle.

## Users and Requests

The root object of `policy/user_policy.json` must contain a `users` array. Each `user_name` must be non-empty and unique. The $i$-th sub-user uses source port `lo + i - 1`, in a separate address space from VM NAT ports.

| Key | Type | Required / Default | Constraints and Behavior |
|---|---|---|---|
| `user_name` | string | Required | Case-sensitive lookup key for Modelica `UserName` |
| `mode` | string | Required | `real` or `simulated` |
| `ip` | 4-int array | Required | Each octet in `0..255` |
| `count` | integer | Default `1` | At least `1`; number of sub-users created |
| `source_port_range` | 2-int array | Default `[49152,65535]` | Ports `1..65535`, `lo <= hi`, range size at least `count` |

### Simulated Users

Place the following fields directly on `users[]`. Request headers come from request-pool records; standalone `header_pool` is not supported.

| Key | Type | Required / Default | Constraints and Behavior |
|---|---|---|---|
| `response_timeout_s` | number | Required | `>= 0`; final response timeout in model time |
| `outstanding_buffer_size` | integer | Required | `> 0`; capacity of the C++ outstanding table |
| `target_service_name` | string | Required | Initial target service for each generated request |
| `request_pool` | Pool object | Required | Simulated request data pool |
| `interval` | Distribution object | Required | Send interval (seconds); minimum possible value must be `> 0` |
| `duration` | object | Optional | Send window |
| `duration.start` | number | Default `0` | Model time, `>= 0` |
| `duration.end` | number | Default `-1` | `< 0` means unbounded; otherwise must be `> start` |

The first packet is sent at `duration.start` plus the first sampled `interval`. When the outstanding table is full, generation pauses and retries on subsequent ticks. Overdue users retain their schedule and can send immediately once a slot frees up.

### Real Users

| Key | Type | Required / Default | Constraints and Behavior |
|---|---|---|---|
| `real` | object | Required | Listener configuration |
| `real.listener_port` | integer | Required | `1..65535`; checked for conflicts with other real Users at init |
| `real.request_timeout_s` | number | Default `30` | `> 0`; host wall-clock timeout for external HTTP requests |
| `real.fallback_target_service` | string | Optional | Fallback target service name in policy; HTTP path must still include the target service |

The listener binds to `0.0.0.0:listener_port` on all interfaces. Business paths follow `/{user_index}/{target_service}{path}`, where `user_index` runs from `1` to `count` and `target_service` must match a registered `service_name`. Request method, path, body, and forwardable headers enter the model, and the final response writes back to the original connection. `/health` only checks listener status. Missing target services return HTTP `404`; timeouts return HTTP `504` with `request timeout`. Wall-clock timers continue running even when the simulation is paused.

## Distributions and Data Pools

### Distribution

Each distribution object accepts only fields for its type. All numbers must be finite and non-negative. `interval` and `intrinsic_delay` use model seconds; `service_demand` uses CPU core-seconds. The minimum possible value of a send `interval` must be strictly greater than `0`.

| Key | Type | Default | Applicable Distribution / Notes |
|---|---|---:|---|
| `distribution` | string | None | Strictly `empirical`, `normal`, `fixed`, or `uniform`; unknown values fail immediately |
| `value` | number | None | Constant return value for `fixed` |
| `min`, `max` | number | None | Bounds for `uniform` and truncation bounds for `normal` (`0 <= min <= max`) |
| `mean`, `stddev` | number | None | Mean and standard deviation for `normal` (`min <= mean <= max`, `stddev > 0`) |
| `samples` | number array | None | Required and non-empty for `empirical`; each item finite and non-negative |

### Pool

| Key | Type | Required / Default | Notes |
|---|---|---|---|
| `jsonl_path` | string | Required | Resource path relative to the scenario dir; falls back per whole file to `default` |
| `mode` | string | Required for User `request_pool`; Pod Pool defaults to `round_robin` | `round_robin` or `random` |

Within the same scenario generation, identical `(jsonl_path, mode)` pairs share an in-memory pool. Both modes select records from the logical request key, ensuring reproducibility for a fixed seed and input regardless of thread scheduling order.

### JSONL Packets

Blank lines and full-line comments starting with `#` (after optional whitespace) are allowed. Each file must contain at least one parseable record, with one JSON object per data line.

| Field | Type | Default | Notes |
|---|---|---|---|
| `body` | string or `null` | empty string | Opaque payload body (may contain JSON text) |
| `header` | string or `null` | None | String content should represent a JSON object |
| `status` | integer | `200` | Common in response pools; reader does not enforce HTTP range (use `100..599`; requests normally keep `200`) |
| `method` | string | empty | HTTP method; when empty, real Pods use `default_method` |
| `path` | string | empty | HTTP path; also used for simulated operation matching |

- New data should use string or `null` for `body` and `header`. Legacy non-string bodies are serialized, and headers accept raw JSON objects. Headers that fail to parse as objects are treated as omitted. Wrong types for `status`, `method`, or `path` fall back to defaults, unknown fields are ignored, and empty objects use all defaults.
- Duplicate request/response headers are encoded as string arrays (preserving multiple `Set-Cookie` headers). `Host`, `Content-Length`, hop-by-hop headers, framing headers, internal fields, and invalid/oversized fields are filtered out. Legacy `X-Sim-Header` is no longer merged or forwarded.
- The [Bridge executor](../K8sBridge/internal/executor/executor.go) constructs requests using the received method and body. Leave `body` empty when no body is needed.

## Services and Replicas

The root object of `policy/pod_policy.json` must contain a `pod_groups` array. Each `pod_group_name` must be non-empty and unique; multiple groups may serve the same `service_name`.

| Key | Type | Required / Default | Constraints and Behavior |
|---|---|---|---|
| `pod_group_name` | string | Required | Lookup key for Modelica `PodGroupName` |
| `service_name` | string | Required | Target service provided by this group |
| `map_port` | integer | Required | Internal VM routing port; Modelica requires `1..49151`, unique per VM |
| `selection_policy` | string | Default `round_robin` | Intra-group replica selection: `round_robin` or `random` |
| `mode` | string | Required | Strictly `real` or `simulated` |
| `initial_count` | integer | `simulated` defaults to `1`; `real` required | At least `1`; for `real`, must exactly match the Service's `Ready` endpoint count at start |

`round_robin` maintains a per-group cursor; `random` selects replicas by the logical key mapped from `request_id`. Unknown values fail at load time.

### `real` Object for Real Services

| Key | Type | Required / Default | Constraints and Behavior |
|---|---|---|---|
| `port_name` | non-empty string | Default `http` | Named Service port resolved by the Agent from `EndpointSlice` |
| `request_timeout_s` | number | Default `5` | `> 0`; host wall-clock timeout for real HTTP execution |
| `default_method` | string | Default `POST` | Used when `payload.method` is empty; set to match the target service (e.g., `GET` or `POST`) |

The Agent binds replicas to ready Pods via `EndpointSlice`. Protocol errors, timeouts, or rejections produce failure responses and increment diagnostics. Valid HTTP 4xx and 5xx responses from real services preserve their original status, forwardable headers, and body.

### `simulated` Object for Simulated Services

| Key | Type | Required / Default | Constraints and Behavior |
|---|---|---|---|
| `has_downstream` | boolean | Default `false` | Must strictly equal whether `downstreams` is non-empty |
| `downstreams` | Downstream array | Default empty | Service-level default downstream chain |
| `downstream_mode` | string | Default `sequential_all` | `sequential_all` or `random_one`; invalid values fail immediately |
| `downstream_timeout_s` | number | Default `30` | Finite and `> 0`; independent model-time timeout per downstream stage |
| `response_pool` | Pool object | Required | Service-level response pool (still required even when `operations` covers all paths) |
| `resource` | Resource object | Required | Finite processing capacity per simulated Pod replica |
| `performance` | Performance object | Required | Service-level default local execution cost |
| `operations` | non-empty Operation array | Optional | Overrides service behavior by method/path; must contain exactly one `default` rule |

When service-level `downstreams` is non-empty, `has_downstream` must be explicitly `true`. Without `operations`, the service-level downstream chain runs. When `operations` is defined, matched items use their own downstream and response policies and may inherit `performance` from the service level.

### Downstream Calls

Service-level `simulated.downstreams` and operation-level `operations[].downstreams` share the same schema:

| Key | Type | Required / Default | Behavior |
|---|---|---|---|
| `service_name` | string | Required | Downstream target service |
| `forward_input` | boolean | Default `false` | When `true`, copies the original input payload received by this service |
| `pool` | Pool object | Required when `forward_input=false` | Generates request payload for the downstream call |
| `method` | string | Default empty | Overrides downstream payload method when non-empty |
| `path` | string | Default empty | Overrides downstream payload path when non-empty |

`sequential_all` waits for each downstream in array order. Every stage with `forward_input=true` copies the original request received by the service; use a separate `pool` if a later stage needs different content. `random_one` selects one downstream using the logical request key. Each stage is timed independently; on timeout it returns HTTP `504` with `simulated downstream timeout` and discards any late response.

### Operation Matching and Responses

| Key | Type | Required / Default | Constraints and Behavior |
|---|---|---|---|
| `name` | non-empty string | Required | Unique within the service; used in match diagnostics, error messages, and DEBUG logs |
| `match` | object | Required | Matching rule |
| `match.default` | boolean | Default `false` | Cannot be combined with `method`, `path`, or `path_prefix` when `true` |
| `match.method` | string | Default empty | Optional HTTP method condition (case-insensitive) |
| `match.path` | string | Default empty | Exact, case-sensitive match after stripping query string |
| `match.path_prefix` | string | Default empty | Prefix, case-sensitive match after stripping query string |
| `response_mode` | string | Default `generated` | Strictly `generated` or `passthrough`; invalid values fail immediately |
| `response_pool` | Pool object | Required for `generated` | Generates the final response returned upstream |
| `performance` | Performance object | Optional | Overrides service-level execution cost when present |
| `downstreams` | Downstream array | Default empty | Downstreams for this operation |
| `downstream_mode` | string | Default `sequential_all` | `sequential_all` or `random_one` |

- Exactly one `default=true` rule acts as fallback. Every other rule must specify either non-empty `path` or `path_prefix` (mutually exclusive); `method` cannot match alone.
- Non-default rules match in array order (first match wins). List specific paths before broader prefixes. Loading fails if an earlier rule completely shadows a later rule on both method and path.
- `generated` produces the final response from the operation's `response_pool` after downstreams complete. `passthrough` requires at least one downstream, returns the last downstream's response, and may omit the operation-level `response_pool`.

### Resources and Execution Cost

`resource` applies independently to each simulated replica.

| Key | Type | Required / Default | Constraints and Semantics |
|---|---|---|---|
| `capacity_cores` | number | Required | Finite and `> 0`; CPU capacity per replica |
| `max_cores_per_request` | number | Default `1` | Finite and `> 0`; max processing rate for a single request |

`performance` defines local execution cost (required at service level, overridable per operation).

| Key | Type | Required / Default | Constraints and Semantics |
|---|---|---|---|
| `service_demand` | Distribution object | Required | `core-second/request`; actual local resource work |
| `intrinsic_delay` | Distribution object | Default `fixed 0` | `second/request`; intrinsic wait that does not consume local CPU |

Only local work consumes CPU; both intrinsic waits and downstream waits release capacity, and ingress service demand is not re-charged when sub-calls return. Legacy `cpu`, `delay`, `pressure_work_s`, and pressure-threshold fields are rejected. See [Performance and Calibration](performance-and-calibration.md) for calculations and data provenance.

## Service Dispatch

`policy/topology.json` selects which service group handles a call once the target service is known. Whether a call is issued is governed by real service code or simulated policies.

| Key | Type | Required / Default | Notes |
|---|---|---|---|
| `links` | array | Required | Sidecar dispatch rules from upstream service to target service |
| `links[].from` | string | Required | Upstream `service_name` |
| `links[].to` | string | Required | Target `service_name` |
| `links[].policy` | string | Default `round_robin` | `round_robin` or `random` |
| `ingress` | array | Optional | Ingress dispatch rules to target services |
| `ingress[].service_name` | string | Required | Entry target service |
| `ingress[].policy` | string | Default `round_robin` | `round_robin` or `random` |

Duplicate `(from, to)` pairs or ingress service names fail at load time. Missing rules warn once and fall back to `round_robin`. Invalid `policy` values may fail only on first dispatch. Built-in scenarios use default round-robin, maintaining an independent cursor per ingress service or service pair. `random` consumes the scenario RNG stream; reproducibility requires keeping both seed and event order identical.

## Address Translation

`policy/nat_policy.json` controls dynamic port reclamation on VMs.

| Key | Type | Default | Notes |
|---|---|---:|---|
| `nat_timeout_s` | number | `30` | Finite and `> 0`; idle timeout in model time for unused NAT mappings |

Dynamic ports are fixed to `49152..65535`; mappings are released only when idle time strictly exceeds the threshold. Read errors, type mismatches, or invalid numbers warn and fall back to `30` seconds.

## Statistics

`policy/stats_policy.json` controls final archiving. DuckDB accepts all time slots during runtime. See [Statistics and Archiving](statistics-and-archiving.md) for queries, file format, and recovery.

| Key | Type | Default | Time Domain and Behavior |
|---|---|---:|---|
| `save_interval_s` | number | `0` | Model-time slot filter for final Parquet (`0` retains all slots) |
| `flush_directory` | string | `logs/stats/` | Directory for DuckDB temp files and Parquet archives, relative to Sysplorer's working directory |

The interval must be finite and non-negative, and the directory must be non-empty. Invalid values warn and revert the field to its default; type-read errors revert the entire config to defaults. Under default safety checks, missing files or JSON syntax errors abort initialization. Legacy `check_interval_s` and `expiry_interval_s` are deprecated.

## Packet Persistence

`policy/packet_data_policy.json` controls snapshots of active packets.

| Key | Type | Default | Time Domain and Behavior |
|---|---|---:|---|
| `flush_interval_s` | number | `0` | Host wall-clock interval; `<= 0` disables the background thread |
| `flush_directory` | string | `logs/` | Output directory relative to Sysplorer's working directory |

Read failures fall back to defaults. The reader does not strictly validate interval values or empty directories, so use finite non-negative numbers and explicit directories. Each line in `packet_data_{host_timestamp}.jsonl` contains `uuid` and `data` (with `body`, `header`, `status`, `method`, and `path`).

The background thread writes only packets that have been read, marked `used` and `dirty`, and are still present in `PacketDataStore`. Short-lived packets may be freed before polling. Even when the background thread is disabled, surviving `used` entries may still be flushed on termination. Shortening the interval does not guarantee a complete audit trail; complete capture requires tracing lifecycle events.

**Packet files are stored in plaintext.** Headers may contain `Authorization` or `Cookie`, and bodies may contain account or business data. Restrict access to the output directory and sanitize files before sharing.
