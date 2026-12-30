connector PodSolt "连接虚拟机与Pod"
  annotation(__MWORKS(version="2025b"),Icon(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2}),graphics = {Ellipse(origin={0,0},
fillColor={239,225,255},
fillPattern=FillPattern.Solid,
extent={{-100,100},{100,-100}})}));

  Real PodIpsCred(start=-1) "Pod所有实例的IP集合凭证";
  Integer PodPort(min=0, start=0) "Pod对内服务端口";
  Integer MapPort(min=0, start=0) "Pod映射到虚拟机的端口";
  Integer PodMetadataVersion(start=0) "Pod IP/端口元数据版本";

  Integer PkgCountToVm(start=0) "Pod向虚拟机发送的包数量";
  Records.NetPackageRecord PkgsToVm[hybrisim.MAX_PKGS_PER_TICK] "Pod向虚拟机发送的数据包数组";

  Integer PkgCountToPod(start=0) "虚拟机返回给Pod的包数量";
  Records.NetPackageRecord PkgsToPod[hybrisim.MAX_PKGS_PER_TICK] "虚拟机返回给Pod的数据包数组";

end PodSolt;