model User "External user group (multiple sub-users with independent IPs)"
  annotation(__MWORKS(version="2025b"), Icon(coordinateSystem(extent={{-100,-100},{100,100}},
    grid={2,2}), graphics = {Polygon(origin={0,0},
    fillColor={255,255,204},
    fillPattern=FillPattern.Solid,
        points={{100,0},{70,70},{0,100},{-70,70},{-100,0},{-70,-70},{0,-100},{70,-70}}), Text(origin={0,-118},
        lineColor={0,0,0},
        extent={{-177.25,14},{177.25,-14}},
        textString="USER",
        textColor={0,0,0}), Text(origin={0,-154},
        lineColor={0,0,0},
        extent={{-177.25,10},{177.25,-10}},
        textString="%UserName",
        textStyle={TextStyle.None},
        textColor={0,0,0}), Ellipse(origin={3.6788e-21,18},
    fillColor={255,255,255},
    fillPattern=FillPattern.Solid,
    extent={{-40,40},{40,-40}}), Polygon(origin={0,-77},
    fillColor={255,255,255},
    fillPattern=FillPattern.Solid,
    points={{0,-23},{-70,7.00004},{-50,40},{50,40},{70,7.00004}})}));

  import Functions.Statistics;

  parameter String UserName "Policy name for this user";

  Connectors.NetworkCable networkCable 
    annotation (Placement(transformation(origin={-100,-8.88178e-16},
      extent={{-10,-10},{10,10}})));

  // ── 状态统计（聚合值，每 tick 从 C++ 查询）──
  discrete Integer StatusTotalPkgsSent(start=0) "Total emitted packages";
  discrete Real StatusTotalBytesSent(start=0) "Total emitted payload bytes";
  discrete Integer StatusTotalResponsesReceived(start=0) "Total received responses";
  discrete Real StatusTotalResponseBytes(start=0) "Total response payload bytes";
  discrete Real StatusTotalResponseDelay(start=0) "Accumulated response delay";
  discrete Integer StatusTotalTimeouts(start=0) "Total request timeouts";
  discrete Integer StatusOutstandingPkgs(start=0) "Current outstanding requests";
  discrete Integer StatusOrphanResponses(start=0) "Responses without a matching request";
  discrete Integer StatusUserCount(start=1) "Number of sub-users";
  discrete Integer StatusPacketDataEntries(start=0) "Current global PacketDataStore entries";
  discrete Integer StatusListenerConnectionCount(start=0);
  discrete Integer StatusListenerActiveResponses(start=0);
  discrete Integer StatusListenerMaxActiveResponses(start=0);
  discrete Integer StatusListenerPendingTimeouts(start=0);
  discrete Integer StatusListenerMaxPendingTimeouts(start=0);
  discrete Real StatusListenerTimeoutsScheduled(start=0);
  discrete Real StatusListenerTimeoutsCancelled(start=0);
  discrete Real StatusListenerTimeoutsFired(start=0);
  discrete Real StatusListenerResponseDispatchCount(start=0);
  discrete Real StatusListenerResponseDispatchWaitMsTotal(start=0);
  discrete Real StatusListenerResponseDispatchWaitMsMax(start=0);

  parameter Integer OutstandingBufferCapacity(min=1) = 2048 "Outstanding请求缓冲区容量（需≥策略中的outstanding_buffer_size）";
protected
  final String _statsTag = "user-" + getInstanceName();
  final parameter Integer _statsCount = 21;

  discrete Real _cred(start=-1);
  discrete Real _ipArrayCred(start=-1);
  discrete Integer _ipArrayVersion(start=0);
  discrete Integer _userCount(start=1);

  // Temp vars for emit/response
  discrete Real _emitPkgCreds[hybrisim.MAX_PKGS_PER_TICK];
  discrete Boolean _slotFound;
  discrete Boolean _responseMatched;
  discrete Real _responseDelay;
  discrete Records.NetPackageRecord _respPkg;
  discrete Integer _timedOutCount;
  discrete Integer _emitCount "本 tick 实际发射的包数量";
  discrete Real _statsSchemaCred(start=0);
  discrete Real _statsValues[_statsCount];

equation
  networkCable.LowerConnected = true;
  networkCable.IpsOfConnectorCred = _ipArrayCred;
  networkCable.IpsVersion = _ipArrayVersion;

