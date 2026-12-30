model VirtualMachine "虚拟机"
  annotation(__MWORKS(version="2025b"),Icon(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2}),graphics = {Polygon(origin={0,0},
fillColor={183,183,183},
fillPattern=FillPattern.Solid,
points={{100,0},{70,70},{0,100},{-70,70},{-100,0},{-70,-70},{0,-100},{70,-70}}), Text(origin={-1.77636e-15,119},
lineColor={0,0,0},
extent={{-97,17},{97,-17}},
textString="VM",
textStyle={TextStyle.None},
textColor={0,0,0}), Text(origin={0,-118},
lineColor={0,0,0},
extent={{-177.25,14},{177.25,-14}},
textString="%name",
textStyle={TextStyle.None},
textColor={0,0,0}), Text(origin={0,-154},
lineColor={0,0,0},
extent={{-177.25,10},{177.25,-10}},
textString="%Ip",
textStyle={TextStyle.None},
textColor={0,0,0}), Text(origin={0,-190},
lineColor={0,0,0},
extent={{-177.25,10},{177.25,-10}},
textString="%SubnetIp/%SubnetMask",
textStyle={TextStyle.None},
textColor={0,0,0}), Rectangle(origin={-17.5,16},
lineColor={50,50,50},
fillColor={255,255,255},
fillPattern=FillPattern.Solid,
lineThickness=2,
extent={{-39.5,40},{39.5,-40}}), Rectangle(origin={26.5,-22},
lineColor={50,50,50},
fillColor={230,230,230},
fillPattern=FillPattern.Solid,
lineThickness=2,
extent={{-39.5,40},{39.5,-40}})}));

  import Functions.IpTool;
  import Functions.VirtualNetQueue;
  import Functions.NatTable;
  import Functions.Statistics;

  parameter Integer PodCount(min=1)=1 "挂载的Pod数量";
  parameter Integer Ip[4](min=0, max=255, each start=0) = {192,168,0,2} "虚拟机对外IP";
  parameter Integer SubnetIp[4](min=0, max=255, each start=0) = {10, 10, 10, 0} "虚拟机NAT子网IP";
  parameter Integer SubnetMask(min=0, max=32) = 24 "虚拟机NAT子网掩码";

  parameter Real CpuCapacity(min = 0) = 100 "CPU容量（可视作百分比或任意单位）";
  parameter Real MemCapacity(min = 0) = 2048 "内存容量（MB或任意单位）";
  parameter Real CpuBase(min = 0) = 0 "基础CPU占用";
  parameter Real MemBase(min = 0) = 0 "基础内存占用";
  parameter Real CpuPerUpQueueItem(min = 0) = 0.2 "上行队列每项CPU占用";
  parameter Real CpuPerDownQueueItem(min = 0) = 0.2 "下行队列每项CPU占用";
  parameter Real MemPerUpQueueItem(min = 0) = 1 "上行队列每项内存占用";
  parameter Real MemPerDownQueueItem(min = 0) = 1 "下行队列每项内存占用";

  Connectors.VirtualNetworkCable virtualNetworkCable 
    annotation (Placement(transformation(origin={-100,0},
extent={{-10,-10},{10,10}})));
  Connectors.PodSolt podSolts[PodCount] 
    annotation (Placement(transformation(origin={100,0},
extent={{-10,-10},{10,10}})));

  final Real RealIp = Functions.IpTool.Ipv4ToReal(Ip);
  final Real RealSubnetIp = Functions.IpTool.Ipv4ToReal(SubnetIp);

  // 状态统计
  discrete Integer StatusPodIngressPkgs[PodCount](each start=0) "各Pod上传至VM的累计包数";
  discrete Real StatusPodIngressBytes[PodCount](each start=0) "各Pod上传至VM的累计字节";
  discrete Integer StatusPodEgressPkgs[PodCount](each start=0) "VM向各Pod下发的累计包数";
  discrete Real StatusPodEgressBytes[PodCount](each start=0) "VM向各Pod下发的累计字节";
  discrete Integer StatusUpstreamIngressPkgs(start=0) "从PM收到的累计包数";
  discrete Real StatusUpstreamIngressBytes(start=0) "从PM收到的累计字节";
  discrete Integer StatusUpstreamEgressPkgs(start=0) "向PM发送的累计包数";
  discrete Real StatusUpstreamEgressBytes(start=0) "向PM发送的累计字节";
  discrete Integer StatusUpstreamInvalidDrops(start=0) "上游返回的无效包数（IpTo<=0或PortTo<=0）";
  discrete Real StatusUpQueueSize(start=0) "上行队列长度";
  discrete Real StatusUpQueueDrops(start=0) "上行队列丢弃数";
  discrete Real StatusDownQueueSize[PodCount](each start=0) "各Pod下行队列长度";
  discrete Real StatusDownQueueDrops[PodCount](each start=0) "各Pod下行队列丢弃数";
  discrete Integer StatusNatAllocationFailures(start=0) "NAT端口分配失败次数";
  discrete Integer StatusSnatRouteFailures(start=0) "SNAT回包路由失败次数";
  discrete Integer StatusDnatRouteFailures(start=0) "DNAT请求路由失败次数";
  discrete Real StatusCpuUsed(start = 0) "CPU占用（当前）";
  discrete Real StatusMemUsed(start = 0) "内存占用（当前）";

