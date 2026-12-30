model PhysicalMachine "物理机"
  annotation(__MWORKS(version="2025b"),Icon(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2}),graphics = {Polygon(origin={0,0},
fillColor={183,183,183},
fillPattern=FillPattern.Solid,
points={{100,0},{70,70},{0,100},{-70,70},{-100,0},{-70,-70},{0,-100},{70,-70}}), Rectangle(origin={-3.55271e-15,0},
lineColor={78,78,78},
fillColor={255,255,255},
fillPattern=FillPattern.Solid,
lineThickness=5,
extent={{-38.5,66},{38.5,-66}},
radius=5), Rectangle(origin={-1.77636e-15,36},
lineColor={0,0,0},
fillColor={90,90,90},
pattern=LinePattern.None,
fillPattern=FillPattern.Solid,
extent={{-27.5,8},{27.5,-8}}), Ellipse(origin={0,-36},
lineColor={0,0,0},
fillColor={90,90,90},
pattern=LinePattern.None,
fillPattern=FillPattern.Solid,
extent={{-14,14},{14,-14}}), Text(origin={0,114},
lineColor={0,0,0},
extent={{-97,17},{97,-17}},
textString="PM",
textStyle={TextStyle.None},
textColor={0,0,0}), Text(origin={-3.55271e-15,-118},
lineColor={0,0,0},
extent={{-177.25,14},{177.25,-14}},
textString="%name",
textStyle={TextStyle.None},
textColor={0,0,0}), Text(origin={2.66454e-15,-154},
lineColor={255,255,255},
extent={{-177.25,10},{177.25,-10}},
textString="%UpperPortIp/%UpperPortMaskLevel",
textStyle={TextStyle.None},
textColor={255,255,255}), Rectangle(origin={1.77636e-15,16},
lineColor={0,0,0},
fillColor={90,90,90},
pattern=LinePattern.None,
fillPattern=FillPattern.Solid,
extent={{-27.5,8},{27.5,-8}})}));

  import Functions.IpTool;
  import Functions.NetQueue;
  import Functions.VirtualNetQueue;
  import Functions.RealArray;
  import Functions.Statistics;

  // ========== 参数 ==========
  parameter Integer UpperPortNum(min=1)=1 "上游端口数量";
  parameter Integer LowerPortNum(min=1)=1 "下游虚拟端口数量";
  parameter Real CpuCapacity(min = 0) = 200 "CPU容量（可视作百分比或任意单位）";
  parameter Real MemCapacity(min = 0) = 4096 "内存容量（MB或任意单位）";
  parameter Real CpuBase(min = 0) = 0 "基础CPU占用";
  parameter Real MemBase(min = 0) = 0 "基础内存占用";
  parameter Real CpuPerUpQueueItem(min = 0) = 0.2 "上游队列每项CPU占用";
  parameter Real CpuPerDownQueueItem(min = 0) = 0.2 "下游队列每项CPU占用";
  parameter Real MemPerUpQueueItem(min = 0) = 1 "上游队列每项内存占用";
  parameter Real MemPerDownQueueItem(min = 0) = 1 "下游队列每项内存占用";
  parameter Boolean EnableLocalForwarding = true "Enable direct forwarding to local VMs on this PM";

  parameter Integer UpperPortIp[UpperPortNum,4](min=0, max=255, each start=0) "上游端口IP地址";
  parameter Integer UpperPortMaskLevel[UpperPortNum](min=0, max=32) "上游端口子网掩码";
  parameter Integer DefaultUpstreamIndex(min=0, max=UpperPortNum) = 1 "默认上游端口索引（类比0.0.0.0/0路由），0表示无默认上游";

  Connectors.NetworkCable NetworkCableUpper[UpperPortNum] 
    annotation (Placement(transformation(origin={-100,0},
extent={{-10,-10},{10,10}})));
  Connectors.VirtualNetworkCable VirtualNetworkCableLower[LowerPortNum] 
    annotation (Placement(transformation(origin={100,0},
extent={{-10,-10},{10,10}})));

  // ========== 队列凭证 ==========
  discrete Integer StatusQueueSizeUp[UpperPortNum](each start=0);
  discrete Integer StatusQueueSizeDown[LowerPortNum](each start=0);
  discrete Integer StatusQueueDropCountDown[LowerPortNum](each start=0);
  discrete Integer StatusQueueDropCountUp[UpperPortNum](each start=0) "各上游队列丢弃数";
  discrete Integer StatusUpperDroppedNoRoute(start=0) "上游无路由丢弃包数";
  discrete Integer StatusUpperIngressPackets[UpperPortNum](each start=0) "各上游端口收到的包数";
  discrete Real StatusUpperIngressBytes[UpperPortNum](each start=0) "各上游端口收到的字节数";
  discrete Integer StatusUpperEgressPackets[UpperPortNum](each start=0) "各上游端口发出的包数";
  discrete Real StatusUpperEgressBytes[UpperPortNum](each start=0) "各上游端口发出的字节数";
  discrete Integer StatusLowerIngressPackets[LowerPortNum](each start=0) "各下游虚拟端口收到的包数";
  discrete Real StatusLowerIngressBytes[LowerPortNum](each start=0) "各下游虚拟端口收到的字节数";
  discrete Integer StatusLowerEgressPackets[LowerPortNum](each start=0) "各下游虚拟端口发出的包数";
  discrete Real StatusLowerEgressBytes[LowerPortNum](each start=0) "各下游虚拟端口发出的字节数";
  discrete Integer StatusLocalForwardPackets(start=0) "PM local-forward packet count";
  discrete Real StatusLocalForwardBytes(start=0) "PM local-forward byte count";
  discrete Real StatusCpuUsed(start = 0) "CPU占用（当前）";
  discrete Real StatusMemUsed(start = 0) "内存占用（当前）";

