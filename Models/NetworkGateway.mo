model NetworkGateway "网关路由器"
  annotation(__MWORKS(version="2025b"),Icon(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2}),graphics = {Polygon(origin={0,0},
lineColor={0,0,0},
fillColor={165,255,155},
fillPattern=FillPattern.Solid,
lineThickness=0.5,
points={{100,0},{70,70},{0,100},{-70,70},{-100,0},{-70,-70},{0,-100},{70,-70}}), Text(origin={0,118},
lineColor={0,0,0},
extent={{-97,17},{97,-17}},
textString="NG",
textStyle={TextStyle.None},
textColor={0,0,0}), Text(origin={0,-118},
lineColor={0,0,0},
extent={{-177.25,14},{177.25,-14}},
textString="%name",
textStyle={TextStyle.None},
textColor={0,0,0}), Text(origin={0,-154},
lineColor={0,0,0},
extent={{-177.25,10},{177.25,-10}},
textString="%Ip/%MaskLevel",
textStyle={TextStyle.None},
textColor={0,0,0}), Polygon(origin={0,16},
lineColor={0,207,0},
fillColor={63,63,63},
pattern=LinePattern.None,
fillPattern=FillPattern.Solid,
lineThickness=1,
points={{-75,0},{-50,16},{-50,8},{50,8},{50,16},{75,0},{50,-16},{50,-8},{-50,-8},{-50,-16}}), Rectangle(origin={0,-35},
lineColor={78,78,78},
fillColor={255,255,255},
fillPattern=FillPattern.Solid,
lineThickness=1.5,
extent={{-65,15},{65,-15}}), Rectangle(origin={-36,-35},
lineColor={60,140,80},
fillColor={63,63,63},
pattern=LinePattern.None,
fillPattern=FillPattern.Solid,
lineThickness=0.5,
extent={{-6,6},{6,-6}}), Rectangle(origin={-12,-35},
lineColor={60,140,80},
fillColor={63,63,63},
pattern=LinePattern.None,
fillPattern=FillPattern.Solid,
lineThickness=0.5,
extent={{-6,6},{6,-6}}), Rectangle(origin={12,-35},
lineColor={60,140,80},
fillColor={63,63,63},
pattern=LinePattern.None,
fillPattern=FillPattern.Solid,
lineThickness=0.5,
extent={{-6,6},{6,-6}}), Rectangle(origin={36,-35},
lineColor={60,140,80},
fillColor={63,63,63},
pattern=LinePattern.None,
fillPattern=FillPattern.Solid,
lineThickness=0.5,
extent={{-6,6},{6,-6}})}));

  import Functions.IpTool;
  import Functions.NetQueue;
  import Functions.RealArray;
  import Functions.Statistics;

  // ========== 参数 ==========
  parameter Integer Ip[4](min=0, max=255, each start=0) "网络地址，为简化模型，假设掩码位置都为0，例如172.7.0.0/16";
  parameter Integer MaskLevel(min=0, max=32) "子网掩码";

  parameter Integer LowerPortNum(min=1)=1 "向下端口数量";
  parameter Real LowerPortBandwidth[LowerPortNum] "下行网口带宽";
  parameter Real LowerPortPropagationDelay[LowerPortNum] "下行网口传播延迟";

  Connectors.NetworkCable NetworkCableUpper 
    annotation (Placement(transformation(origin={-100,0},
extent={{-10,-10},{10,10}})));
  Connectors.NetworkCable NetworkCableLower[LowerPortNum] 
    annotation (Placement(transformation(origin={100,0},
extent={{-10,-10},{10,10}})));

  // ========== 信息量 ==========
  final Real RealIp = Functions.IpTool.Ipv4ToReal(Ip) "数字量的IP地址";
  discrete Real IpsOfGatewayCred(start=-1) "汇总后的本地IP集合凭证";
  discrete Integer IpsOfGatewayVersion(start=0) "本网关汇总IP集合版本";
  discrete Integer LowerIpsVersionCache[LowerPortNum](each start=-1);
  discrete Boolean _ipsDirty(start=true);

  discrete Integer StatusQueueSizeUp(start=0);
  discrete Integer StatusQueueDropCountUp(start=0);
  discrete Integer StatusQueueSizeDown[LowerPortNum](each start=0);
  discrete Integer StatusQueueDropCountDown[LowerPortNum](each start=0);
  discrete Integer StatusLowerIngressPackets[LowerPortNum](each start=0) "各下行口累计收到的包数";
  discrete Real StatusLowerIngressBytes[LowerPortNum](each start=0) "各下行口累计收到的字节数";
  discrete Integer StatusLowerEgressPackets[LowerPortNum](each start=0) "各下行口累计发出的包数";
  discrete Real StatusLowerEgressBytes[LowerPortNum](each start=0) "各下行口累计发出的字节数";
  discrete Integer StatusUpperIngressPackets(start=0) "上行口累计收到的包数";
  discrete Real StatusUpperIngressBytes(start=0) "上行口累计收到的字节数";
  discrete Integer StatusUpperEgressPackets(start=0) "上行口累计发出的包数";
  discrete Real StatusUpperEgressBytes(start=0) "上行口累计发出的字节数";
  discrete Real StatusTotalForwardedBytes(start=0) "累计转发字节数";
  discrete Integer StatusUpperDroppedNoRoute(start=0) "上游返回包无路由丢弃数";