protected
  // 队列凭证属于内部状态，不需要出现在仿真结果中
  discrete Real UpQueueCred(start=0);
  discrete Real DownQueueCred[PodCount](each start=0);

  // NAT端口映射表凭证
  discrete Real NatTableCred(start=0);
  discrete Real RouteIndexCred(start=-1);

  final String _statsTag = "vm-" + getInstanceName();
  final parameter Integer _statsCount = 12 + 6 * PodCount;

  // 缓存/临时状态
  discrete Real PodIpsCredCache[PodCount](each start=-1);
  discrete Integer PodPortCache[PodCount](each start=0);
  discrete Integer PodMapPortCache[PodCount](each start=0);
  discrete Integer PodMetadataVersionCache[PodCount](each start=-1);
  discrete Boolean _routeIndexDirty(start=true);

  discrete Records.NetPackageRecord _tempPkg;
  discrete Boolean _tempOk;
  discrete Boolean _queueHasPacket;
  discrete Boolean _snapshotOk;
  discrete Real _snapshotIpFrom;
  discrete Real _snapshotIpTo;
  discrete Integer _snapshotPortFrom;
  discrete Integer _snapshotPortTo;
  discrete Integer _snapshotPkgId;
  discrete Real _snapshotPayloadSize;
  discrete Real _snapshotTimestamp;
  discrete Real _snapshotRequestId;
  discrete Real _snapshotPayloadId;
  // ── 多包批量处理临时累加器 / 索引（for 循环单包方案）──
  discrete Integer _downEgressCount "下行(Pod)发送数组写入索引";
  discrete Integer _upEgressCount "上行(PM)发送数组写入索引";
  discrete Integer _podIngressPkgsAcc "Pod入口包数累加器";
  discrete Real _podIngressBytesAcc "Pod入口字节累加器";
  discrete Integer _upstreamIngressPkgsAcc "上游入口包数累加器";
  discrete Real _upstreamIngressBytesAcc "上游入口字节累加器";
  discrete Integer _podEgressPkgsAcc "Pod出口包数累加器";
  discrete Real _podEgressBytesAcc "Pod出口字节累加器";
  discrete Integer _upstreamEgressPkgsAcc "上游出口包数累加器";
  discrete Real _upstreamEgressBytesAcc "上游出口字节累加器";
  discrete Integer _natAllocFailuresAcc "NAT分配失败累加器";
  discrete Integer _snatRouteFailuresAcc "SNAT路由失败累加器";
  discrete Integer _dnatRouteFailuresAcc "DNAT路由失败累加器";
  discrete Integer _upstreamInvalidDropsAcc "上游无效包丢弃累加器";

  discrete Integer _targetLocalPod;
  discrete Real _downQueueSum;
  discrete Real _statsSchemaCred(start = 0);
  discrete String _statsTypeSpec(start = "");
  discrete Real _statsValues[_statsCount];
  discrete Integer _statsIndex;

  // NAT 相关临时变量
  discrete Integer _ephemeralPort;
  discrete Integer _tempPortTo;
  discrete Real _natTargetIp;


// 恒等式
equation
  virtualNetworkCable.Ip = RealIp;