protected
  // ========== 队列凭证 / 内部常量 ==========
  final Real RealUpperPortIp[UpperPortNum] = {Functions.IpTool.Ipv4ToReal(UpperPortIp[idx,:]) for idx in 1:UpperPortNum};
  discrete Real UpQueueCred[UpperPortNum](each start=0);
  discrete Real DownQueueCred[LowerPortNum](each start=0);

  final String _statsTag = "pm-" + getInstanceName();
  final parameter Integer _statsCount = 5 + 6 * UpperPortNum + 6 * LowerPortNum;

  // ========== 内部量 ==========
  discrete Real IpsOfUpperCred[UpperPortNum](each start=-1) "对上游可见的IP集合凭证";
  discrete Real lowerIpCache[LowerPortNum](min=0,each start=0) "下游端口IP快照";
  discrete Boolean _lowerIpDirty(start=true);
  discrete Integer _upperIpsVersion(start=0) "上游端口IP集合版本号";

  discrete Boolean _tempOk;
  discrete Boolean _tempDelivered;
  discrete Records.NetPackageRecord _tempPkgBuffer;
  discrete Boolean _queueHasPacket;
  discrete Real _tempIpTo;
  discrete Real _tempPayloadSize;
  discrete Boolean _snapshotOk;
  discrete Real _snapshotIpFrom;
  discrete Integer _snapshotPortFrom;
  discrete Integer _snapshotPortTo;
  discrete Integer _snapshotPkgId;
  discrete Real _snapshotTimestamp;
  discrete Real _snapshotRequestId;
  discrete Real _snapshotPayloadId;

  discrete Real _upQueueSum;
  discrete Real _downQueueSum;
  // ── 多包批量处理临时累加器 / 索引（for 循环方案）──
  discrete Integer _downEgressCount "下游发送数组写入索引";
  discrete Integer _upEgressCount "上游发送数组写入索引";
  discrete Integer _lowerIngressPkgsAcc "下游入口包数累加器";
  discrete Real _lowerIngressBytesAcc "下游入口字节累加器";
  discrete Integer _upperIngressPkgsAcc "上游入口包数累加器";
  discrete Real _upperIngressBytesAcc "上游入口字节累加器";
  discrete Integer _lowerEgressPkgsAcc "下游出口包数累加器";
  discrete Real _lowerEgressBytesAcc "下游出口字节累加器";
  discrete Integer _upperEgressPkgsAcc "上游出口包数累加器";
  discrete Real _upperEgressBytesAcc "上游出口字节累加器";
  discrete Integer _upperDroppedNoRouteAcc "上游无路由丢弃累加器";
  discrete Integer _localForwardPkgsAcc "PM local-forward packet accumulator";
  discrete Real _localForwardBytesAcc "PM local-forward byte accumulator";
  discrete Real _statsSchemaCred(start = 0);
  discrete String _statsTypeSpec(start = "");
  discrete Real _statsValues[_statsCount];
  discrete Integer _statsIndex;
  discrete Integer _netBatchCount;
  discrete Real _netBatchCreds[hybrisim.MAX_PKGS_PER_TICK];

