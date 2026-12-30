model IngressGateway "用户入口网关 - 首个微服务的负载均衡"
  annotation(__MWORKS(version="2025b"), Icon(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2}),graphics = {Polygon(origin={0,0},
fillColor={255,200,150},
fillPattern=FillPattern.Solid,
points={{100,0},{70,70},{0,100},{-70,70},{-100,0},{-70,-70},{0,-100},{70,-70}}), Text(origin={0,120},
lineColor={0,0,0},
extent={{-97,17},{97,-17}},
textString="INGRESS",
textStyle={TextStyle.None},
textColor={0,0,0}), Text(origin={0,-118},
lineColor={0,0,0},
extent={{-177.25,14},{177.25,-14}},
textString="%UserName",
textStyle={TextStyle.None},
textColor={0,0,0}), Ellipse(origin={0,0},
fillColor={255,255,255},
fillPattern=FillPattern.Solid,
extent={{-50,50},{50,-50}})}));

  import Functions.Statistics;

  parameter String UserName "关联的用户名（用于查找目标服务）";

  Connectors.NetworkCable networkCableToUpper "连接 User 侧" 
    annotation (Placement(transformation(origin={-100,0},
      extent={{-10,-10},{10,10}})));

  Connectors.NetworkCable networkCableToLower "连接 NetworkGateway 侧" 
    annotation (Placement(transformation(origin={100,0},
      extent={{-10,-10},{10,10}})));

  // 状态统计
  discrete Integer StatusTotalRequestsDispatched(start=0) "累计调度的请求数";
  discrete Integer StatusTotalResponsesRelayed(start=0) "累计透传的响应数";
  discrete Real StatusTotalRequestBytes(start=0) "累计转发的请求字节数";
  discrete Real StatusTotalResponseBytes(start=0) "累计转发的响应字节数";

protected
  final String _statsTag = "ingress-" + getInstanceName();
  final parameter Integer _statsCount = 39;
  discrete Real _statsSchemaCred(start=0);
  discrete Real _statsValues[_statsCount];
  discrete Integer _workerCount;
  discrete Integer _workerActiveTasks;
  discrete Integer _workerRunningTasks;
  discrete Integer _workerQueuedTasks;
  discrete Integer _workerMaxQueuedTasks;
  discrete Real _workerSubmittedTasks;
  discrete Real _workerCompletedTasks;
  discrete Real _workerAverageQueueWaitMs;
  discrete Real _workerMaxQueueWaitMs;
  discrete Integer _bridgeState;
  discrete Real _bridgeSessionId;
  discrete Integer _bridgeExecuteActive;
  discrete Real _bridgeExecuteSubmitted;
  discrete Real _bridgeExecuteCompleted;
  discrete Real _bridgeInterceptReceived;
  discrete Real _bridgeInterceptCompleted;
  discrete Real _bridgeProtocolFailures;
  discrete Integer _bridgeCompletionPending;
  discrete Real _bridgeExecuteRttMsTotal;
  discrete Real _bridgeExecuteRttMsMax;
  discrete Real _bridgeAgentQueueMsTotal;
  discrete Real _bridgeAgentQueueMsMax;
  discrete Real _bridgeAgentConnectMsTotal;
  discrete Real _bridgeAgentConnectMsMax;
  discrete Real _bridgeAgentTransferMsTotal;
  discrete Real _bridgeAgentTransferMsMax;
  discrete Real _bridgeInterceptTurnaroundMsTotal;
  discrete Real _bridgeInterceptTurnaroundMsMax;
  discrete Real _bridgeBytesSent;
  discrete Real _bridgeBytesReceived;
  discrete Real _bridgeFramesSent;
  discrete Real _bridgeFramesReceived;
  discrete Real _bridgeIocpWakeups;
  discrete Real _bridgeSendQueueRejections;
  discrete String _targetServiceName "从用户策略加载的目标服务名";
  discrete Real _decidedIpTo "调度决策的目的IP";
  discrete Integer _decidedPortTo "调度决策的目的端口";
  discrete Records.NetPackageRecord _inPkg "临时包变量";
  discrete Boolean _snapshotOk;
  discrete Real _ipFrom;
  discrete Real _ipTo;
  discrete Integer _portFrom;
  discrete Integer _portTo;
  discrete Integer _pkgId;
  discrete Real _payloadSize;
  discrete Real _timestamp;
  discrete Real _requestId;
  discrete Real _payloadId;
  discrete Integer _downEgressCount "本 tick 转发到下游的包数量（也是下游发送数组写入索引）";
  discrete Integer _upEgressCount "本 tick 转发到上游的包数量（也是上游返回数组写入索引）";
  discrete Integer _reqDispatched "请求调度累加器";
  discrete Real _reqBytes "请求字节累加器";
  discrete Integer _respRelayed "响应透传累加器";
  discrete Real _respBytes "响应字节累加器";

