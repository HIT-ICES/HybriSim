package NetQueue
  annotation(__MWORKS(version="2025b"));

  function Init
    input Real BandwidthBps;
    input Real PropDelay;
    output Real Cred;
  external "C" Cred = netq_init(BandwidthBps, PropDelay) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Init;

  function Tick
    input Real Cred;
    input Real CurrentTime;
  external "C" netq_tick(Cred, CurrentTime) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Tick;

  function PushRaw
    input Real Cred;
    input Real PkgCred;
    output Boolean Result;
  external "C" Result = netq_push(Cred, PkgCred) 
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
  external "C" Ok = netq_pop(Cred, PkgCred) 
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

  function PopReadyBatchAndTickRaw
    input Real Cred;
    input Real CurrentTime;
    input Integer MaxCount;
    output Integer Count;
    output Real PkgCreds[MaxCount];
  external "C" Count = netq_pop_ready_batch_and_tick(
      Cred, CurrentTime, PkgCreds, MaxCount)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end PopReadyBatchAndTickRaw;



  function Size
    input Real Cred;
    output Integer Count;
  external "C" Count = netq_size(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Size;

  function Capacity
    input Real Cred;
    output Integer Cap;
  external "C" Cap = netq_capacity(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Capacity;

  function DropCount
    input Real Cred;
    output Integer Drops;
  external "C" Drops = netq_drop_count(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end DropCount;

  function Destroy
    input Real Cred;
  external "C" netq_destroy(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Destroy;
end NetQueue;
