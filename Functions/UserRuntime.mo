package UserRuntime "User runtime - proxies IP resolution, request pool, and packet construction"
  annotation(__MWORKS(version="2025b"));

  function Create "Create a UserRuntime instance"
    input String UserName;
    output Real Cred;
  external "C" Cred = user_runtime_create(UserName) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Create;

  function Destroy "Destroy UserRuntime instance"
    input Real Cred;
  external "C" user_runtime_destroy(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Destroy;

  function GetUserCount "Get number of sub-users"
    input Real Cred;
    output Integer Count;
  external "C" Count = user_runtime_get_user_count(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetUserCount;

  function GetIp "Get shared IP for all sub-users"
    input Real Cred;
    output Real Ip;
  external "C" Ip = user_runtime_get_ip(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetIp;

  function GetOutstandingBufferSize
    "Get simulated outstanding buffer size; returns 0 in real mode"
    input Real Cred;
    output Integer Size;
  external "C" Size = user_runtime_get_outstanding_buffer_size(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetOutstandingBufferSize;

  function TryEmitRaw "Try emit next packet"
    input Real Cred;
    input Real CurrentTime;
    output Boolean HasPacket;
    output Real PkgCred;
  external "C" HasPacket = user_runtime_try_emit(Cred, CurrentTime, PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end TryEmitRaw;

  function TryEmit "Try emit next packet"
    input Real Cred;
    input Real CurrentTime;
    output Boolean HasPacket;
    output Records.NetPackageRecord Pkg;
  protected
    Real _pkgCred;
  algorithm
    (HasPacket, _pkgCred) := TryEmitRaw(Cred, CurrentTime);
    Pkg := Records.NetPackageRecord(PkgCred=_pkgCred);
  end TryEmit;

  function TryEmitBatchRaw "Atomically emit a compact packet batch"
    input Real Cred;
    input Real CurrentTime;
    input Integer MaxCount;
    output Integer Count;
    output Real PkgCreds[MaxCount];
  external "C" Count = user_runtime_try_emit_batch(
        Cred, CurrentTime, PkgCreds, MaxCount)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end TryEmitBatchRaw;


  function HandleResponseRaw "Handle received response packet"
    input Real Cred;
    input Real PkgCred;
    input Real CurrentTime;
    output Boolean Matched;
    output Real ResponseDelay;
  external "C" Matched = user_runtime_handle_response(
        Cred, PkgCred, CurrentTime, ResponseDelay) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end HandleResponseRaw;

  function HandleResponse "Handle received response packet"
    input Real Cred;
    input Records.NetPackageRecord Pkg;
    input Real CurrentTime;
    output Boolean Matched;
    output Real ResponseDelay;
  algorithm
    (Matched, ResponseDelay) := HandleResponseRaw(Cred, Pkg.PkgCred, CurrentTime);
  end HandleResponse;

  function CheckTimeouts "Check for timed-out requests"
    input Real Cred;
    input Real CurrentTime;
    output Integer TimedOutCount;
  external "C" TimedOutCount = user_runtime_check_timeouts(Cred, CurrentTime) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end CheckTimeouts;

  function GetTotalPkgsSent "Get total emitted packages count"
    input Real Cred;
    output Integer Count;
  external "C" Count = user_runtime_get_total_pkgs_sent(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetTotalPkgsSent;

  function GetTotalBytesSent "Get total emitted payload bytes"
    input Real Cred;
    output Real Bytes;
  external "C" Bytes = user_runtime_get_total_bytes_sent(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetTotalBytesSent;

  function GetTotalResponsesReceived "Get total received responses count"
    input Real Cred;
    output Integer Count;
  external "C" Count = user_runtime_get_total_responses_received(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetTotalResponsesReceived;

  function GetTotalResponseBytes "Get total response payload bytes"
    input Real Cred;
    output Real Bytes;
  external "C" Bytes = user_runtime_get_total_response_bytes(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetTotalResponseBytes;

  function GetTotalResponseDelay "Get accumulated response delay"
    input Real Cred;
    output Real Delay;
  external "C" Delay = user_runtime_get_total_response_delay(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetTotalResponseDelay;

  function GetTotalTimeouts "Get total request timeouts count"
    input Real Cred;
    output Integer Count;
  external "C" Count = user_runtime_get_total_timeouts(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetTotalTimeouts;

  function GetOutstandingCount "Get current outstanding requests count"
    input Real Cred;
    output Integer Count;
  external "C" Count = user_runtime_get_outstanding_count(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetOutstandingCount;

  function GetOrphanResponses "Get orphan responses count"
    input Real Cred;
    output Integer Count;
  external "C" Count = user_runtime_get_orphan_responses(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetOrphanResponses;

  function GetListenerDiagnostics
    input Real Cred;
    output Integer ListenerConnectionCount;
    output Integer ListenerActiveResponses;
    output Integer ListenerMaxActiveResponses;
    output Integer ListenerPendingTimeouts;
    output Integer ListenerMaxPendingTimeouts;
    output Real ListenerTimeoutsScheduled;
    output Real ListenerTimeoutsCancelled;
    output Real ListenerTimeoutsFired;
    output Real ListenerResponseDispatchCount;
    output Real ListenerResponseDispatchWaitMsTotal;
    output Real ListenerResponseDispatchWaitMsMax;
  external "C" user_runtime_get_listener_diagnostics(
      Cred, ListenerConnectionCount, ListenerActiveResponses,
      ListenerMaxActiveResponses, ListenerPendingTimeouts,
      ListenerMaxPendingTimeouts, ListenerTimeoutsScheduled,
      ListenerTimeoutsCancelled, ListenerTimeoutsFired,
      ListenerResponseDispatchCount, ListenerResponseDispatchWaitMsTotal,
      ListenerResponseDispatchWaitMsMax)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetListenerDiagnostics;

end UserRuntime;