equation
  // 透传 IP 凭证和版本号，使网关能识别用户 IP
  networkCableToLower.LowerConnected = true;
  networkCableToLower.IpsOfConnectorCred = networkCableToUpper.IpsOfConnectorCred;
  networkCableToLower.IpsVersion = networkCableToUpper.IpsVersion;

algorithm
  when initial() then
    assert(UserName <> "", "IngressGateway: UserName must be specified.");

    // 注册统计 schema
    _statsSchemaCred := Functions.Statistics.RegisterStatsSchema(
      _statsTag, "total_requests_dispatched|total_responses_relayed|total_request_bytes|total_response_bytes|packet_data_entries|worker_count|worker_active_tasks|worker_running_tasks|worker_queued_tasks|worker_max_queued_tasks|worker_submitted_tasks|worker_completed_tasks|worker_average_queue_wait_ms|worker_max_queue_wait_ms|bridge_state|bridge_session_id|bridge_execute_active|bridge_execute_submitted|bridge_execute_completed|bridge_intercept_received|bridge_intercept_completed|bridge_protocol_failures|bridge_completion_pending|bridge_execute_rtt_ms_total|bridge_execute_rtt_ms_max|bridge_agent_queue_ms_total|bridge_agent_queue_ms_max|bridge_agent_connect_ms_total|bridge_agent_connect_ms_max|bridge_agent_transfer_ms_total|bridge_agent_transfer_ms_max|bridge_intercept_turnaround_ms_total|bridge_intercept_turnaround_ms_max|bridge_bytes_sent|bridge_bytes_received|bridge_frames_sent|bridge_frames_received|bridge_iocp_wakeups|bridge_send_queue_rejections");
    assert(_statsSchemaCred > 0, "IngressGateway: failed to register statistics schema.");

    // 初始化输出包数组为空，计数置 0
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      networkCableToUpper.PkgsToLower[_i] := hybrisim.EMPTY_PKG;
      networkCableToLower.PkgsToUpper[_i] := hybrisim.EMPTY_PKG;
    end for;
    networkCableToUpper.PkgCountToLower := 0;
    networkCableToLower.PkgCountToUpper := 0;
  end when;

  when sample(0, TICK_TIME) then
    // A. User → NetworkGateway: 遍历上游接收的包数组，逐个调度决策后转发
    _reqDispatched := pre(StatusTotalRequestsDispatched);
    _reqBytes := pre(StatusTotalRequestBytes);
    _downEgressCount := 0;
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      if _i <= pre(networkCableToUpper.PkgCountToUpper) then
        _inPkg := pre(networkCableToUpper.PkgsToUpper[_i]);
        (_snapshotOk, _ipFrom, _ipTo, _portFrom, _portTo, _pkgId,
          _payloadSize, _timestamp, _requestId, _payloadId) :=
          Functions.PacketRecord.GetFields(_inPkg);

        // 防御：PkgCount 与包槽位可能在高并发/终止边界出现短暂不一致。
        // 只能用包身份字段判断是否为空包：EMPTY_PKG 的 RequestID/PayloadID 均为 0。
        // 注意：路由决策前/下游调用中，IpTo/PortTo/PkgId/PayloadSize 等字段都可能合法地为 0，不能用它们判定无效。
        if _snapshotOk and _requestId > 0 and _payloadId > 0 then
          // Per-packet 目标服务查找（支持真实用户动态指定目标服务）
          _targetServiceName := Functions.IngressDispatchPolicy.GetTargetServiceForPacket(
            UserName, _requestId);

          // 调用 C++ 层公共调度逻辑选择目标 PodGroup
          (_decidedIpTo, _decidedPortTo) := Functions.IngressDispatchPolicy.Decide(
            _targetServiceName,
            _ipFrom,
            _portFrom,
            _pkgId,
            _payloadSize,
            _timestamp);

          // 重写 IpTo/PortTo 后转发
          _downEgressCount := _downEgressCount + 1;
          networkCableToLower.PkgsToUpper[_downEgressCount] := Functions.PacketRecord.RewriteFieldsInPlace(
            _inPkg,
            _ipFrom,
            _decidedIpTo,
            _portFrom,
            _decidedPortTo,
            _timestamp);
          _reqDispatched := _reqDispatched + 1;
          _reqBytes := _reqBytes + _payloadSize;
        else
          Functions.PacketRecord.Destroy(_inPkg);
          networkCableToLower.PkgsToUpper[_i] := hybrisim.EMPTY_PKG;
        end if;
      else
        networkCableToLower.PkgsToUpper[_i] := hybrisim.EMPTY_PKG;
      end if;
    end for;
    networkCableToLower.PkgCountToUpper := _downEgressCount;

    // B. NetworkGateway → User: 遍历下游接收的响应数组，逐个透传
    _respRelayed := pre(StatusTotalResponsesRelayed);
    _respBytes := pre(StatusTotalResponseBytes);
    _upEgressCount := 0;
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      if _i <= pre(networkCableToLower.PkgCountToLower) then
        _inPkg := pre(networkCableToLower.PkgsToLower[_i]);
        _upEgressCount := _upEgressCount + 1;
        networkCableToUpper.PkgsToLower[_upEgressCount] := _inPkg;
        _respRelayed := _respRelayed + 1;
        _respBytes := _respBytes + Functions.PacketRecord.GetPayloadSize(_inPkg);
      else
        networkCableToUpper.PkgsToLower[_i] := hybrisim.EMPTY_PKG;
      end if;
    end for;
    networkCableToUpper.PkgCountToLower := _upEgressCount;

    StatusTotalRequestsDispatched := _reqDispatched;
    StatusTotalRequestBytes := _reqBytes;
    StatusTotalResponsesRelayed := _respRelayed;
    StatusTotalResponseBytes := _respBytes;
  end when;

  // 按固定仿真时间间隔上报统计信息
  when sample(0, STATS_REPORT_INTERVAL) then
    (_workerCount, _workerActiveTasks, _workerRunningTasks,
      _workerQueuedTasks, _workerMaxQueuedTasks, _workerSubmittedTasks,
      _workerCompletedTasks, _workerAverageQueueWaitMs,
      _workerMaxQueueWaitMs) := Functions.GlobalThreadPool.GetDiagnostics();
    (_bridgeState, _bridgeSessionId, _bridgeExecuteActive,
      _bridgeExecuteSubmitted, _bridgeExecuteCompleted,
      _bridgeInterceptReceived, _bridgeInterceptCompleted,
      _bridgeProtocolFailures, _bridgeCompletionPending,
      _bridgeExecuteRttMsTotal, _bridgeExecuteRttMsMax,
      _bridgeAgentQueueMsTotal, _bridgeAgentQueueMsMax,
      _bridgeAgentConnectMsTotal, _bridgeAgentConnectMsMax,
      _bridgeAgentTransferMsTotal, _bridgeAgentTransferMsMax,
      _bridgeInterceptTurnaroundMsTotal, _bridgeInterceptTurnaroundMsMax,
      _bridgeBytesSent, _bridgeBytesReceived,
      _bridgeFramesSent, _bridgeFramesReceived, _bridgeIocpWakeups,
      _bridgeSendQueueRejections) :=
      Functions.BridgeTransport.GetDiagnostics();
    _statsValues := {StatusTotalRequestsDispatched, StatusTotalResponsesRelayed,
      StatusTotalRequestBytes, StatusTotalResponseBytes,
      Functions.PacketData.Size(), _workerCount, _workerActiveTasks,
      _workerRunningTasks, _workerQueuedTasks, _workerMaxQueuedTasks,
      _workerSubmittedTasks, _workerCompletedTasks,
      _workerAverageQueueWaitMs, _workerMaxQueueWaitMs,
      _bridgeState, _bridgeSessionId, _bridgeExecuteActive,
      _bridgeExecuteSubmitted, _bridgeExecuteCompleted,
      _bridgeInterceptReceived, _bridgeInterceptCompleted,
      _bridgeProtocolFailures, _bridgeCompletionPending,
      _bridgeExecuteRttMsTotal, _bridgeExecuteRttMsMax,
      _bridgeAgentQueueMsTotal, _bridgeAgentQueueMsMax,
      _bridgeAgentConnectMsTotal, _bridgeAgentConnectMsMax,
      _bridgeAgentTransferMsTotal, _bridgeAgentTransferMsMax,
      _bridgeInterceptTurnaroundMsTotal, _bridgeInterceptTurnaroundMsMax,
      _bridgeBytesSent, _bridgeBytesReceived,
      _bridgeFramesSent, _bridgeFramesReceived, _bridgeIocpWakeups,
      _bridgeSendQueueRejections};
    Functions.Statistics.ReportStatsBatch(_statsSchemaCred, time, _statsValues);
  end when;

end IngressGateway;