protected
  final String _statsTag = "network-gateway-" + getInstanceName();
  final parameter Integer _statsCount = 8 + 6 * LowerPortNum;

  // ========== 队列凭证 ==========
  discrete Real UpQueueCred(start=-1);
  discrete Real DownQueueCred[LowerPortNum](each start=-1);

  // ========== 内部量 ==========
  discrete Boolean _inLower(start=false);
  discrete Boolean _deliveredToUpper(start=false);
  discrete Records.NetPackageRecord _tempPkgFromLower;
  discrete Records.NetPackageRecord _tempPkgFromUpper;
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
  discrete Real _forwardedBytesAcc "累计转发字节累加器";
  discrete Integer _upperDroppedNoRouteAcc "上游无路由丢弃累加器";
  discrete Integer _netBatchCount;
  discrete Real _netBatchCreds[hybrisim.MAX_PKGS_PER_TICK];
  discrete Real _statsSchemaCred(start=0);
  discrete String _statsTypeSpec(start="");
  discrete Real _statsValues[_statsCount];
  discrete Integer _statsIndex;

// 恒等式
equation
  // 链路参数
  NetworkCableUpper.IpsOfConnectorCred = IpsOfGatewayCred;
  NetworkCableUpper.LowerConnected = true;
  NetworkCableUpper.IpsVersion = IpsOfGatewayVersion;
  // 为未连接的上游端口提供默认值
  if cardinality(NetworkCableUpper) == 0 then
    for _ci in 1:hybrisim.MAX_PKGS_PER_TICK loop
      NetworkCableUpper.PkgsToLower[_ci] = EMPTY_PKG;
    end for;
    NetworkCableUpper.PkgCountToLower = 0;
    NetworkCableUpper.Bandwidth = 0;
    NetworkCableUpper.PropagationDelay = 0;
    NetworkCableUpper.UpperConnected = false;
  end if;
  for port in 1:LowerPortNum loop
    NetworkCableLower[port].Bandwidth = LowerPortBandwidth[port];
    NetworkCableLower[port].PropagationDelay = LowerPortPropagationDelay[port];
    NetworkCableLower[port].UpperConnected = true;
  end for;
