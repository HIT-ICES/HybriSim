connector PodSidecarSolt "连接 Pod 与 Sidecar（携带目标服务名）"
  annotation(__MWORKS(version="2025b"),Icon(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2}),graphics = {Ellipse(origin={0,0},
fillColor={199,200,255},
fillPattern=FillPattern.Solid,
extent={{-100,100},{100,-100}})}));

  Real PodIpsCred(start=-1) "Pod所有实例的IP集合凭证";
  Integer PodPort(min=0, start=0) "Pod对内服务端口";
  Integer MapPort(min=0, start=0) "Pod映射到虚拟机的端口";
  Integer PodMetadataVersion(start=0) "Pod IP/端口元数据版本";

  Integer PkgCountToVm(start=0) "Pod向Sidecar发送的包数量";
  Records.NetPackageRecord PkgsToVm[hybrisim.MAX_PKGS_PER_TICK] "Pod向Sidecar发送的数据包数组";
  String FromPodName[hybrisim.MAX_PKGS_PER_TICK] "每个包的源Pod名称（用于Sidecar调度策略）";
  String ToServiceName[hybrisim.MAX_PKGS_PER_TICK] "每个包的目标服务名（空串表示响应包）";

  Integer PkgCountToPod(start=0) "Sidecar返回给Pod的包数量";
  Records.NetPackageRecord PkgsToPod[hybrisim.MAX_PKGS_PER_TICK] "Sidecar返回给Pod的数据包数组";

end PodSidecarSolt;