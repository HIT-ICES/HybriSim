package VmRouteIndex
  annotation(__MWORKS(version="2025b"));

  function Create
    output Real Cred;
  external "C" Cred = vm_route_index_create()
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Create;

  function Rebuild
    input Real Cred;
    input Integer PodCount;
    input Real PodIpCreds[PodCount];
    input Integer MapPorts[PodCount];
    output Boolean Ok;
  external "C" Ok = vm_route_index_rebuild(
      Cred, PodCount, PodIpCreds, MapPorts)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Rebuild;

  function FindPodByIp
    input Real Cred;
    input Real PodIp;
    output Integer PodIndex;
  external "C" PodIndex = vm_route_index_find_pod_by_ip(Cred, PodIp)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end FindPodByIp;

  function FindPodByMapPort
    input Real Cred;
    input Integer MapPort;
    output Integer PodIndex;
  external "C" PodIndex = vm_route_index_find_pod_by_map_port(Cred, MapPort)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end FindPodByMapPort;

  function Destroy
    input Real Cred;
  external "C" vm_route_index_destroy(Cred)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Destroy;
end VmRouteIndex;
