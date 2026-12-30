package GlobalThreadPool "Shared runtime worker-pool diagnostics"
  annotation(__MWORKS(version="2025b"));

  function GetDiagnostics
    output Integer WorkerCount;
    output Integer ActiveTasks;
    output Integer RunningTasks;
    output Integer QueuedTasks;
    output Integer MaxQueuedTasks;
    output Real SubmittedTasks;
    output Real CompletedTasks;
    output Real AverageQueueWaitMs;
    output Real MaxQueueWaitMs;
  external "C" global_thread_pool_get_diagnostics(
      WorkerCount,
      ActiveTasks,
      RunningTasks,
      QueuedTasks,
      MaxQueuedTasks,
      SubmittedTasks,
      CompletedTasks,
      AverageQueueWaitMs,
      MaxQueueWaitMs)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetDiagnostics;

end GlobalThreadPool;
