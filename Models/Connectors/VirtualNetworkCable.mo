connector VirtualNetworkCable "连接虚拟机和物理机的虚拟链路"
  annotation(__MWORKS(version="2025b"),Icon(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2}),graphics = {Ellipse(origin={0,0},
fillColor={226,245,255},
fillPattern=FillPattern.Solid,
extent={{-100,100},{100,-100}})}));

  Real Ip(min=0, start=0) "该虚拟接口对应的单个IP地址";

  Integer PkgCountToUpper(start=0) "虚拟机侧发送到物理机的包数量";
  Records.NetPackageRecord PkgsToUpper[hybrisim.MAX_PKGS_PER_TICK];

  Integer PkgCountToLower(start=0) "物理机返回给虚拟机的包数量";
  Records.NetPackageRecord PkgsToLower[hybrisim.MAX_PKGS_PER_TICK];

end VirtualNetworkCable;