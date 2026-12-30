package PodPolicy "Pod处理/映射策略"
  annotation(__MWORKS(version="2025b"));

  function LoadPodPolicy "按名字加载 Pod policy"
    input String PodName;
    output Records.DispatcherRuleRecord Rule;
    protected
      Integer _MapPort;
      String _ServiceName;
      String _SelectionPolicy;
      Integer _PodCount;
  algorithm
    (_MapPort, _ServiceName, _SelectionPolicy, _PodCount) :=
      ExternalLoadPodPolicy(PodName);

    Rule := Records.DispatcherRuleRecord(
      MapPort=_MapPort,
      ServiceName=_ServiceName,
      SelectionPolicy=_SelectionPolicy,
      PodCount=_PodCount);
  end LoadPodPolicy;

  function ExternalLoadPodPolicy "外部函数（获取 pod policy）"
    input String PodName;
    output Integer MapPort;
    output String ServiceName;
    output String SelectionPolicy;
    output Integer PodCount;
  external "C" pod_load_pod_policy(
      PodName,
      MapPort,
      ServiceName,
      SelectionPolicy,
      PodCount) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end ExternalLoadPodPolicy;

end PodPolicy;