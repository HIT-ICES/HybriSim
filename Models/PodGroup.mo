model PodGroup "PodGroup"
  annotation(__MWORKS(version = "2025b"), Diagram(coordinateSystem(extent = {{-100, -100}, {100, 100}},
    grid = {2, 2})), Icon(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2}),graphics = {Polygon(origin={0,7.10543e-15},
fillColor={61,145,255},
fillPattern=FillPattern.Solid,
points={{100,0},{70,70},{0,100},{-70,70},{-100,0},{-70,-70},{0,-100},{70,-70}}), Polygon(origin={-26.3334,-12.8333},
lineColor={0,0,0},
fillColor={255,255,255},
fillPattern=FillPattern.Solid,
points={{-27.6666,-21.1667},{26.3334,-47.1667},{27.6667,22.1666},{-27.3333,47.1666}}), Polygon(origin={-18.6667,-74.6667},
lineColor={0,0,0},
fillColor={230,230,230},
fillPattern=FillPattern.Solid,
points={{-35,109},{20,134},{75,109},{20,84}}), Polygon(origin={-58.586632,-23.718},
lineColor={0,0,0},
fillColor={200,200,200},
fillPattern=FillPattern.Solid,
points={{59.9199,33.0513},{114.92,58.0513},{114.587,-10.282},{58.586632,-36.282}}), Text(origin={0,120},
lineColor={0,0,0},
extent={{-55,18},{55,-18}},
textString="POD GROUP",
textStyle={TextStyle.None},
textColor={0,0,0}), Text(origin={0,-154},
lineColor={0,0,0},
extent={{-177.25,10},{177.25,-10}},
        textString="%PodGroupName",
        textStyle={TextStyle.None},
        textColor={0,0,0}), Text(origin={0,-118},
lineColor={0,0,0},
extent={{-177.25,14},{177.25,-14}},
textString="%name",
textStyle={TextStyle.None},
textColor={0,0,0})}));

  import Functions.IpTool;
  import Functions.RealArray;
  import Functions.HybridPodRuntime;
  import Functions.PodPolicy;
  import Functions.PodGroupLB;
  import Functions.SidecarDispatchPolicy;
  import Functions.Statistics;

  parameter String PodGroupName(start = "") "PodGroup的名字，用于分发器";
  parameter Integer VmIp[4](min = 0, max = 255, each start = 0) = {192, 168, 0, 2} "宿主机VM的对外IP";
  parameter Integer IpRangeStart[4](min = 0, max = 255, each start = 0) = {10, 10, 10, 100} "可分配IP范围起始";
  parameter Integer IpRangeEnd[4](min = 0, max = 255, each start = 0) = {10, 10, 10, 200} "可分配IP范围结束";
  parameter Integer SourcePort(min = 1, max = 65535) = 80 "Pod侧服务端口";
  parameter Real MemCapacity(min = 0) = 1024 "内存容量（MB或任意单位）";
  parameter Real MemBase(min = 0) = 0 "基础内存占用";
  parameter Real MemPerActiveSession(min = 0) = 4 "每活跃会话内存占用";
  parameter Real MemPerQueuedRequest(min = 0) = 1 "请求队列每项内存占用";
  parameter Real MemPerQueuedResponse(min = 0) = 1 "响应队列每项内存占用";

  Connectors.PodSidecarSolt podSolt 
    annotation(Placement(transformation(origin = {-100.71, 0},
    extent = {{-10, -10}, {10, 10}})));

  final Real IpRangeStartReal = Functions.IpTool.Ipv4ToReal(IpRangeStart);
  final Real IpRangeEndReal = Functions.IpTool.Ipv4ToReal(IpRangeEnd);

  discrete Real RuntimeCred(start = 0);

  // PodGroup 状态
  discrete Integer PodCount(start = 0) "当前Pod数量";
  discrete Real PodIpsCred(start = -1) "当前Pod IP集合凭证";

  // 状态统计
  discrete Integer StatusTotalIngressRequests(start = 0) "累计收到的上游新请求数";
  discrete Integer StatusTotalDownstreamResponses(start = 0) "累计收到的下游响应数";
  discrete Integer StatusTotalDownstreamRequests(start = 0) "累计发送到下游的请求数";
  discrete Integer StatusTotalUpstreamResponses(start = 0) "累计返回给VM的响应数";
  discrete Real StatusPayloadFromVmBytes(start = 0) "累计从VM收到的数据量（字节）";
  discrete Real StatusPayloadFromDownstreamBytes(start = 0) "累计从下游收到的数据量（字节）";
  discrete Real StatusPayloadToDownstreamBytes(start = 0) "累计发送到下游的数据量（字节）";
  discrete Real StatusPayloadToVmBytes(start = 0) "累计返回给VM的数据量（字节）";
  discrete Integer StatusInflightCount(start = 0) "当前活跃会话数（inflight count）";
  discrete Integer StatusRunningTaskCount(start = 0) "当前运行任务数";
  discrete Integer StatusPendingTaskCount(start = 0) "当前等待任务数";
  discrete Integer StatusResponseQueueLength(start = 0) "当前响应队列长度";
  discrete Integer StatusResponseQueueDrops(start = 0) "响应队列累计丢弃数";
  discrete Integer StatusLastAssignedPodIndex(start = 0) "最近一次接收请求时分配到的Pod下标（组内1-based）";
  discrete Real StatusResourceUsedCores(start = 0) "模拟Pod组当前使用的CPU核数";
  discrete Real StatusResourceCapacityCores(start = 0) "模拟Pod组CPU总容量（核）";
  discrete Integer StatusResourceRunningRequests(start = 0) "资源服务中的请求数";
  discrete Integer StatusResourceContendedRequests(start = 0) "当前受资源竞争影响的请求数";
  discrete Real StatusResourceUtilization(start = 0) "模拟Pod组当前资源利用率";
  discrete Real StatusResourceAverageQueueWait(start = 0) "已完成请求平均等效排队等待时间";
  discrete Real StatusResourceMaxQueueWait(start = 0) "已完成请求最大等效排队等待时间";
  discrete Real StatusResourceCompletedDemand(start = 0) "累计完成服务需求（core-second）";
  discrete Real StatusMemUsed(start = 0) "内存占用（当前）";
  discrete Integer StatusTotalBridgeInterceptResponses(start = 0) "Bridge拦截的下游响应数（真实模式）";
  discrete Real StatusBridgeInterceptResponseBytes(start = 0) "Bridge拦截的下游响应字节数（真实模式）";
  discrete Integer StatusTotalDiscardedIncoming(start = 0) "运行时已消费但丢弃的入站包数";
  discrete Integer StatusBridgeExecuteActive(start = 0);
  discrete Integer StatusBridgeCompletionPending(start = 0);
  discrete Integer StatusBridgeInterceptPending(start = 0);
  discrete Real StatusBridgeExecuteSubmitted(start = 0);
  discrete Real StatusBridgeExecuteCompleted(start = 0);
  discrete Real StatusBridgeInterceptReceived(start = 0);
  discrete Real StatusBridgeProtocolFailures(start = 0);
  discrete Real StatusBridgeFramesSent(start = 0);
  discrete Real StatusBridgeFramesReceived(start = 0);
  discrete Real StatusBridgeIocpWakeups(start = 0);
  discrete Real StatusBridgeSendQueueRejections(start = 0);

