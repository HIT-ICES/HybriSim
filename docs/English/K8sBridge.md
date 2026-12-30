# K8s Bridge Deployment and Protocol

[User Guide](README.md) · [Connection Parameters](configuration-reference.md#bridge) · [Agent Source](../K8sBridge/)

Whenever a scenario includes real `PodGroup` components, deploy both the target application and the Agent before starting the MWORKS scenario. Inside Kubernetes, the Agent discovers endpoints, executes HTTP requests, and intercepts downstream calls that need to be modeled. On the Windows side, only the external user's `HybridUserListener` runs, connected to the Agent over a persistent binary channel.

## Deployment

Run the [build and deployment scripts](../K8sBridge/scripts/) from the repository root. The Agent depends only on the Go 1.24+ standard library. Building the container image requires Docker, and deployment uses `kubectl` configured for the target cluster.

| `application` Argument | Application Namespace | Service Entry Point |
|---|---|---|
| `sock-shop` | `sock-shop` | `front-end` |
| `train-ticket` | `default` | `ts-gateway-service` |

1. Create a random token file of at least 32 bytes outside the repository. Windows and the Kubernetes Secret must use identical contents; do not commit the token. For initial creation in Bash: `(umask 077 && openssl rand -base64 48 > "$token_file")`.
2. Set `image` to your image name and run `./K8sBridge/scripts/build-image.sh "$image"`. Push the image to a registry accessible from cluster nodes, or import it directly into the nodes. The script also compiles the Linux `amd64` binary. To compile only the binary, run `./K8sBridge/scripts/build.sh` on Linux or `.\K8sBridge\scripts\build.ps1` on Windows.
3. Run `./K8sBridge/scripts/deploy.sh "$application" "$token_file" "$image"`. The `image` argument is optional and defaults to `hybrisim-k8s-bridge:dev`. The Agent deploys into the `hybrisim-bridge` namespace; each RBAC overlay grants `EndpointSlice` access to only a single application namespace. The Agent becomes ready without an active simulation session. Application workloads must be deployed separately.
4. In the environment launching Sysplorer, set `HYBRISIM_BRIDGE_TOKEN_FILE` to the Windows token file path and `HYBRISIM_BRIDGE_HOST` to a reachable node address. Alternatively, configure `bridge.token_file` and `bridge.control_host` in `sim_config.json`. `bridge.namespace` must match the application namespace, and the control service's `control_port` defaults to NodePort `30090`.

To remove the Agent and its authentication Secret, run `./K8sBridge/scripts/undeploy.sh "$application"`.

## Integrating an Application

Business Services in simulated deployments use `ClusterIP`. Inter-service HTTP requests that must be modeled should all use the following intercept URL:

~~~text
http://hybrisim-k8s-bridge.hybrisim-bridge.svc.cluster.local:8080/v1/intercept/{caller_service}/{target_service}{original_path}
~~~

Existing external application repositories can be processed with the [migration script](../K8sBridge/scripts/migrate-application-deployments.py). After installing PyYAML, pass the application name from the table above and the path to the application repository root:

~~~bash
python3 K8sBridge/scripts/migrate-application-deployments.py "$application" "$repository"
~~~

The script archives legacy simulation manifests to `deploy/deprecated/pre-bridge` or `deployment/deprecated/pre-bridge` inside the application repository. Subsequent runs still generate manifests from the original archive. Direct and Direct Multi deployments remain separate and can continue using their comparison NodePorts.

## Replica Binding and Request Path

1. Before activating a session, the Agent stably sorts Pods by name and UID. For every real service, the number of `Ready` endpoints matching `port_name` must equal `initial_count`, binding each logical replica to a fixed Pod UID and IP.
2. When a modeled packet reaches a logical replica, Windows sends `ExecuteRequest`. The Agent connects directly to the named port of the bound Pod and manages actual HTTP concurrency, connection pooling, and intercept capacity.
3. The Agent identifies `caller_service` and the calling replica from the source Pod IP of the incoming connection, turning downstream calls into `NetPackageRecord` entries in the model. The Agent finishes the original HTTP request only after the logical response travels back through the simulated network to the caller.
4. Pod replacement, loss of readiness, or replica count changes invalidate the session. During scenario switching, the runtime first rejects new requests, then cancels and drains the old session, and finally destroys itself. Frames from an old session cannot leak into a new scenario.

## Wire Protocol v1

Integers use network byte order (big-endian). Each frame consists of a 48-byte fixed header, message-specific metadata, and an optional raw HTTP body.

| Byte Offset | Field | Type |
| ---: | --- | --- |
| 0 | magic (`HBRG`) | u32 |
| 4 | major | u16 |
| 6 | message type | u16 |
| 8 | flags | u32 |
| 12 | metadata bytes | u32 |
| 16 | body bytes | u32 |
| 20 | reserved (zero) | u32 |
| 24 | session id | u64 |
| 32 | message id | u64 |
| 40 | correlation id | u64 |

Strings and byte strings are length-prefixed with a `u32` byte count, lists with a `u32` element count, and booleans are encoded as a single byte (`0` or `1`). HTTP headers are encoded as an ordered list of `(name, value)` pairs to preserve duplicate header fields. Decoders must validate lengths and allocation limits before allocating memory, and reject trailing bytes, invalid UTF-8, unknown enums, and oversized fields. A major-version mismatch terminates the session, and receiving an unknown message during an active session is treated as a protocol error.

| ID | Message |
| ---: | --- |
| 1 | ClientHello |
| 2 | AgentHello |
| 3 | RegisterManifest |
| 4 | TargetSnapshot |
| 5 | ActivateSession |
| 6 | SessionReady |
| 7 | Heartbeat |
| 8 | HeartbeatAck |
| 9 | CreditUpdate |
| 10 | CancelSession |
| 11 | SessionDrained |
| 12 | ProtocolError |
| 13 | TopologyInvalidated |
| 20 | ExecuteRequest |
| 21 | ExecuteResult |
| 22 | CancelExecute |
| 23 | ExecuteCancelled |
| 24 | InterceptRequest |
| 25 | CompleteIntercept |
| 26 | CancelIntercept |
| 27 | InterceptCancelled |
| 28 | DiagnosticsSnapshot |
