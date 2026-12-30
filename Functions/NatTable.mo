package NatTable "NAT端口映射表"
  annotation(__MWORKS(version="2025b"));

  function Create "创建NAT端口映射表"
    output Real Cred;
  external "C" Cred = nat_table_create() 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Create;

  function Destroy "销毁NAT端口映射表"
    input Real Cred;
  external "C" nat_table_destroy(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Destroy;

  function Allocate "为内部IP分配临时端口"
    input Real Cred;
    input Real InternalIp;
    output Integer EphemeralPort;
  external "C" EphemeralPort = nat_table_allocate(Cred, InternalIp) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Allocate;

  function Lookup "按临时端口查找内部IP"
    input Real Cred;
    input Integer EphemeralPort;
    output Real InternalIp;
  external "C" InternalIp = nat_table_lookup(Cred, EphemeralPort) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Lookup;

  function Release "释放临时端口映射"
    input Real Cred;
    input Integer EphemeralPort;
  external "C" nat_table_release(Cred, EphemeralPort) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Release;

  function Tick "按Modelica模型时间推进NAT映射过期"
    input Real Cred;
    input Real CurrentModelTime;
  external "C" nat_table_tick(Cred, CurrentModelTime)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Tick;

  function Size "获取映射表大小"
    input Real Cred;
    output Integer Count;
  external "C" Count = nat_table_size(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Size;

end NatTable;
