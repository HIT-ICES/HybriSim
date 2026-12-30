package HybridPodRuntime "实时混合Pod运行时封装"
  annotation(__MWORKS(version="2025b"));

  function Create
    input String PodName;
    output Real Cred;
  external "C" Cred = hybrid_pod_runtime_create(PodName) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Create;

  function UpdatePods
    input Real Cred;
    input Integer PodCount;
    input Real PodIpsCred;
  external "C" hybrid_pod_runtime_update_pods(Cred, PodCount, PodIpsCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end UpdatePods;

  function SubmitIncomingRaw
    input Real Cred;
    input Real PkgCred;
    input Real CurrentTime;
    output Boolean Ok;
    output Integer SubmitKind;
    output Integer AssignedPodIndex;
  external "C" Ok = hybrid_pod_runtime_submit_incoming(
        Cred, PkgCred, CurrentTime, SubmitKind, AssignedPodIndex)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end SubmitIncomingRaw;

  function SubmitIncoming
    input Real Cred;
    input Records.NetPackageRecord Pkg;
    input Real CurrentTime;
    output Boolean Ok;
    output Integer SubmitKind;
    output Integer AssignedPodIndex;
  algorithm
    (Ok, SubmitKind, AssignedPodIndex) := SubmitIncomingRaw(
      Cred, Pkg.PkgCred, CurrentTime);
  end SubmitIncoming;

  function BeginPopReadyBatch
    input Real Cred;
    input Integer MaxCount;
    input Real CurrentTime;
    output Integer Count;
  external "C" Count = hybrid_pod_runtime_begin_pop_ready_batch(
    Cred, MaxCount, CurrentTime)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end BeginPopReadyBatch;

  function TakeReadyBatchItemRaw
    input Real Cred;
    input Integer OneBasedIndex;
    input Real CurrentTime;
    output Boolean Ok;
    output Real PkgCred;
    output String ToServiceName;
  external "C" Ok = hybrid_pod_runtime_take_ready_batch_item(
      Cred, OneBasedIndex, CurrentTime, PkgCred, ToServiceName)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end TakeReadyBatchItemRaw;

  function TakeReadyBatchItem
    input Real Cred;
    input Integer OneBasedIndex;
    input Real CurrentTime;
    output Boolean Ok;
    output Records.NetPackageRecord Pkg;
    output String ToServiceName;
  protected
    Real _pkgCred;
  algorithm
    (Ok, _pkgCred, ToServiceName) :=
      TakeReadyBatchItemRaw(Cred, OneBasedIndex, CurrentTime);
    Pkg := Records.NetPackageRecord(PkgCred=_pkgCred);
  end TakeReadyBatchItem;

  function ReadyQueueSize
    input Real Cred;
    output Integer Count;
  external "C" Count = hybrid_pod_runtime_ready_queue_size(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end ReadyQueueSize;

  function ReadyQueueDropCount
    input Real Cred;
    output Integer Count;
  external "C" Count = hybrid_pod_runtime_ready_queue_drop_count(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end ReadyQueueDropCount;

  function InflightCount
    input Real Cred;
    output Integer Count;
  external "C" Count = hybrid_pod_runtime_inflight_count(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end InflightCount;

  function GetDiagnostics
    input Real Cred;
    input Real CurrentTime;
    output Integer Inflight;
    output Integer RunningTasks;
    output Integer PendingTasks;
    output Integer QueueSize;
    output Integer QueueDrops;
    output Integer ResourceRunningRequests;
    output Integer ResourceContendedRequests;
    output Real ResourceUsedCores;
    output Real ResourceCapacityCores;
    output Real ResourceUtilization;
    output Real ResourceAverageQueueWait;
    output Real ResourceMaxQueueWait;
    output Real ResourceCompletedDemand;
    output Integer BridgeExecuteActive;
    output Integer BridgeCompletionPending;
    output Integer BridgeInterceptPending;
    output Real BridgeExecuteSubmitted;
    output Real BridgeExecuteCompleted;
    output Real BridgeInterceptReceived;
    output Real BridgeProtocolFailures;
    output Real BridgeFramesSent;
    output Real BridgeFramesReceived;
    output Real BridgeIocpWakeups;
    output Real BridgeSendQueueRejections;
  external "C" hybrid_pod_runtime_get_diagnostics(
      Cred, CurrentTime, Inflight, RunningTasks, PendingTasks, QueueSize, QueueDrops,
      ResourceRunningRequests, ResourceContendedRequests,
      ResourceUsedCores, ResourceCapacityCores, ResourceUtilization,
      ResourceAverageQueueWait, ResourceMaxQueueWait,
      ResourceCompletedDemand, BridgeExecuteActive,
      BridgeCompletionPending, BridgeInterceptPending,
      BridgeExecuteSubmitted, BridgeExecuteCompleted,
      BridgeInterceptReceived, BridgeProtocolFailures,
      BridgeFramesSent, BridgeFramesReceived, BridgeIocpWakeups,
      BridgeSendQueueRejections)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetDiagnostics;

  function Destroy
    input Real Cred;
  external "C" hybrid_pod_runtime_destroy(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Destroy;

end HybridPodRuntime;