algorithm
  when initial() then
    assert(UserName <> "", "User: UserName must be specified.");

    // Create UserRuntime — C++ 内部根据 count 创建多个子用户
    _cred := Functions.UserRuntime.Create(UserName);
    _userCount := Functions.UserRuntime.GetUserCount(_cred);
    StatusUserCount := _userCount;

    _statsSchemaCred := Functions.Statistics.RegisterStatsSchema(
      _statsTag,
      "total_pkgs_sent|total_bytes_sent|total_responses_received|total_response_bytes|total_response_delay|total_timeouts|outstanding_pkgs|orphan_responses|user_count|packet_data_entries|listener_connection_count|listener_active_responses|listener_max_active_responses|listener_pending_timeouts|listener_max_pending_timeouts|listener_timeouts_scheduled|listener_timeouts_cancelled|listener_timeouts_fired|listener_response_dispatch_count|listener_response_dispatch_wait_ms_total|listener_response_dispatch_wait_ms_max");
    assert(_statsSchemaCred > 0, "User: failed to register statistics schema.");

    // 校验 simulated outstanding 容量；real模式运行时返回0
    assert(Functions.UserRuntime.GetOutstandingBufferSize(_cred)
           <= OutstandingBufferCapacity,
      "User: policy outstanding buffer exceeds internal capacity.");

    // 注册共享 IP 到 NetworkCable（所有子用户共享同一 IP）
    _ipArrayCred := Functions.RealArray.Create(1);
    assert(_ipArrayCred >= 0, "User: failed to create IP array cred.");
    _slotFound := Functions.RealArray.Append(
      _ipArrayCred,
      Functions.UserRuntime.GetIp(_cred));
    assert(_slotFound, "User: failed to append IP.");
    _ipArrayVersion := 1;

    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      networkCable.PkgsToUpper[_i] := hybrisim.EMPTY_PKG;
    end for;
    networkCable.PkgCountToUpper := 0;
  end when;

  when sample(0, TICK_TIME) then
    // ── 1. 批量发射（每个槽位在本 when 中只赋值一次，避免 MWORKS 后端崩溃）──
    (_emitCount, _emitPkgCreds) := Functions.UserRuntime.TryEmitBatchRaw(
      _cred, time, hybrisim.MAX_PKGS_PER_TICK);
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      if _i <= _emitCount then
        networkCable.PkgsToUpper[_i] := Records.NetPackageRecord(
          PkgCred=_emitPkgCreds[_i]);
      else
        networkCable.PkgsToUpper[_i] := hybrisim.EMPTY_PKG;
      end if;
    end for;
    networkCable.PkgCountToUpper := _emitCount;

    // ── 2. 批量响应处理（遍历上游返回的包数组，逐个交给 C++ 匹配）──
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      if _i <= pre(networkCable.PkgCountToLower) then
        _respPkg := pre(networkCable.PkgsToLower[_i]);
        (_responseMatched, _responseDelay) := Functions.UserRuntime.HandleResponse(
          _cred, _respPkg, time);
      end if;
    end for;

    // ── 3. 超时检测（C++ 内部扫描）──
    _timedOutCount := Functions.UserRuntime.CheckTimeouts(_cred, time);

  end when;

  // 聚合状态不参与请求处理，按统计周期读取。
  when sample(0, STATS_REPORT_INTERVAL) then
    StatusTotalPkgsSent := Functions.UserRuntime.GetTotalPkgsSent(_cred);
    StatusTotalBytesSent := Functions.UserRuntime.GetTotalBytesSent(_cred);
    StatusTotalResponsesReceived := Functions.UserRuntime.GetTotalResponsesReceived(_cred);
    StatusTotalResponseBytes := Functions.UserRuntime.GetTotalResponseBytes(_cred);
    StatusTotalResponseDelay := Functions.UserRuntime.GetTotalResponseDelay(_cred);
    StatusTotalTimeouts := Functions.UserRuntime.GetTotalTimeouts(_cred);
    StatusOutstandingPkgs := Functions.UserRuntime.GetOutstandingCount(_cred);
    StatusOrphanResponses := Functions.UserRuntime.GetOrphanResponses(_cred);
    StatusPacketDataEntries := Functions.PacketData.Size();
    (StatusListenerConnectionCount, StatusListenerActiveResponses,
      StatusListenerMaxActiveResponses, StatusListenerPendingTimeouts,
      StatusListenerMaxPendingTimeouts, StatusListenerTimeoutsScheduled,
      StatusListenerTimeoutsCancelled, StatusListenerTimeoutsFired,
      StatusListenerResponseDispatchCount,
      StatusListenerResponseDispatchWaitMsTotal,
      StatusListenerResponseDispatchWaitMsMax) :=
      Functions.UserRuntime.GetListenerDiagnostics(_cred);
    _statsValues := {
      StatusTotalPkgsSent,
      StatusTotalBytesSent,
      StatusTotalResponsesReceived,
      StatusTotalResponseBytes,
      StatusTotalResponseDelay,
      StatusTotalTimeouts,
      StatusOutstandingPkgs,
      StatusOrphanResponses,
      StatusUserCount,
      StatusPacketDataEntries,
      StatusListenerConnectionCount,
      StatusListenerActiveResponses,
      StatusListenerMaxActiveResponses,
      StatusListenerPendingTimeouts,
      StatusListenerMaxPendingTimeouts,
      StatusListenerTimeoutsScheduled,
      StatusListenerTimeoutsCancelled,
      StatusListenerTimeoutsFired,
      StatusListenerResponseDispatchCount,
      StatusListenerResponseDispatchWaitMsTotal,
      StatusListenerResponseDispatchWaitMsMax};
    Functions.Statistics.ReportStatsBatch(_statsSchemaCred, time, _statsValues);
  end when;

  when terminal() then
    Functions.UserRuntime.Destroy(_cred);
    Functions.RealArray.Destroy(_ipArrayCred);
  end when;

end User;