// 计算
algorithm
  when initial() then

    UpQueueCred := Functions.VirtualNetQueue.Init();
    NatTableCred := Functions.NatTable.Create();
    RouteIndexCred := Functions.VmRouteIndex.Create();
    assert(RouteIndexCred >= 0, "VM: failed to create route index.");
    for pod in 1:PodCount loop
      DownQueueCred[pod] := Functions.VirtualNetQueue.Init();
    end for;
    _statsTypeSpec := "";
    for pod in 1:PodCount loop
      if _statsTypeSpec <> "" then
        _statsTypeSpec := _statsTypeSpec + "|";
      end if;
      _statsTypeSpec := _statsTypeSpec
        + "pod_ingress_pkgs_" + String(pod)
        + "|pod_ingress_bytes_" + String(pod)
        + "|pod_egress_pkgs_" + String(pod)
        + "|pod_egress_bytes_" + String(pod)
        + "|down_queue_size_" + String(pod)
        + "|down_queue_drops_" + String(pod);
    end for;
    _statsTypeSpec := _statsTypeSpec
      + "|upstream_ingress_pkgs|upstream_ingress_bytes|upstream_egress_pkgs|upstream_egress_bytes|upstream_invalid_drops|up_queue_size|up_queue_drops|nat_alloc_failures|snat_route_failures|dnat_route_failures|cpu_used|mem_used";
    _statsSchemaCred := Functions.Statistics.RegisterStatsSchema(_statsTag, _statsTypeSpec);
    assert(_statsSchemaCred > 0, "VM: failed to register statistics schema.");
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      virtualNetworkCable.PkgsToUpper[_i] := EMPTY_PKG;
    end for;
    virtualNetworkCable.PkgCountToUpper := 0;
    for pod in 1:PodCount loop
      PodIpsCredCache[pod] := podSolts[pod].PodIpsCred;
      PodPortCache[pod] := podSolts[pod].PodPort;
      PodMapPortCache[pod] := podSolts[pod].MapPort;
      PodMetadataVersionCache[pod] := podSolts[pod].PodMetadataVersion;
      assert(podSolts[pod].MapPort > 0, "VM: Pod映射到VM的端口必须大于0");
      assert(podSolts[pod].MapPort < 49152, "VM: MapPort不得在NAT临时端口范围(49152-65535)内，否则入站DNAT请求会被NAT表误拦截");
      assert(podSolts[pod].PodPort > 0, "VM: Pod服务端口必须大于0");
      assert(Functions.IpTool.ValidateCredInSubnet(PodIpsCredCache[pod], RealSubnetIp, SubnetMask),
        "Pod的所有IP应当在VM的子网范围内");
    end for;
    _tempOk := Functions.VmRouteIndex.Rebuild(
      RouteIndexCred, PodCount, PodIpsCredCache, PodMapPortCache);
    assert(_tempOk,
      "VM: duplicate MapPort or overlapping/invalid Pod IP metadata.");

    StatusUpstreamIngressPkgs := 0;
    StatusUpstreamIngressBytes := 0;
    StatusUpstreamEgressPkgs := 0;
    StatusUpstreamEgressBytes := 0;
    StatusUpstreamInvalidDrops := 0;
    StatusNatAllocationFailures := 0;
    StatusSnatRouteFailures := 0;
    StatusDnatRouteFailures := 0;
    for pod in 1:PodCount loop
      StatusPodIngressPkgs[pod] := 0;
      StatusPodIngressBytes[pod] := 0;
      StatusPodEgressPkgs[pod] := 0;
      StatusPodEgressBytes[pod] := 0;
    end for;
  end when;

  when sample(0, TICK_TIME) then

    // NAT lifetime belongs to deterministic model time, not host wall time.
    Functions.NatTable.Tick(NatTableCred, time);

    // A. 仅在版本变化时刷新各 Pod 的静态元数据快照
    _routeIndexDirty := false;
    for pod in 1:PodCount loop
      if pre(podSolts[pod].PodMetadataVersion) <> PodMetadataVersionCache[pod] then
        PodIpsCredCache[pod] := pre(podSolts[pod].PodIpsCred);
        PodPortCache[pod] := pre(podSolts[pod].PodPort);
        PodMapPortCache[pod] := pre(podSolts[pod].MapPort);
        PodMetadataVersionCache[pod] := pre(podSolts[pod].PodMetadataVersion);
        _routeIndexDirty := true;
      end if;
    end for;
    if _routeIndexDirty then
      _tempOk := Functions.VmRouteIndex.Rebuild(
        RouteIndexCred, PodCount, PodIpsCredCache, PodMapPortCache);
      assert(_tempOk,
        "VM: changed metadata contains duplicate MapPort or overlapping/invalid Pod IP.");
    end if;

    // B. 处理Pod -> VM的数据（批量）：
    // - 目标若为本机某个 Pod IP（通过 Cred 集合查找），则直接投递到对应 Pod
    // - 否则执行 NAT 并上行到 PM/网络
    //   - PortFrom == 0 → 下游请求 SNAT：分配临时端口
    //   - PortFrom != 0 → 上游响应 DNAT 回包：使用 MapPort
    _natAllocFailuresAcc := pre(StatusNatAllocationFailures);
    for pod in 1:PodCount loop
      _podIngressPkgsAcc := pre(StatusPodIngressPkgs[pod]);
      _podIngressBytesAcc := pre(StatusPodIngressBytes[pod]);
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        if _i <= pre(podSolts[pod].PkgCountToVm) then
          _tempPkg := pre(podSolts[pod].PkgsToVm[_i]);
        (_snapshotOk, _snapshotIpFrom, _snapshotIpTo,
          _snapshotPortFrom, _snapshotPortTo, _snapshotPkgId,
          _snapshotPayloadSize, _snapshotTimestamp,
          _snapshotRequestId, _snapshotPayloadId) :=
          Functions.PacketRecord.GetFields(_tempPkg);
        assert(_snapshotOk, "VM: invalid packet from Pod");
        _podIngressPkgsAcc := _podIngressPkgsAcc + 1;
        _podIngressBytesAcc := _podIngressBytesAcc + _snapshotPayloadSize;
        _targetLocalPod := Functions.VmRouteIndex.FindPodByIp(
          RouteIndexCred, _snapshotIpTo);
        if _targetLocalPod > 0 then
          // 本地投递：IpTo 直接用包中的目标 IP
          Functions.VirtualNetQueue.Push(DownQueueCred[_targetLocalPod], Functions.PacketRecord.RewriteFieldsInPlace(
            _tempPkg,
            _snapshotIpFrom,
            _snapshotIpTo,
            _snapshotPortFrom,
            PodPortCache[_targetLocalPod],
            _snapshotTimestamp));
        else
          // 出站 NAT
          // 【约定】通过 PortFrom 区分出站包类型：
          //   PortFrom == 0 → 下游新请求（SNAT），需分配临时端口
          //   PortFrom != 0 → 上游响应回包（DNAT），使用 MapPort
          // 此约定依赖于 HybridPodRuntime 的输出格式（见 hybrid_pod_runtime.cpp:306-308, 316-318）
          assert(PodMapPortCache[pod] > 0, "VM: Pod映射端口无效");
          if _snapshotPortFrom == 0 then
            // 下游请求 SNAT：分配临时端口
            // 注意：NAT 表记录的是发送时刻的 Pod IP，若 Pod IP 在请求-响应期间发生变化（如缩容后IP重分配），
            // 回包路由可能失败。编写缩容逻辑时应先检查是否有未完成的 NAT 映射，完成后再执行缩容。
            _ephemeralPort := Functions.NatTable.Allocate(NatTableCred, _snapshotIpFrom);
            if _ephemeralPort > 0 then
              _tempOk := Functions.VirtualNetQueue.Push(UpQueueCred, Functions.PacketRecord.RewriteFieldsInPlace(
                _tempPkg,
                RealIp,
                _snapshotIpTo,
                _ephemeralPort,
                _snapshotPortTo,
                _snapshotTimestamp));
              if not _tempOk then
                Functions.NatTable.Release(NatTableCred, _ephemeralPort);
              end if;
            else
              _natAllocFailuresAcc := _natAllocFailuresAcc + 1;
              Functions.PacketRecord.Destroy(_tempPkg);
            end if;
          else
            // 上游响应 DNAT 回包：使用 MapPort
            Functions.VirtualNetQueue.Push(UpQueueCred, Functions.PacketRecord.RewriteFieldsInPlace(
              _tempPkg,
              RealIp,
              _snapshotIpTo,
              PodMapPortCache[pod],
              _snapshotPortTo,
              _snapshotTimestamp));
          end if;
        end if;
        end if;
      end for;
      StatusPodIngressPkgs[pod] := _podIngressPkgsAcc;
      StatusPodIngressBytes[pod] := _podIngressBytesAcc;
    end for;
    StatusNatAllocationFailures := _natAllocFailuresAcc;

    // C. 处理PM返回的数据（批量），执行端口反向映射并按Pod分发
    // 优先级：1) NAT表查找（SNAT回包）→ 精确路由到Pod实例
    //         2) MapPort匹配（DNAT新请求）→ IpTo=0，PodGroup自行选择实例
    _upstreamInvalidDropsAcc := pre(StatusUpstreamInvalidDrops);
    _upstreamIngressPkgsAcc := pre(StatusUpstreamIngressPkgs);
    _upstreamIngressBytesAcc := pre(StatusUpstreamIngressBytes);
    _snatRouteFailuresAcc := pre(StatusSnatRouteFailures);
    _dnatRouteFailuresAcc := pre(StatusDnatRouteFailures);
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      if _i <= pre(virtualNetworkCable.PkgCountToLower) then
        _tempPkg := pre(virtualNetworkCable.PkgsToLower[_i]);
      (_snapshotOk, _snapshotIpFrom, _snapshotIpTo,
        _snapshotPortFrom, _snapshotPortTo, _snapshotPkgId,
        _snapshotPayloadSize, _snapshotTimestamp,
        _snapshotRequestId, _snapshotPayloadId) :=
        Functions.PacketRecord.GetFields(_tempPkg);
      if (not _snapshotOk) or (_snapshotIpTo <= 0) or (_snapshotPortTo <= 0) then
        _upstreamInvalidDropsAcc := _upstreamInvalidDropsAcc + 1;
        Functions.PacketRecord.Destroy(_tempPkg);
      else
        _upstreamIngressPkgsAcc := _upstreamIngressPkgsAcc + 1;
        _upstreamIngressBytesAcc := _upstreamIngressBytesAcc + _snapshotPayloadSize;

        // 优先检查 NAT 表（SNAT 回包）
        _tempPortTo := _snapshotPortTo;
        _natTargetIp := Functions.NatTable.Lookup(NatTableCred, _tempPortTo);
        if _natTargetIp > 0 then
          // SNAT 回包：精确路由到 Pod 实例
          _targetLocalPod := Functions.VmRouteIndex.FindPodByIp(
            RouteIndexCred, _natTargetIp);
          if _targetLocalPod > 0 then
              Functions.VirtualNetQueue.Push(DownQueueCred[_targetLocalPod], Functions.PacketRecord.RewriteFieldsInPlace(
                _tempPkg,
                _snapshotIpFrom,
                _natTargetIp,
                _snapshotPortFrom,
                PodPortCache[_targetLocalPod],
                _snapshotTimestamp));
            Functions.NatTable.Release(NatTableCred, _tempPortTo);
          else
            _snatRouteFailuresAcc := _snatRouteFailuresAcc + 1;
            Functions.PacketRecord.Destroy(_tempPkg);
            Functions.NatTable.Release(NatTableCred, _tempPortTo);
          end if;
        else
          // DNAT：外部请求通过 Mapport 进入，IpTo 设为 0
          _targetLocalPod := Functions.VmRouteIndex.FindPodByMapPort(
            RouteIndexCred, _snapshotPortTo);
          if _targetLocalPod > 0 then
              Functions.VirtualNetQueue.Push(DownQueueCred[_targetLocalPod], Functions.PacketRecord.RewriteFieldsInPlace(
                _tempPkg,
                _snapshotIpFrom,
                0,
                _snapshotPortFrom,
                PodPortCache[_targetLocalPod],
                _snapshotTimestamp));
          else
            _dnatRouteFailuresAcc := _dnatRouteFailuresAcc + 1;
            Functions.PacketRecord.Destroy(_tempPkg);
          end if;
        end if;
      end if;
      end if;
    end for;
    StatusUpstreamInvalidDrops := _upstreamInvalidDropsAcc;
    StatusUpstreamIngressPkgs := _upstreamIngressPkgsAcc;
    StatusUpstreamIngressBytes := _upstreamIngressBytesAcc;
    StatusSnatRouteFailures := _snatRouteFailuresAcc;
    StatusDnatRouteFailures := _dnatRouteFailuresAcc;

    // D. 下行：各Pod出队（批量，最多 MAX_PKGS_PER_TICK 个）
    for pod in 1:PodCount loop
      _downEgressCount := 0;
      _queueHasPacket := true;
      _podEgressPkgsAcc := pre(StatusPodEgressPkgs[pod]);
      _podEgressBytesAcc := pre(StatusPodEgressBytes[pod]);
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        if _queueHasPacket then
          (_tempOk, _tempPkg) := Functions.VirtualNetQueue.Pop(DownQueueCred[pod]);
          if _tempOk then
            _downEgressCount := _downEgressCount + 1;
            podSolts[pod].PkgsToPod[_i] := _tempPkg;
            _podEgressPkgsAcc := _podEgressPkgsAcc + 1;
            _podEgressBytesAcc := _podEgressBytesAcc + Functions.PacketRecord.GetPayloadSize(_tempPkg);
          else
            _queueHasPacket := false;
            podSolts[pod].PkgsToPod[_i] := EMPTY_PKG;
          end if;
        else
          podSolts[pod].PkgsToPod[_i] := EMPTY_PKG;
        end if;
      end for;
      podSolts[pod].PkgCountToPod := _downEgressCount;
      StatusPodEgressPkgs[pod] := _podEgressPkgsAcc;
      StatusPodEgressBytes[pod] := _podEgressBytesAcc;
    end for;

    // E. 上行：向PM侧出队（批量，最多 MAX_PKGS_PER_TICK 个）
    _upEgressCount := 0;
    _queueHasPacket := true;
    _upstreamEgressPkgsAcc := pre(StatusUpstreamEgressPkgs);
    _upstreamEgressBytesAcc := pre(StatusUpstreamEgressBytes);
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      if _queueHasPacket then
        (_tempOk, _tempPkg) := Functions.VirtualNetQueue.Pop(UpQueueCred);
        if _tempOk then
          _upEgressCount := _upEgressCount + 1;
          virtualNetworkCable.PkgsToUpper[_i] := _tempPkg;
          _upstreamEgressPkgsAcc := _upstreamEgressPkgsAcc + 1;
          _upstreamEgressBytesAcc := _upstreamEgressBytesAcc + Functions.PacketRecord.GetPayloadSize(_tempPkg);
        else
          _queueHasPacket := false;
          virtualNetworkCable.PkgsToUpper[_i] := EMPTY_PKG;
        end if;
      else
        virtualNetworkCable.PkgsToUpper[_i] := EMPTY_PKG;
      end if;
    end for;
    virtualNetworkCable.PkgCountToUpper := _upEgressCount;
    StatusUpstreamEgressPkgs := _upstreamEgressPkgsAcc;
    StatusUpstreamEgressBytes := _upstreamEgressBytesAcc;

  end when;

  // 按固定仿真时间间隔上报统计信息
  when sample(0, STATS_REPORT_INTERVAL) then
    StatusUpQueueSize := Functions.VirtualNetQueue.Size(UpQueueCred);
    StatusUpQueueDrops := Functions.VirtualNetQueue.DropCount(UpQueueCred);
    _downQueueSum := 0;
    for pod in 1:PodCount loop
      StatusDownQueueSize[pod] := Functions.VirtualNetQueue.Size(DownQueueCred[pod]);
      StatusDownQueueDrops[pod] := Functions.VirtualNetQueue.DropCount(DownQueueCred[pod]);
      _downQueueSum := _downQueueSum + StatusDownQueueSize[pod];
    end for;
    StatusCpuUsed := CpuBase
      + CpuPerUpQueueItem * StatusUpQueueSize
      + CpuPerDownQueueItem * _downQueueSum;
    StatusMemUsed := MemBase
      + MemPerUpQueueItem * StatusUpQueueSize
      + MemPerDownQueueItem * _downQueueSum;

    _statsIndex := 1;
    for pod in 1:PodCount loop
      _statsValues[_statsIndex] := StatusPodIngressPkgs[pod];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusPodIngressBytes[pod];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusPodEgressPkgs[pod];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusPodEgressBytes[pod];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusDownQueueSize[pod];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusDownQueueDrops[pod];
      _statsIndex := _statsIndex + 1;
    end for;

    _statsValues[_statsIndex] := StatusUpstreamIngressPkgs;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpstreamIngressBytes;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpstreamEgressPkgs;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpstreamEgressBytes;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpstreamInvalidDrops;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpQueueSize;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpQueueDrops;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusNatAllocationFailures;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusSnatRouteFailures;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusDnatRouteFailures;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusCpuUsed;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusMemUsed;
    Functions.Statistics.ReportStatsBatch(_statsSchemaCred, time, _statsValues);
  end when;

  when terminal() then
    Functions.NatTable.Destroy(NatTableCred);
    Functions.VmRouteIndex.Destroy(RouteIndexCred);
    Functions.VirtualNetQueue.Destroy(UpQueueCred);
    for pod in 1:PodCount loop
      Functions.VirtualNetQueue.Destroy(DownQueueCred[pod]);
    end for;
  end when;

  end VirtualMachine;
