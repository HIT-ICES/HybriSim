model Sidecar "Sidecar"
  annotation(__MWORKS(version="2025b"),Icon(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2}),graphics = {Polygon(origin={0,0},
fillColor={248,220,255},
fillPattern=FillPattern.Solid,
points={{100,0},{70,70},{0,100},{-70,70},{-100,0},{-70,-70},{0,-100},{70,-70}}), Text(origin={2.13163e-14,-112},
lineColor={0,0,0},
extent={{-169.25,12},{169.25,-12}},
textString="-",
textStyle={TextStyle.None},
textColor={0,0,0}), Ellipse(origin={1.42109e-14,-1.77636e-15},
fillColor={255,255,255},
fillPattern=FillPattern.Solid,
extent={{-43,43},{43,-43}}), Text(origin={0,113},
lineColor={0,0,0},
extent={{-97,17},{97,-17}},
textString="Sidecar",
textStyle={TextStyle.None},
textColor={0,0,0})}));

  import Functions.SidecarDispatchPolicy;

  Connectors.PodSidecarSolt podSoltToPod 
    annotation(Placement(transformation(origin={100,0},
extent={{-10,-10},{10,10}})));
  Connectors.PodSolt podSoltToVm 
    annotation(Placement(transformation(origin={-100,0},
extent={{-10,-10},{10,10}})));

protected
  // 目的地址决策结果
  discrete Real _decidedIpTo;
  discrete Integer _decidedPortTo;
  discrete Records.NetPackageRecord _inPkg;
  discrete String _fromPodName;
  discrete String _toService;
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
  discrete Integer _podMetadataVersionCache(start=-1);
  // ── 多包批量处理索引（for 循环单包方案）──
  discrete Integer _vmEgressCount "向VM发送数组写入索引";
  discrete Integer _podEgressCount "向Pod发送数组写入索引";
algorithm
  when initial() then
    // 透传 Pod 自身信息到 VM 侧（VM 依赖这些信息做 NAT/端口映射）
    podSoltToVm.PodIpsCred := podSoltToPod.PodIpsCred;
    podSoltToVm.PodPort := podSoltToPod.PodPort;
    podSoltToVm.MapPort := podSoltToPod.MapPort;
    podSoltToVm.PodMetadataVersion := podSoltToPod.PodMetadataVersion;
    _podMetadataVersionCache := podSoltToPod.PodMetadataVersion;
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      podSoltToVm.PkgsToVm[_i] := EMPTY_PKG;
    end for;
    podSoltToVm.PkgCountToVm := 0;
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      podSoltToPod.PkgsToPod[_i] := EMPTY_PKG;
    end for;
    podSoltToPod.PkgCountToPod := 0;
  end when;

  when sample(0, TICK_TIME) then
    // ── 性能监测：记录本 tick 总耗时 ──

    // Pod 元数据仅在版本变化时透传。
    if pre(podSoltToPod.PodMetadataVersion) <> _podMetadataVersionCache then
      podSoltToVm.PodIpsCred := pre(podSoltToPod.PodIpsCred);
      podSoltToVm.PodPort := pre(podSoltToPod.PodPort);
      podSoltToVm.MapPort := pre(podSoltToPod.MapPort);
      podSoltToVm.PodMetadataVersion := pre(podSoltToPod.PodMetadataVersion);
      _podMetadataVersionCache := pre(podSoltToPod.PodMetadataVersion);
    end if;

    // A. Pod -> VM（批量）：必要时由 Sidecar 补全 IpTo/PortTo
    _vmEgressCount := 0;
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      if _i <= pre(podSoltToPod.PkgCountToVm) then
        _inPkg := pre(podSoltToPod.PkgsToVm[_i]);
        _fromPodName := pre(podSoltToPod.FromPodName[_i]);
        _toService := pre(podSoltToPod.ToServiceName[_i]);
        (_snapshotOk, _ipFrom, _ipTo, _portFrom, _portTo, _pkgId,
          _payloadSize, _timestamp, _requestId, _payloadId) :=
          Functions.PacketRecord.GetFields(_inPkg);
        assert(_snapshotOk, "Sidecar: invalid packet record");

      // 约定：下游转发的包必须将 IpTo/PortTo 同时置 0，由 Sidecar 按服务名补全
        if (_ipTo == 0) and (_portTo == 0) then
          (_decidedIpTo, _decidedPortTo) := Functions.SidecarDispatchPolicy.Decide(
          _fromPodName,
          _toService,
          _ipFrom,
          _portFrom,
          _pkgId,
          _payloadSize,
          _timestamp);

          _vmEgressCount := _vmEgressCount + 1;
          podSoltToVm.PkgsToVm[_vmEgressCount] := Functions.PacketRecord.RewriteFieldsInPlace(
            _inPkg,
            _ipFrom,
            _decidedIpTo,
            _portFrom,
            _decidedPortTo,
            _timestamp);
        else
          // 已有目的地址：直接透传
          _vmEgressCount := _vmEgressCount + 1;
          podSoltToVm.PkgsToVm[_vmEgressCount] := _inPkg;
        end if;
      else
        podSoltToVm.PkgsToVm[_i] := EMPTY_PKG;
      end if;
    end for;
    podSoltToVm.PkgCountToVm := _vmEgressCount;

    // B. VM -> Pod（批量）：直接透传
    _podEgressCount := 0;
    for _i in 1:hybrisim.MAX_PKGS_PER_TICK loop
      if _i <= pre(podSoltToVm.PkgCountToPod) then
        _podEgressCount := _podEgressCount + 1;
        podSoltToPod.PkgsToPod[_podEgressCount] := pre(podSoltToVm.PkgsToPod[_i]);
      else
        podSoltToPod.PkgsToPod[_i] := EMPTY_PKG;
      end if;
    end for;
    podSoltToPod.PkgCountToPod := _podEgressCount;

    // ── 性能监测：记录本 tick 总耗时 ──
  end when;

end Sidecar;
