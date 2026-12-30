record DispatcherRuleRecord "分发器规则配置"
  annotation(__MWORKS(version="2025b"));

  Integer MapPort(min=0, start=0) "Pod 映射端口";
  String ServiceName(start="") "本 PodGroup 所属服务名";
  String SelectionPolicy(start="round_robin") "Pod选择策略（如 round_robin）";
  Integer PodCount(min=0, start=1) "初始Pod数量";
end DispatcherRuleRecord;