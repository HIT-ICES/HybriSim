# K8s Bridge 部署与协议

[使用指南](README.md) · [连接参数](配置参考.md#bridge) · [Agent 源码](../K8sBridge/)

只要场景包含真实 PodGroup，就要在启动 MWORKS 场景前部署应用和 Agent。Agent 在 Kubernetes 内发现端点、执行 HTTP 请求并拦截需建模的下游调用。Windows 端只保留外部用户的 `HybridUserListener`，通过持久二进制通道连接 Agent。

## 部署

[构建与部署脚本](../K8sBridge/scripts/) 从仓库根目录运行。Agent 仅依赖 Go 1.24 及以上的标准库。构建镜像需要 Docker，部署使用已连接目标集群的 `kubectl`。

| 部署参数 `application` | 应用命名空间 | 业务入口 |
|---|---|---|
| `sock-shop` | `sock-shop` | `front-end` |
| `train-ticket` | `default` | `ts-gateway-service` |

1. 在仓库外准备至少 32 字节的随机令牌文件。Windows 与 Kubernetes Secret 使用相同内容，令牌不入库。首次生成可在 Bash 中对新的文件路径执行 `(umask 077 && openssl rand -base64 48 > "$token_file")`。
2. 将 `image` 设为镜像名，运行 `./K8sBridge/scripts/build-image.sh "$image"`。将镜像推送到节点可访问的镜像仓库，或导入集群节点。脚本同时编译 Linux amd64 二进制文件。若只编译程序，在 Linux 运行 `./K8sBridge/scripts/build.sh`，在 Windows 运行 `.\K8sBridge\scripts\build.ps1`。
3. 运行 `./K8sBridge/scripts/deploy.sh "$application" "$token_file" "$image"`。镜像参数可省略，默认为 `hybrisim-k8s-bridge:dev`。Agent 部署在 `hybrisim-bridge`，每套 RBAC 只授予一个应用命名空间的 EndpointSlice 访问权。Agent 就绪无需活动仿真会话。应用工作负载须单独部署。
4. 在启动 Sysplorer 的环境中，将 `HYBRISIM_BRIDGE_TOKEN_FILE` 设为 Windows 令牌文件路径，`HYBRISIM_BRIDGE_HOST` 设为可达节点地址。也可使用 `sim_config.json` 中的 `bridge.token_file`、`bridge.control_host`。`bridge.namespace` 与应用命名空间一致，控制服务的 `control_port` 默认为 NodePort `30090`。

移除 Agent 及其鉴权 Secret 时运行 `./K8sBridge/scripts/undeploy.sh "$application"`。

## 接入应用

仿真部署中的业务 Service 使用 ClusterIP。需要建模的服务间 HTTP 请求统一使用下列拦截地址。

~~~text
http://hybrisim-k8s-bridge.hybrisim-bridge.svc.cluster.local:8080/v1/intercept/{caller_service}/{target_service}{original_path}
~~~

已有外部应用仓库可用[迁移脚本](../K8sBridge/scripts/migrate-application-deployments.py)处理。安装 PyYAML 后，传入上表中的应用名及对应应用仓库根目录。

~~~bash
python3 K8sBridge/scripts/migrate-application-deployments.py "$application" "$repository"
~~~

脚本将旧仿真清单归档至应用的 `deploy/deprecated/pre-bridge` 或 `deployment/deprecated/pre-bridge`。再次运行时仍用原归档生成清单。Direct 和 Direct Multi 部署保持独立，可继续使用对照用 NodePort。

## 副本绑定与请求路径

1. 激活会话前，Agent 按 Pod 名称和 UID 稳定排序。每个真实服务的 `port_name` 对应的 Ready 端点数必须等于 `initial_count`，每个逻辑副本绑定一个确定的 Pod UID/IP。
2. 模型包到达逻辑副本后，Windows 发送 `ExecuteRequest`。Agent 直接访问绑定 Pod 的命名端口，管理真实 HTTP 并发、连接池和拦截容量。
3. Agent 通过连接源 Pod IP 确认 `caller_service` 和调用副本，将下游调用转为模型中的 `NetPackageRecord`。逻辑响应经仿真网络返回调用方后，Agent 才结束原 HTTP 请求。
4. Pod 替换、就绪状态丢失或副本数变化会使会话失效。切换场景时先拒绝新请求，再取消并排空旧会话，最后销毁运行时。旧会话的帧不会进入新场景。

## 通信协议 v1

整数使用网络字节序。每帧由 48 字节固定头、消息专用元数据和可选的原始 HTTP 正文组成。

| 字节偏移 | 字段 | 类型 |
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

字符串和字节串以 `u32` 字节数开头，列表以 `u32` 元素数开头，布尔值为一个字节的 0 或 1。HTTP 头按有序 `(name, value)` 列表编码，保留重复字段。解码器须在分配前检查长度和分配上限，拒绝尾随字节、无效 UTF-8、未知枚举和超限字段。主版本不一致时终止会话，活动会话中收到未知消息视为协议错误。

| 编号 | 消息 |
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
