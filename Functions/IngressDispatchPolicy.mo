package IngressDispatchPolicy "Ingress入口调度策略（用户→首个微服务的负载均衡）"
  annotation(__MWORKS(version="2025b"));

  function GetTargetService "获取用户的目标服务名"
    input String UserName;
    output String TargetServiceName;
  external "C" TargetServiceName = ingress_get_target_service(UserName) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetTargetService;

  function GetTargetServiceForPacket "获取 per-packet 的目标服务名（先查 per-request 映射，再回退到 per-user 配置）"
    input String UserName;
    input Real RequestID;
    output String TargetServiceName;
  external "C" TargetServiceName = ingress_get_target_service_for_request(UserName, RequestID) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetTargetServiceForPacket;

  function Decide "根据目标服务名决定入口目的地址"
    input String TargetServiceName;
    input Real IpFrom;
    input Integer PortFrom;
    input Integer PkgId;
    input Real PayloadSize;
    input Real Timestamp;
    output Real IpTo;
    output Integer PortTo;
  algorithm
    (IpTo, PortTo) := ExternalDecide(
      TargetServiceName, IpFrom, PortFrom, PkgId, PayloadSize, Timestamp);
  end Decide;

  function ExternalDecide "外部C函数 - 入口调度决策"
    input String TargetServiceName;
    input Real IpFrom;
    input Integer PortFrom;
    input Integer PkgId;
    input Real PayloadSize;
    input Real Timestamp;
    output Real IpTo;
    output Integer PortTo;
  external "C" ingress_decide_destination(
      TargetServiceName,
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

end IngressDispatchPolicy;