protected
  discrete Records.DispatcherRuleRecord rule;

  final String _statsTag = "pod-" + getInstanceName();
  final parameter Integer _statsCount = 37;

  // Runtime 出队/入队用的临时变量
  discrete Boolean _submitOk;
  discrete Boolean _podIpOk;
  discrete Integer _submitKind;
  discrete Integer _assignedPodIndex;
  discrete Boolean _readyOk;
  discrete Records.NetPackageRecord _readyPkg;
  discrete String _readyToServiceName;


  // 逻辑控制用的临时量
  discrete Integer _rangeSize;
  discrete Records.NetPackageRecord _incomingPkg;
  discrete Real _incomingPayloadSize;
  // ── 多包批量处理临时累加器 / 索引（for 循环单包方案）──
  discrete Integer _toVmEgressCount "向VM发送数组写入索引";
  discrete Integer _readyBatchCount "当前 tick 一次性取出的 ready 包数量";
  discrete Integer _ingressRequestsAcc "上游新请求累加器";
  discrete Integer _downstreamResponsesAcc "下游响应累加器";
  discrete Integer _bridgeInterceptResponsesAcc "Bridge拦截响应累加器";
  discrete Real _bridgeInterceptResponseBytesAcc "Bridge拦截响应字节累加器";
  discrete Integer _discardedIncomingAcc "运行时消费丢弃累加器";
  discrete Real _payloadFromVmAcc "从VM收到的字节累加器";
  discrete Real _payloadFromDownstreamAcc "从下游收到的字节累加器";
  discrete Integer _upstreamResponsesAcc "返回VM响应累加器";
  discrete Integer _downstreamRequestsAcc "发往下游请求累加器";
  discrete Real _payloadToVmAcc "返回VM字节累加器";
  discrete Real _payloadToDownstreamAcc "发往下游字节累加器";
  discrete Integer _lastAssignedAcc "本tick最后分配的Pod下标";
  discrete Real _statsSchemaCred(start = 0);
  discrete String _statsTypeSpec(start = "");
  discrete Real _statsValues[_statsCount];