// 计算
algorithm
  when initial() then
    IpsOfGatewayCred := Functions.RealArray.Create(LowerPortNum);
    for port in 1:LowerPortNum loop
      LowerIpsVersionCache[port] := -1;
    end for;
    IpsOfGatewayVersion := 0;
    _ipsDirty := true;

    // 初始化上/下行队列
    if NetworkCableUpper.UpperConnected and (NetworkCableUpper.Bandwidth > 0) then
      UpQueueCred := Functions.NetQueue.Init(NetworkCableUpper.Bandwidth, NetworkCableUpper.PropagationDelay);
    else
      UpQueueCred := -1;
    end if;
    for port in 1:LowerPortNum loop
      // Use the resolved link value, as the peer's upstream queue does.
      DownQueueCred[port] := Functions.NetQueue.Init(LowerPortBandwidth[port], NetworkCableLower[port].PropagationDelay);
    end for;

    _statsTypeSpec := "upper_queue_size|upper_queue_drops|upper_ingress_pkgs|upper_ingress_bytes|upper_egress_pkgs|upper_egress_bytes";
    for port in 1:LowerPortNum loop
      _statsTypeSpec := _statsTypeSpec
        + "|lower_queue_size_" + String(port)
        + "|lower_queue_drops_" + String(port)
        + "|lower_ingress_pkgs_" + String(port)
        + "|lower_ingress_bytes_" + String(port)
        + "|lower_egress_pkgs_" + String(port)
        + "|lower_egress_bytes_" + String(port);
    end for;
    _statsTypeSpec := _statsTypeSpec
      + "|total_forwarded_bytes|upper_no_route_drops";
    _statsSchemaCred := Functions.Statistics.RegisterStatsSchema(
      _statsTag, _statsTypeSpec);
    assert(_statsSchemaCred > 0,
      "NetworkGateway: failed to register statistics schema.");

    StatusUpperIngressPackets := 0;
    StatusUpperIngressBytes := 0;
    StatusUpperEgressPackets := 0;
    StatusUpperEgressBytes := 0;
    for port in 1:LowerPortNum loop
      StatusLowerIngressPackets[port] := 0;
      StatusLowerIngressBytes[port] := 0;
      StatusLowerEgressPackets[port] := 0;
      StatusLowerEgressBytes[port] := 0;
    end for;
  end when;

  when sample(0, TICK_TIME) then
    // ── 性能监测：记录本 tick 总耗时 ──

    // A. 仅当下游IP集合版本变化时，重建本网关可见IP集合
    _ipsDirty := false;
    for port in 1:LowerPortNum loop
      if pre(NetworkCableLower[port].IpsVersion) <> LowerIpsVersionCache[port] then
        _ipsDirty := true;
      end if;
    end for;

    if _ipsDirty then
      Functions.RealArray.Clear(IpsOfGatewayCred);
      for port in 1:LowerPortNum loop
        Functions.IpTool.MergeIpsInSubnetCred(
          pre(NetworkCableLower[port].IpsOfConnectorCred),
          RealIp,
          MaskLevel,
          IpsOfGatewayCred);
        LowerIpsVersionCache[port] := pre(NetworkCableLower[port].IpsVersion);
      end for;
      IpsOfGatewayVersion := pre(IpsOfGatewayVersion) + 1;
    else
      IpsOfGatewayVersion := pre(IpsOfGatewayVersion);
    end if;

    // B. 处理下游发送：遍历每个 LowerPort 接收的包数组，逐个路由
    for port in 1:LowerPortNum loop
      _lowerIngressPkgsAcc := pre(StatusLowerIngressPackets[port]);
      _lowerIngressBytesAcc := pre(StatusLowerIngressBytes[port]);
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        if (_i <= pre(NetworkCableLower[port].PkgCountToUpper)) and NetworkCableLower[port].LowerConnected then
          _tempPkgFromLower := pre(NetworkCableLower[port].PkgsToUpper[_i]);
          (_snapshotOk, _snapshotIpFrom, _snapshotIpTo,
            _snapshotPortFrom, _snapshotPortTo, _snapshotPkgId,
            _snapshotPayloadSize, _snapshotTimestamp,
            _snapshotRequestId, _snapshotPayloadId) :=
            Functions.PacketRecord.GetFields(_tempPkgFromLower);
          assert(_snapshotOk, "NetworkGateway: invalid packet from lower port");
          _lowerIngressPkgsAcc := _lowerIngressPkgsAcc + 1;
          _lowerIngressBytesAcc := _lowerIngressBytesAcc + _snapshotPayloadSize;
          _inLower := false;
          for p in 1:LowerPortNum loop
            if (not _inLower) and Functions.IpTool.IsIpInCredSet(_snapshotIpTo, NetworkCableLower[p].IpsOfConnectorCred) then
              Functions.NetQueue.Push(DownQueueCred[p], _tempPkgFromLower);
              _inLower := true;
            end if;
          end for;
          if not _inLower then
            if UpQueueCred >= 0 then
              Functions.NetQueue.Push(UpQueueCred, _tempPkgFromLower);
            else
              Functions.PacketRecord.Destroy(_tempPkgFromLower);
            end if;
          end if;
        end if;
      end for;
      StatusLowerIngressPackets[port] := _lowerIngressPkgsAcc;
      StatusLowerIngressBytes[port] := _lowerIngressBytesAcc;
    end for;

    // C. 处理上游返回：遍历上游接收的包数组，逐个路由
    _upperIngressPkgsAcc := pre(StatusUpperIngressPackets);
    _upperIngressBytesAcc := pre(StatusUpperIngressBytes);
    _upperDroppedNoRouteAcc := pre(StatusUpperDroppedNoRoute);
    if NetworkCableUpper.UpperConnected then
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        if _i <= pre(NetworkCableUpper.PkgCountToLower) then
          _tempPkgFromUpper := pre(NetworkCableUpper.PkgsToLower[_i]);
        (_snapshotOk, _snapshotIpFrom, _snapshotIpTo,
          _snapshotPortFrom, _snapshotPortTo, _snapshotPkgId,
          _snapshotPayloadSize, _snapshotTimestamp,
          _snapshotRequestId, _snapshotPayloadId) :=
          Functions.PacketRecord.GetFields(_tempPkgFromUpper);
        assert(_snapshotOk, "NetworkGateway: invalid packet from upper port");
        _upperIngressPkgsAcc := _upperIngressPkgsAcc + 1;
        _upperIngressBytesAcc := _upperIngressBytesAcc + _snapshotPayloadSize;
        _deliveredToUpper := false;
        for p in 1:LowerPortNum loop
          if (not _deliveredToUpper) and Functions.IpTool.IsIpInCredSet(_snapshotIpTo, NetworkCableLower[p].IpsOfConnectorCred) then
            Functions.NetQueue.Push(DownQueueCred[p], _tempPkgFromUpper);
            _deliveredToUpper := true;
          end if;
        end for;
          if not _deliveredToUpper then
            _upperDroppedNoRouteAcc := _upperDroppedNoRouteAcc + 1;
            Functions.PacketRecord.Destroy(_tempPkgFromUpper);
          end if;
        end if;
      end for;
    end if;
    StatusUpperIngressPackets := _upperIngressPkgsAcc;
    StatusUpperIngressBytes := _upperIngressBytesAcc;
    StatusUpperDroppedNoRoute := _upperDroppedNoRouteAcc;

    // D. 向下游出队：对每个 LowerPort 循环 Pop 最多 MAX_PKGS_PER_TICK 个包
    _forwardedBytesAcc := pre(StatusTotalForwardedBytes);
    for port in 1:LowerPortNum loop
      (_netBatchCount, _netBatchCreds) :=
        Functions.NetQueue.PopReadyBatchAndTickRaw(
          DownQueueCred[port], time, hybrisim.MAX_PKGS_PER_TICK);
      _downEgressCount := _netBatchCount;
      _lowerEgressPkgsAcc := pre(StatusLowerEgressPackets[port]);
      _lowerEgressBytesAcc := pre(StatusLowerEgressBytes[port]);
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        if _i <= _netBatchCount then
          _tempPkgFromLower := Records.NetPackageRecord(
            PkgCred=_netBatchCreds[_i]);
          NetworkCableLower[port].PkgsToLower[_i] := _tempPkgFromLower;
          _lowerEgressPkgsAcc := _lowerEgressPkgsAcc + 1;
          _lowerEgressBytesAcc := _lowerEgressBytesAcc + Functions.PacketRecord.GetPayloadSize(_tempPkgFromLower);
          _forwardedBytesAcc := _forwardedBytesAcc + Functions.PacketRecord.GetPayloadSize(_tempPkgFromLower);
        else
          NetworkCableLower[port].PkgsToLower[_i] := EMPTY_PKG;
        end if;
      end for;
      NetworkCableLower[port].PkgCountToLower := _downEgressCount;
      StatusLowerEgressPackets[port] := _lowerEgressPkgsAcc;
      StatusLowerEgressBytes[port] := _lowerEgressBytesAcc;
    end for;

    // E. 向上游出队：循环 Pop 最多 MAX_PKGS_PER_TICK 个包
    _upEgressCount := 0;
    _upperEgressPkgsAcc := pre(StatusUpperEgressPackets);
    _upperEgressBytesAcc := pre(StatusUpperEgressBytes);
    if UpQueueCred >= 0 then
      (_netBatchCount, _netBatchCreds) :=
        Functions.NetQueue.PopReadyBatchAndTickRaw(
          UpQueueCred, time, hybrisim.MAX_PKGS_PER_TICK);
      _upEgressCount := _netBatchCount;
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        if _i <= _netBatchCount then
          _tempPkgFromUpper := Records.NetPackageRecord(
            PkgCred=_netBatchCreds[_i]);
          NetworkCableUpper.PkgsToUpper[_i] := _tempPkgFromUpper;
          _upperEgressPkgsAcc := _upperEgressPkgsAcc + 1;
          _upperEgressBytesAcc := _upperEgressBytesAcc + Functions.PacketRecord.GetPayloadSize(_tempPkgFromUpper);
          _forwardedBytesAcc := _forwardedBytesAcc + Functions.PacketRecord.GetPayloadSize(_tempPkgFromUpper);
        else
          NetworkCableUpper.PkgsToUpper[_i] := EMPTY_PKG;
        end if;
      end for;
    else
      for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
        NetworkCableUpper.PkgsToUpper[_i] := EMPTY_PKG;
      end for;
    end if;
    NetworkCableUpper.PkgCountToUpper := _upEgressCount;
    StatusUpperEgressPackets := _upperEgressPkgsAcc;
    StatusUpperEgressBytes := _upperEgressBytesAcc;
    StatusTotalForwardedBytes := _forwardedBytesAcc;

    // ── 性能监测：记录本 tick 总耗时 ──

  end when;

  // 队列状态仅用于观测，按统计周期更新，避免每个网络 tick 跨 C ABI 查询。
  when sample(0, STATS_REPORT_INTERVAL) then
    StatusQueueSizeUp := if UpQueueCred >= 0 then Functions.NetQueue.Size(UpQueueCred) else 0;
    StatusQueueDropCountUp := if UpQueueCred >= 0 then Functions.NetQueue.DropCount(UpQueueCred) else 0;
    for port in 1:LowerPortNum loop
      StatusQueueSizeDown[port] := Functions.NetQueue.Size(DownQueueCred[port]);
      StatusQueueDropCountDown[port] := Functions.NetQueue.DropCount(DownQueueCred[port]);
    end for;

    _statsIndex := 1;
    _statsValues[_statsIndex] := StatusQueueSizeUp;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusQueueDropCountUp;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpperIngressPackets;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpperIngressBytes;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpperEgressPackets;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpperEgressBytes;
    _statsIndex := _statsIndex + 1;
    for port in 1:LowerPortNum loop
      _statsValues[_statsIndex] := StatusQueueSizeDown[port];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusQueueDropCountDown[port];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusLowerIngressPackets[port];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusLowerIngressBytes[port];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusLowerEgressPackets[port];
      _statsIndex := _statsIndex + 1;
      _statsValues[_statsIndex] := StatusLowerEgressBytes[port];
      _statsIndex := _statsIndex + 1;
    end for;
    _statsValues[_statsIndex] := StatusTotalForwardedBytes;
    _statsIndex := _statsIndex + 1;
    _statsValues[_statsIndex] := StatusUpperDroppedNoRoute;
    Functions.Statistics.ReportStatsBatch(_statsSchemaCred, time, _statsValues);
  end when;

  when terminal() then
    if UpQueueCred >= 0 then
      Functions.NetQueue.Destroy(UpQueueCred);
    end if;
    for port in 1:LowerPortNum loop
      Functions.NetQueue.Destroy(DownQueueCred[port]);
    end for;
    if IpsOfGatewayCred >= 0 then
      Functions.RealArray.Destroy(IpsOfGatewayCred);
    end if;
  end when;

end NetworkGateway;
