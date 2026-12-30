package SidecarDispatchPolicy "Sidecar调度策略（决定 IpTo/PortTo）"
  annotation(__MWORKS(version="2025b"));

  function Register "注册 PodGroup 到 Sidecar 调度表"
    input String PodGroupName;
    input String ServiceName;
    input Real VmIp;
    input Integer MapPort;
  external "C" sidecar_register_pod(
      PodGroupName,
      ServiceName,
      VmIp,
      MapPort) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Register;

  function Decide "根据数据包信息决定目的地址"
    input String PodName;
    input String ServiceName;
    input Real IpFrom;
    input Integer PortFrom;
    input Integer PkgId;
    input Real PayloadSize;
    input Real Timestamp;
    output Real IpTo;
    output Integer PortTo;
  algorithm
    (IpTo, PortTo) := ExternalDecide(PodName, ServiceName, IpFrom, PortFrom, PkgId, PayloadSize, Timestamp);
  end Decide;

  function ExternalDecide "外部函数"
    input String PodName;
    input String ServiceName;
    input Real IpFrom;
    input Integer PortFrom;
    input Integer PkgId;
    input Real PayloadSize;
    input Real Timestamp;
    output Real IpTo;
    output Integer PortTo;
  external "C" sidecar_decide_destination(
      PodName,
      ServiceName,
      IpFrom,
      PortFrom,
      PkgId,
      PayloadSize,
      Timestamp,
      IpTo,
      PortTo) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end ExternalDecide;

end SidecarDispatchPolicy;