// 恒等式
equation
  for port in 1:UpperPortNum loop
    NetworkCableUpper[port].LowerConnected = true;
    NetworkCableUpper[port].IpsOfConnectorCred = IpsOfUpperCred[port];
    NetworkCableUpper[port].IpsVersion = _upperIpsVersion;
  end for;

// 计算
algorithm
  when initial() then
    for port in 1:UpperPortNum loop
      IpsOfUpperCred[port] := Functions.RealArray.Create(LowerPortNum);
      assert(IpsOfUpperCred[port] >= 0, "PhysicalMachine: failed to create upper IP array cred.");
      UpQueueCred[port] := Functions.NetQueue.Init(NetworkCableUpper[port].Bandwidth, NetworkCableUpper[port].PropagationDelay);
    end for;
    for port in 1:LowerPortNum loop
      DownQueueCred[port] := Functions.VirtualNetQueue.Init();
    end for;
    _statsTypeSpec := "";
    for up in 1:UpperPortNum loop
      if _statsTypeSpec <> "" then
        _statsTypeSpec := _statsTypeSpec + "|";
      end if;
      _statsTypeSpec := _statsTypeSpec
        + "upper_queue_size_" + String(up)
        + "|upper_queue_drops_" + String(up)
        + "|upper_ingress_pkgs_" + String(up)
        + "|upper_ingress_bytes_" + String(up)
        + "|upper_egress_pkgs_" + String(up)
        + "|upper_egress_bytes_" + String(up);
    end for;
    for lower in 1:LowerPortNum loop
      if _statsTypeSpec <> "" then
        _statsTypeSpec := _statsTypeSpec + "|";
      end if;
      _statsTypeSpec := _statsTypeSpec
        + "lower_queue_size_" + String(lower)
        + "|lower_queue_drops_" + String(lower)
        + "|lower_ingress_pkgs_" + String(lower)
        + "|lower_ingress_bytes_" + String(lower)
        + "|lower_egress_pkgs_" + String(lower)
        + "|lower_egress_bytes_" + String(lower);
    end for;
    _statsTypeSpec := _statsTypeSpec + "|local_forward_pkgs|local_forward_bytes|upper_no_route_drops|cpu_used|mem_used";
    _statsSchemaCred := Functions.Statistics.RegisterStatsSchema(_statsTag, _statsTypeSpec);
    assert(_statsSchemaCred > 0, "PhysicalMachine: failed to register statistics schema.");

    for up in 1:UpperPortNum loop
      StatusUpperIngressPackets[up] := 0;
      StatusUpperIngressBytes[up] := 0;
      StatusUpperEgressPackets[up] := 0;
      StatusUpperEgressBytes[up] := 0;
    end for;
    for lower in 1:LowerPortNum loop
      StatusLowerIngressPackets[lower] := 0;
      StatusLowerIngressBytes[lower] := 0;
      StatusLowerEgressPackets[lower] := 0;
      StatusLowerEgressBytes[lower] := 0;
    end for;
    StatusUpperDroppedNoRoute := 0;
    StatusLocalForwardPackets := 0;
    StatusLocalForwardBytes := 0;
    for lower in 1:LowerPortNum loop
      lowerIpCache[lower] := 0;
    end for;
    _lowerIpDirty := true;
    _upperIpsVersion := 0;
  end when;

  when sample(0, TICK_TIME) then

    // A. 仅当下游VM IP变化时，重建上游可见IP集合
    _lowerIpDirty := false;
    for lower in 1:LowerPortNum loop
      if pre(VirtualNetworkCableLower[lower].Ip) <> lowerIpCache[lower] then
        _lowerIpDirty := true;
      end if;
    end for;

    if _lowerIpDirty then
      for up in 1:UpperPortNum loop
        Functions.RealArray.Clear(IpsOfUpperCred[up]);
      end for;

      for lower in 1:LowerPortNum loop
        lowerIpCache[lower] := pre(VirtualNetworkCableLower[lower].Ip);
        _tempDelivered := false;
        for up in 1:UpperPortNum loop
          if (not _tempDelivered) and Functions.IpTool.InSubnet(lowerIpCache[lower], RealUpperPortIp[up], UpperPortMaskLevel[up]) then
            _tempOk := Functions.RealArray.Append(IpsOfUpperCred[up], lowerIpCache[lower]);
            assert(_tempOk, "PhysicalMachine: failed to append visible IP into upper array cred.");
            _tempDelivered := true;
          end if;
        end for;
      end for;

      _upperIpsVersion := pre(_upperIpsVersion) + 1;
    else
      _upperIpsVersion := pre(_upperIpsVersion);
    end if;

    // B. 处理下游发送：遍历每个下游端口接收的包数组，逐个路由
    _upperDroppedNoRouteAcc := pre(StatusUpperDroppedNoRoute);
    _localForwardPkgsAcc := pre(StatusLocalForwardPackets);
    _localForwardBytesAcc := pre(StatusLocalForwardBytes);
    for lower in 1:LowerPortNum loop
      _lowerIngressPkgsAcc := pre(StatusLowerIngressPackets[lower]);
      _lowerIngressBytesAcc := pre(StatusLowerIngressBytes[lower]);
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        if _i <= pre(VirtualNetworkCableLower[lower].PkgCountToUpper) then
          _tempPkgBuffer := pre(VirtualNetworkCableLower[lower].PkgsToUpper[_i]);
        (_snapshotOk, _snapshotIpFrom, _tempIpTo,
          _snapshotPortFrom, _snapshotPortTo, _snapshotPkgId,
          _tempPayloadSize, _snapshotTimestamp,
          _snapshotRequestId, _snapshotPayloadId) :=
          Functions.PacketRecord.GetFields(_tempPkgBuffer);
        assert(_snapshotOk, "PhysicalMachine: invalid packet from lower port");
        _lowerIngressPkgsAcc := _lowerIngressPkgsAcc + 1;
        _lowerIngressBytesAcc := _lowerIngressBytesAcc + _tempPayloadSize;
        _tempDelivered := false;
        if EnableLocalForwarding then
          for lowerTarget in 1:LowerPortNum loop
            if (not _tempDelivered) and (lowerIpCache[lowerTarget] == _tempIpTo) then
              _tempOk := Functions.VirtualNetQueue.Push(DownQueueCred[lowerTarget], _tempPkgBuffer);
              if _tempOk then
                _localForwardPkgsAcc := _localForwardPkgsAcc + 1;
                _localForwardBytesAcc := _localForwardBytesAcc + _tempPayloadSize;
              end if;
              _tempDelivered := true;
            end if;
          end for;
        end if;
        if not _tempDelivered then
          // 三步路由决策：非默认端口精确匹配 → 默认路由 → 丢弃
          for up in 1:UpperPortNum loop
            if (not _tempDelivered) and (up <> DefaultUpstreamIndex) then
              if Functions.IpTool.InSubnet(_tempIpTo, RealUpperPortIp[up], UpperPortMaskLevel[up]) then
                Functions.NetQueue.Push(UpQueueCred[up], _tempPkgBuffer);
                _tempDelivered := true;
              end if;
            end if;
          end for;
          if not _tempDelivered then
            if DefaultUpstreamIndex > 0 then
              Functions.NetQueue.Push(UpQueueCred[DefaultUpstreamIndex], _tempPkgBuffer);
            else
              _upperDroppedNoRouteAcc := _upperDroppedNoRouteAcc + 1;
              Functions.PacketRecord.Destroy(_tempPkgBuffer);
            end if;
          end if;
        end if;
        end if;
      end for;
      StatusLowerIngressPackets[lower] := _lowerIngressPkgsAcc;
      StatusLowerIngressBytes[lower] := _lowerIngressBytesAcc;
    end for;
    StatusUpperDroppedNoRoute := _upperDroppedNoRouteAcc;
    StatusLocalForwardPackets := _localForwardPkgsAcc;
    StatusLocalForwardBytes := _localForwardBytesAcc;

    // C. 处理上游返回：遍历每个上游端口接收的包数组，逐个下发到下游VM
    for up in 1:UpperPortNum loop
      _upperIngressPkgsAcc := pre(StatusUpperIngressPackets[up]);
      _upperIngressBytesAcc := pre(StatusUpperIngressBytes[up]);
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        if _i <= pre(NetworkCableUpper[up].PkgCountToLower) then
          _tempPkgBuffer := pre(NetworkCableUpper[up].PkgsToLower[_i]);
        (_snapshotOk, _snapshotIpFrom, _tempIpTo,
          _snapshotPortFrom, _snapshotPortTo, _snapshotPkgId,
          _tempPayloadSize, _snapshotTimestamp,
          _snapshotRequestId, _snapshotPayloadId) :=
          Functions.PacketRecord.GetFields(_tempPkgBuffer);
        assert(_snapshotOk, "PhysicalMachine: invalid packet from upper port");
        _upperIngressPkgsAcc := _upperIngressPkgsAcc + 1;
        _upperIngressBytesAcc := _upperIngressBytesAcc + _tempPayloadSize;
        _tempDelivered := false;
        for lower in 1:LowerPortNum loop
          if (not _tempDelivered) and (lowerIpCache[lower] == _tempIpTo) then
            Functions.VirtualNetQueue.Push(DownQueueCred[lower], _tempPkgBuffer);
            _tempDelivered := true;
          end if;
        end for;
        if not _tempDelivered then
          Functions.PacketRecord.Destroy(_tempPkgBuffer);
        end if;
        end if;
      end for;
      StatusUpperIngressPackets[up] := _upperIngressPkgsAcc;
      StatusUpperIngressBytes[up] := _upperIngressBytesAcc;
    end for;

    // D. 向下游出队：对每个下游端口循环 Pop 最多 MAX_PKGS_PER_TICK 个包
    for lower in 1:LowerPortNum loop
      _downEgressCount := 0;
      _queueHasPacket := true;
      _lowerEgressPkgsAcc := pre(StatusLowerEgressPackets[lower]);
      _lowerEgressBytesAcc := pre(StatusLowerEgressBytes[lower]);
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        if _queueHasPacket then
          (_tempOk, _tempPkgBuffer) := Functions.VirtualNetQueue.Pop(DownQueueCred[lower]);
          if _tempOk then
            _downEgressCount := _downEgressCount + 1;
            assert(Functions.PacketRecord.GetIpTo(_tempPkgBuffer) > 0, "PM: 下游IP不能为0");
            VirtualNetworkCableLower[lower].PkgsToLower[_i] := _tempPkgBuffer;
            _lowerEgressPkgsAcc := _lowerEgressPkgsAcc + 1;
            _lowerEgressBytesAcc := _lowerEgressBytesAcc + Functions.PacketRecord.GetPayloadSize(_tempPkgBuffer);
          else
            _queueHasPacket := false;
            VirtualNetworkCableLower[lower].PkgsToLower[_i] := EMPTY_PKG;
          end if;
        else
          VirtualNetworkCableLower[lower].PkgsToLower[_i] := EMPTY_PKG;
        end if;
      end for;
      VirtualNetworkCableLower[lower].PkgCountToLower := _downEgressCount;
      StatusLowerEgressPackets[lower] := _lowerEgressPkgsAcc;
      StatusLowerEgressBytes[lower] := _lowerEgressBytesAcc;
    end for;

    // E. 向上游出队：对每个上游端口循环 Pop 最多 MAX_PKGS_PER_TICK 个包
    for up in 1:UpperPortNum loop
      (_netBatchCount, _netBatchCreds) :=
        Functions.NetQueue.PopReadyBatchAndTickRaw(
          UpQueueCred[up], time, hybrisim.MAX_PKGS_PER_TICK);
      _upEgressCount := _netBatchCount;
      _upperEgressPkgsAcc := pre(StatusUpperEgressPackets[up]);
      _upperEgressBytesAcc := pre(StatusUpperEgressBytes[up]);
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        if _i <= _netBatchCount then
          _tempPkgBuffer := Records.NetPackageRecord(
            PkgCred=_netBatchCreds[_i]);
          NetworkCableUpper[up].PkgsToUpper[_i] := _tempPkgBuffer;
          _upperEgressPkgsAcc := _upperEgressPkgsAcc + 1;
          _upperEgressBytesAcc := _upperEgressBytesAcc + Functions.PacketRecord.GetPayloadSize(_tempPkgBuffer);
        else
          NetworkCableUpper[up].PkgsToUpper[_i] := EMPTY_PKG;
        end if;
      end for;
      NetworkCableUpper[up].PkgCountToUpper := _upEgressCount;
      StatusUpperEgressPackets[up] := _upperEgressPkgsAcc;
      StatusUpperEgressBytes[up] := _upperEgressBytesAcc;
    end for;

  end when;

  // 按固定仿真时间间隔上报统计信息
  when sample(0, STATS_REPORT_INTERVAL) then
    _upQueueSum := 0;
    for up in 1:UpperPortNum loop
      StatusQueueSizeUp[up] := Functions.NetQueue.Size(UpQueueCred[up]);
      StatusQueueDropCountUp[up] := Functions.NetQueue.DropCount(UpQueueCred[up]);
      _upQueueSum := _upQueueSum + StatusQueueSizeUp[up];
    end for;
    _downQueueSum := 0;
    for lower in 1:LowerPortNum loop
      StatusQueueSizeDown[lower] := Functions.VirtualNetQueue.Size(DownQueueCred[lower]);
      StatusQueueDropCountDown[lower] := Functions.VirtualNetQueue.DropCount(DownQueueCred[lower]);
      _downQueueSum := _downQueueSum + StatusQueueSizeDown[lower];
    end for;
    StatusCpuUsed := CpuBase
      + CpuPerUpQueueItem * _upQueueSum
      + CpuPerDownQueueItem * _downQueueSum;
    StatusMemUsed := MemBase
      + MemPerUpQueueItem * _upQueueSum
      + MemPerDownQueueItem * _downQueueSum;

    _statsIndex := 1;
    for up in 1:UpperPortNum loop
      _statsValues[_statsIndex] := StatusQueueSizeUp[up];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusQueueDropCountUp[up];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusUpperIngressPackets[up];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusUpperIngressBytes[up];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusUpperEgressPackets[up];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusUpperEgressBytes[up];
      _statsIndex := _statsIndex + 1;
    end for;

    for lower in 1:LowerPortNum loop
      _statsValues[_statsIndex] := StatusQueueSizeDown[lower];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusQueueDropCountDown[lower];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusLowerIngressPackets[lower];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusLowerIngressBytes[lower];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusLowerEgressPackets[lower];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusLowerEgressBytes[lower];
      _statsIndex := _statsIndex + 1;
    end for;

    _statsValues[_statsIndex] := StatusLocalForwardPackets;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusLocalForwardBytes;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpperDroppedNoRoute;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusCpuUsed;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusMemUsed;
    Functions.Statistics.ReportStatsBatch(_statsSchemaCred, time, _statsValues);
  end when;

  when terminal() then
    for port in 1:UpperPortNum loop
      Functions.NetQueue.Destroy(UpQueueCred[port]);
      Functions.RealArray.Destroy(IpsOfUpperCred[port]);
    end for;
    for port in 1:LowerPortNum loop
      Functions.VirtualNetQueue.Destroy(DownQueueCred[port]);
    end for;
  end when;

end PhysicalMachine;
