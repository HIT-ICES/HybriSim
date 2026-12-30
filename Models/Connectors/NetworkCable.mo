connector NetworkCable "连接网关和网关/物理机"
  annotation(__MWORKS(version="2025b"),Icon(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2}),graphics = {Ellipse(origin={0,0},
fillColor={219,255,219},
fillPattern=FillPattern.Solid,
extent={{-100,100},{100,-100}})}));

  Real Bandwidth "链路带宽，单位：bps/s";
  Real PropagationDelay(start=0.0000001) "传播延迟，单位：s";

  // ========== 该Connector所拥有的IP集合凭证 ==========
  Real IpsOfConnectorCred(start=-1) "该连接器对应的本地IP集合凭证";
  Integer IpsVersion(start=0) "该连接器IP集合版本号；IP集合内容变化时递增";

  Boolean UpperConnected(start=false) "线缆是否已连接";
  Boolean LowerConnected(start=false) "线缆是否已连接";

  // ========== 下游发送 ==========
  Integer PkgCountToUpper(start=0) "下游发送的数据包数量";
  Records.NetPackageRecord PkgsToUpper[hybrisim.MAX_PKGS_PER_TICK] "下游发送的数据包数组";

  // ========== 上游返回 ==========
  Integer PkgCountToLower(start=0) "上游返回的数据包数量";
  Records.NetPackageRecord PkgsToLower[hybrisim.MAX_PKGS_PER_TICK] "上游返回的数据包数组";

end NetworkCable;