equation
  if cardinality(podSolt) == 0 then
    for _ci in 1:hybrisim.MAX_PKGS_PER_TICK loop
      podSolt.PkgsToPod[_ci] = EMPTY_PKG;
    end for;
    podSolt.PkgCountToPod = 0;
  end if;

algorithm
  // 初始化 PodGroup 运行时
  when initial() then
    // 加载 Pod policy
    rule := Functions.PodPolicy.LoadPodPolicy(PodGroupName);

    // 向 C++ 层注册本 PodGroup 的可达信息
    Functions.SidecarDispatchPolicy.Register(
        PodGroupName,
        rule.ServiceName,
        Functions.IpTool.Ipv4ToReal(VmIp),
        rule.MapPort);

    assert(IpRangeEndReal >= IpRangeStartReal, "PodGroup: IP范围无效");
    _rangeSize := integer(IpRangeEndReal - IpRangeStartReal + 1);
    assert(rule.PodCount <= _rangeSize, "PodGroup: 初始Pod数量超过IP范围");
    PodCount := rule.PodCount;
    PodIpsCred := Functions.RealArray.Create(rule.PodCount);
    for i in 1:rule.PodCount loop
      _podIpOk := Functions.RealArray.Append(PodIpsCred, IpRangeStartReal + (i - 1));
      assert(_podIpOk, "PodGroup: IP追加失败，数组容量不足");
    end for;
    Functions.PodGroupLB.UpdateState(PodGroupName, PodCount, PodIpsCred);
    Functions.PodGroupLB.SetSelectionPolicy(PodGroupName, rule.SelectionPolicy);

    RuntimeCred := Functions.HybridPodRuntime.Create(PodGroupName);
    Functions.HybridPodRuntime.UpdatePods(RuntimeCred, PodCount, PodIpsCred);
    _statsTypeSpec := "total_ingress_requests|total_downstream_responses|total_downstream_requests|total_upstream_responses|payload_from_vm_bytes|payload_from_downstream_bytes|payload_to_downstream_bytes|payload_to_vm_bytes|inflight_count|running_task_count|pending_task_count|response_queue_length|response_queue_drops|last_assigned_pod_index|resource_used_cores|resource_capacity_cores|resource_running_requests|resource_contended_requests|resource_utilization|resource_average_queue_wait|resource_max_queue_wait|resource_completed_demand_core_s|mem_used|bridge_intercept_responses|bridge_intercept_response_bytes|discarded_incoming|bridge_execute_active|bridge_completion_pending|bridge_intercept_pending|bridge_execute_submitted|bridge_execute_completed|bridge_intercept_received|bridge_protocol_failures|bridge_frames_sent|bridge_frames_received|bridge_iocp_wakeups|bridge_send_queue_rejections";
    _statsSchemaCred := Functions.Statistics.RegisterStatsSchema(_statsTag, _statsTypeSpec);
    assert(_statsSchemaCred > 0, "PodGroup: failed to register statistics schema.");
    podSolt.PodIpsCred := PodIpsCred;
    podSolt.PodPort := SourcePort;
    podSolt.MapPort := rule.MapPort;
    podSolt.PodMetadataVersion := 1;
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      podSolt.PkgsToVm[_i] := EMPTY_PKG;
      podSolt.FromPodName[_i] := "";
      podSolt.ToServiceName[_i] := "";
    end for;
    podSolt.PkgCountToVm := 0;

  end when;

  // 每个tick进行收发与状态推进
  when sample(0, TICK_TIME) then
    // 默认本tick不发送：每个输出槽位在批量读取循环中赋值一次
    // 仅在本tick发生成功分配时记录非0下标
    _lastAssignedAcc := 0;

    // 1. 批量处理来自VM的包，并交给 C++ 运行时自行判断新请求/下游返回
    _ingressRequestsAcc := pre(StatusTotalIngressRequests);
    _downstreamResponsesAcc := pre(StatusTotalDownstreamResponses);
    _bridgeInterceptResponsesAcc := pre(StatusTotalBridgeInterceptResponses);
    _bridgeInterceptResponseBytesAcc := pre(StatusBridgeInterceptResponseBytes);
    _discardedIncomingAcc := pre(StatusTotalDiscardedIncoming);
    _payloadFromVmAcc := pre(StatusPayloadFromVmBytes);
    _payloadFromDownstreamAcc := pre(StatusPayloadFromDownstreamBytes);
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      if _i <= pre(podSolt.PkgCountToPod) then
        _incomingPkg := pre(podSolt.PkgsToPod[_i]);
      _incomingPayloadSize := Functions.PacketRecord.GetPayloadSize(_incomingPkg);
      (_submitOk, _submitKind, _assignedPodIndex) :=
        Functions.HybridPodRuntime.SubmitIncoming(
          RuntimeCred, _incomingPkg, time);
      assert(_submitOk, "PodGroup: 提交到 HybridPodRuntime 失败");

      if _submitKind == 0 then
        _discardedIncomingAcc := _discardedIncomingAcc + 1;
      elseif _submitKind == 2 then
        _downstreamResponsesAcc := _downstreamResponsesAcc + 1;
        _payloadFromDownstreamAcc := _payloadFromDownstreamAcc + _incomingPayloadSize;
      elseif _submitKind == 3 then
        _bridgeInterceptResponsesAcc := _bridgeInterceptResponsesAcc + 1;
        _bridgeInterceptResponseBytesAcc := _bridgeInterceptResponseBytesAcc + _incomingPayloadSize;
      elseif _submitKind == 1 then
        _ingressRequestsAcc := _ingressRequestsAcc + 1;
        _payloadFromVmAcc := _payloadFromVmAcc + _incomingPayloadSize;
        _lastAssignedAcc := _assignedPodIndex;
      else
        assert(false, "PodGroup: HybridPodRuntime 返回了无效的 SubmitKind");
      end if;
      end if;
    end for;
    StatusTotalIngressRequests := _ingressRequestsAcc;
    StatusTotalDownstreamResponses := _downstreamResponsesAcc;
    StatusTotalBridgeInterceptResponses := _bridgeInterceptResponsesAcc;
    StatusBridgeInterceptResponseBytes := _bridgeInterceptResponseBytesAcc;
    StatusTotalDiscardedIncoming := _discardedIncomingAcc;
    StatusPayloadFromVmBytes := _payloadFromVmAcc;
    StatusPayloadFromDownstreamBytes := _payloadFromDownstreamAcc;
    StatusLastAssignedPodIndex := _lastAssignedAcc;

    // 2. 批量轮询 C++ 运行时 ready 队列，最多 Pop MAX_PKGS_PER_TICK 个包
    _upstreamResponsesAcc := pre(StatusTotalUpstreamResponses);
    _downstreamRequestsAcc := pre(StatusTotalDownstreamRequests);
    _payloadToVmAcc := pre(StatusPayloadToVmBytes);
    _payloadToDownstreamAcc := pre(StatusPayloadToDownstreamBytes);
    _toVmEgressCount := 0;
    _readyBatchCount := Functions.HybridPodRuntime.BeginPopReadyBatch(
      RuntimeCred, hybrisim.MAX_PKGS_PER_TICK, time);
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      if _i <= _readyBatchCount then
        (_readyOk, _readyPkg, _readyToServiceName) :=
          Functions.HybridPodRuntime.TakeReadyBatchItem(RuntimeCred, _i, time);
        assert(_readyOk, "PodGroup: ready batch item missing");
        _toVmEgressCount := _toVmEgressCount + 1;
        podSolt.PkgsToVm[_toVmEgressCount] := _readyPkg;
        podSolt.FromPodName[_toVmEgressCount] := PodGroupName;
        podSolt.ToServiceName[_toVmEgressCount] := _readyToServiceName;
        if _readyToServiceName == "" then
          _upstreamResponsesAcc := _upstreamResponsesAcc + 1;
          _payloadToVmAcc := _payloadToVmAcc + Functions.PacketRecord.GetPayloadSize(_readyPkg);
        else
          _downstreamRequestsAcc := _downstreamRequestsAcc + 1;
          _payloadToDownstreamAcc := _payloadToDownstreamAcc + Functions.PacketRecord.GetPayloadSize(_readyPkg);
        end if;
      else
        podSolt.PkgsToVm[_i] := EMPTY_PKG;
        podSolt.FromPodName[_i] := "";
        podSolt.ToServiceName[_i] := "";
      end if;
    end for;
    podSolt.PkgCountToVm := _toVmEgressCount;
    StatusTotalUpstreamResponses := _upstreamResponsesAcc;
    StatusTotalDownstreamRequests := _downstreamRequestsAcc;
    StatusPayloadToVmBytes := _payloadToVmAcc;
    StatusPayloadToDownstreamBytes := _payloadToDownstreamAcc;

    // ── 性能监测：记录本 tick 总耗时 ──
  end when;

  // 按固定仿真时间间隔上报统计信息
  when sample(0, STATS_REPORT_INTERVAL) then

    // 运行时诊断只用于状态与统计，不参与每 tick 的路由和调度。
    (StatusInflightCount, StatusRunningTaskCount, StatusPendingTaskCount,
      StatusResponseQueueLength, StatusResponseQueueDrops,
      StatusResourceRunningRequests, StatusResourceContendedRequests,
      StatusResourceUsedCores, StatusResourceCapacityCores,
      StatusResourceUtilization, StatusResourceAverageQueueWait,
      StatusResourceMaxQueueWait, StatusResourceCompletedDemand,
      StatusBridgeExecuteActive, StatusBridgeCompletionPending,
      StatusBridgeInterceptPending, StatusBridgeExecuteSubmitted,
      StatusBridgeExecuteCompleted, StatusBridgeInterceptReceived,
      StatusBridgeProtocolFailures, StatusBridgeFramesSent,
      StatusBridgeFramesReceived,
      StatusBridgeIocpWakeups,
      StatusBridgeSendQueueRejections) :=
      Functions.HybridPodRuntime.GetDiagnostics(RuntimeCred, time);
    StatusMemUsed := MemBase
      + MemPerActiveSession * StatusRunningTaskCount
      + MemPerQueuedRequest * StatusPendingTaskCount
      + MemPerQueuedResponse * StatusResponseQueueLength;
    _statsValues := {
      StatusTotalIngressRequests,
      StatusTotalDownstreamResponses,
      StatusTotalDownstreamRequests,
      StatusTotalUpstreamResponses,
      StatusPayloadFromVmBytes,
      StatusPayloadFromDownstreamBytes,
      StatusPayloadToDownstreamBytes,
      StatusPayloadToVmBytes,
      StatusInflightCount,
      StatusRunningTaskCount,
      StatusPendingTaskCount,
      StatusResponseQueueLength,
      StatusResponseQueueDrops,
      StatusLastAssignedPodIndex,
      StatusResourceUsedCores,
      StatusResourceCapacityCores,
      StatusResourceRunningRequests,
      StatusResourceContendedRequests,
      StatusResourceUtilization,
      StatusResourceAverageQueueWait,
      StatusResourceMaxQueueWait,
      StatusResourceCompletedDemand,
      StatusMemUsed,
      StatusTotalBridgeInterceptResponses,
      StatusBridgeInterceptResponseBytes,
      StatusTotalDiscardedIncoming,
      StatusBridgeExecuteActive,
      StatusBridgeCompletionPending,
      StatusBridgeInterceptPending,
      StatusBridgeExecuteSubmitted,
      StatusBridgeExecuteCompleted,
      StatusBridgeInterceptReceived,
      StatusBridgeProtocolFailures,
      StatusBridgeFramesSent,
      StatusBridgeFramesReceived,
      StatusBridgeIocpWakeups,
      StatusBridgeSendQueueRejections};
    Functions.Statistics.ReportStatsBatch(_statsSchemaCred, time, _statsValues);
  end when;

  when terminal() then
    Functions.HybridPodRuntime.Destroy(RuntimeCred);
    Functions.RealArray.Destroy(PodIpsCred);
  end when;

end PodGroup;
