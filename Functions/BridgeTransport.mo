package BridgeTransport "Kubernetes Bridge transport diagnostics"
  annotation(__MWORKS(version="2025b"));

  function GetDiagnostics
    output Integer State;
    output Real SessionId;
    output Integer ExecuteActive;
    output Real ExecuteSubmitted;
    output Real ExecuteCompleted;
    output Real InterceptReceived;
    output Real InterceptCompleted;
    output Real ProtocolFailures;
    output Integer CompletionPending;
    output Real ExecuteRttMsTotal;
    output Real ExecuteRttMsMax;
    output Real AgentQueueMsTotal;
    output Real AgentQueueMsMax;
    output Real AgentConnectMsTotal;
    output Real AgentConnectMsMax;
    output Real AgentTransferMsTotal;
    output Real AgentTransferMsMax;
    output Real InterceptTurnaroundMsTotal;
    output Real InterceptTurnaroundMsMax;
    output Real BytesSent;
    output Real BytesReceived;
    output Real FramesSent;
    output Real FramesReceived;
    output Real IocpWakeups;
    output Real SendQueueRejections;
  external "C" scenario_bridge_get_diagnostics(
      State, SessionId, ExecuteActive, ExecuteSubmitted, ExecuteCompleted,
      InterceptReceived, InterceptCompleted, ProtocolFailures,
      CompletionPending, ExecuteRttMsTotal, ExecuteRttMsMax,
      AgentQueueMsTotal, AgentQueueMsMax, AgentConnectMsTotal,
      AgentConnectMsMax, AgentTransferMsTotal, AgentTransferMsMax,
      InterceptTurnaroundMsTotal, InterceptTurnaroundMsMax, BytesSent,
      BytesReceived, FramesSent, FramesReceived, IocpWakeups,
      SendQueueRejections)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetDiagnostics;

end BridgeTransport;
