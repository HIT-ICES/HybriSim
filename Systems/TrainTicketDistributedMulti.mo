model TrainTicketDistributedMulti
  extends TrainTicketDistributed(ScenarioDir = "trainticket-distributed-multi");

  annotation(__MWORKS(version = "2025b"),
    experiment(DoublePrecision = false, StopTime = 10, Interval = 0.0001,
      Algorithm = Euler, InlineIntegrator = false, InlineStepSize = false,
      StartTime = 0, StoreEventValue = 0, Tolerance = 0.1,
      IntegratorStep = 0.0001, ZeroCrossing = false),
    Diagram(coordinateSystem(extent = {{-550, 0}, {1500, 1280}},
      grid = {2, 2})));
end TrainTicketDistributedMulti;
