package PodGroupLB "PodGroup负载均衡与状态上报"
  annotation(__MWORKS(version="2025b"));

  function UpdateState "上报PodGroup状态"
    input String GroupName;
    input Integer PodCount;
    input Real PodIpsCred;
  external "C" pod_group_update_state(GroupName, PodCount, PodIpsCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end UpdateState;

  function SelectPod "根据轮询策略选择Pod索引(1-based)"
    input String GroupName;
    output Integer PodIndex;
  external "C" PodIndex = pod_group_select_pod(GroupName) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end SelectPod;

  function SetSelectionPolicy "设置PodGroup的选择策略"
    input String GroupName;
    input String Policy;
  external "C" pod_group_set_selection_policy(GroupName, Policy) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end SetSelectionPolicy;

end PodGroupLB;