model TrainTicketMultiSemiSim
  extends TrainTicket(ScenarioDir = "trainticket-multi-semi-sim");
  final parameter Integer SemiSimRevision = 7
    "Six simulated services; forces translation cache invalidation";

  annotation(__MWORKS(version = "2025b"),
    experiment(DoublePrecision = false, StopTime = 10, Interval = 0.0001,
      Algorithm = Euler, InlineIntegrator = false, InlineStepSize = false,
      StartTime = 0, StoreEventValue = 0, Tolerance = 0.1,
      IntegratorStep = 0.0001, ZeroCrossing = false),
    Diagram(coordinateSystem(extent = {{-100, -100}, {100, 100}},
      grid = {2, 2})));
end TrainTicketMultiSemiSim;
