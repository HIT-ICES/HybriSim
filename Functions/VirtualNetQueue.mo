package VirtualNetQueue "用于虚拟链路的轻量级队列封装"
  annotation(__MWORKS(version="2025b"));

  function Init
    output Real Cred;
  external "C" Cred = vnetq_init() 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Init;

  function PushRaw
    input Real Cred;
    input Real PkgCred;
    output Boolean Result;
  external "C" Result = vnetq_push(Cred, PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end PushRaw;

  function Push
    input Real Cred;
    input Records.NetPackageRecord Pkg;
    output Boolean Result;
  algorithm
    Result := PushRaw(Cred, Pkg.PkgCred);
  end Push;

  function PopRaw
    input Real Cred;
    output Boolean Ok;
    output Real PkgCred;
  external "C" Ok = vnetq_pop(Cred, PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end PopRaw;

  function Pop
    input Real Cred;
    output Boolean Ok;
    output Records.NetPackageRecord Pkg;
  protected
    Real _pkgCred;
  algorithm
    (Ok, _pkgCred) := PopRaw(Cred);
    Pkg := Records.NetPackageRecord(PkgCred=_pkgCred);
  end Pop;



  function Size
    input Real Cred;
    output Integer Count;
  external "C" Count = vnetq_size(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Size;

  function DropCount
    input Real Cred;
    output Integer Drops;
  external "C" Drops = vnetq_drop_count(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end DropCount;

  function Capacity
    input Real Cred;
    output Integer Cap;
  external "C" Cap = vnetq_capacity(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Capacity;

  function Destroy
    input Real Cred;
  external "C" vnetq_destroy(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Destroy;

end VirtualNetQueue;