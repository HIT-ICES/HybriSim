package IpTool "进行IP相关操作的函数"
  annotation(__MWORKS(version="2025b"));

  function Ipv4ToReal
    input Integer Ips[4];
    output Real Ip;
  external "C" Ip = ipv4_to_float(Ips) 
  annotation (Library = "hybrisim_runtime",
    LibraryDirectory = "modelica://hybrisim/Library/bin");
  end Ipv4ToReal;

  function InSubnet
    input Real Ip;
    input Real SubnetIp;
    input Integer PrefixLength;
    output Boolean InSubnet;
  external "C" InSubnet = in_subnet(Ip, SubnetIp, PrefixLength) 
  annotation (Library = "hybrisim_runtime",
    LibraryDirectory = "modelica://hybrisim/Library/bin");
  end InSubnet;

  function FilterIpsInSubnetCred
    input Real SrcCred;
    input Real SubnetIp;
    input Integer PrefixLength;
    input Real OutCred;
    output Integer Count;
  external "C" Count = filter_real_array_cred_in_subnet(SrcCred, SubnetIp, PrefixLength, OutCred) 
  annotation (Library = "hybrisim_runtime",
    LibraryDirectory = "modelica://hybrisim/Library/bin");
  end FilterIpsInSubnetCred;

  function MergeIpsInSubnetCred
    input Real SrcCred;
    input Real SubnetIp;
    input Integer PrefixLength;
    input Real OutCred;
    output Integer Count;
  external "C" Count = merge_real_array_cred_in_subnet(SrcCred, SubnetIp, PrefixLength, OutCred) 
  annotation (Library = "hybrisim_runtime",
    LibraryDirectory = "modelica://hybrisim/Library/bin");
  end MergeIpsInSubnetCred;

  function IsIpInCredSet
    input Real Ip;
    input Real Cred;
    output Boolean present;
  external "C" present = is_ip_in_cred_set(Ip, Cred) 
  annotation (Library = "hybrisim_runtime",
    LibraryDirectory = "modelica://hybrisim/Library/bin");
  end IsIpInCredSet;

  function ValidateCredInSubnet "验证Cred中所有IP都在指定子网内"
    input Real Cred;
    input Real SubnetIp;
    input Integer PrefixLength;
    output Boolean Valid;
  external "C" Valid = validate_cred_in_subnet(Cred, SubnetIp, PrefixLength) 
  annotation (Library = "hybrisim_runtime",
    LibraryDirectory = "modelica://hybrisim/Library/bin");
  end ValidateCredInSubnet;

  function CredsHaveOverlap "检查两个Cred是否有重叠IP"
    input Real Cred1;
    input Real Cred2;
    output Boolean Overlap;
  external "C" Overlap = creds_have_overlap(Cred1, Cred2) 
  annotation (Library = "hybrisim_runtime",
    LibraryDirectory = "modelica://hybrisim/Library/bin");
  end CredsHaveOverlap;

end IpTool;