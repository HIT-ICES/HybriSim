model SockShopMultiAllSim "Sock Shop selectively scaled fully simulated scenario"
  extends SockShop(ScenarioDir = "sock-shop-multi-all-sim");

  annotation(
    __MWORKS(version = "2025b"),
    experiment(
      DoublePrecision = false,
      StopTime = 60,
      Interval = 0.0001,
      Algorithm = Euler,
      InlineIntegrator = false,
      InlineStepSize = false,
      StartTime = 0,
      StoreEventValue = 0,
      Tolerance = 0.1,
      IntegratorStep = 0.0001,
      ZeroCrossing = false),
    Diagram(coordinateSystem(
      extent = {{-100, -100}, {100, 100}},
      grid = {2, 2})));
end SockShopMultiAllSim;
