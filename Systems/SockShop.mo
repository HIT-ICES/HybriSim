model SockShop "Sock Shop real-microservice hybrid simulation"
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
    Diagram(coordinateSystem(extent = {{-360, -360}, {260, 400}}, grid = {2, 2})));

  parameter String ScenarioDir = "sock-shop" "资源子目录名";
  final parameter Integer _scenarioInit = Functions.ScenarioConfig.Set(ScenarioDir);

  Models.NetworkGateway userNetwork(
    Ip = {10, 114, 0, 0},
    MaskLevel = 16,
    LowerPortBandwidth = {1000000000, 1000000000},
    LowerPortPropagationDelay = {0, 0},
    LowerPortNum = 2)
    annotation(Placement(transformation(origin = {-280, 60}, extent = {{-26, -27}, {26, 27}})));

  Models.NetworkGateway clusterNetwork(
    Ip = {192, 168, 30, 0},
    MaskLevel = 24,
    LowerPortBandwidth = {1000000000},
    LowerPortPropagationDelay = {0},
    LowerPortNum = 1)
    annotation(Placement(transformation(origin = {-170, 60}, extent = {{-26, -27}, {26, 27}})));

  Models.PhysicalMachine node(
    UpperPortIp = {{192, 168, 30, 0}},
    UpperPortMaskLevel = {24},
    LowerPortNum = 1)
    annotation(Placement(transformation(origin = {-60, 60}, extent = {{-28, -27}, {28, 27}})));

  Models.VirtualMachine workloadVm(
    PodCount = 8,
    Ip = {192, 168, 30, 2},
    SubnetIp = {10, 30, 0, 0},
    SubnetMask = 24)
    annotation(Placement(transformation(origin = {40, 60}, extent = {{-27, -27}, {27, 27}})));

  Models.PodGroup frontEnd(
    PodGroupName = "FrontEnd",
    VmIp = {192, 168, 30, 2},
    IpRangeStart = {10, 30, 0, 2},
    IpRangeEnd = {10, 30, 0, 30},
    SourcePort = 8079)
    annotation(Placement(transformation(origin = {200, 340}, extent = {{-27, -27}, {27, 27}})));
  Models.Sidecar frontEndSidecar
    annotation(Placement(transformation(origin = {130, 340}, extent = {{-20, -20}, {20, 20}})));

  Models.PodGroup carts(
    PodGroupName = "Carts",
    VmIp = {192, 168, 30, 2},
    IpRangeStart = {10, 30, 0, 31},
    IpRangeEnd = {10, 30, 0, 60},
    SourcePort = 8080)
    annotation(Placement(transformation(origin = {200, 250}, extent = {{-27, -27}, {27, 27}})));
  Models.Sidecar cartsSidecar
    annotation(Placement(transformation(origin = {130, 250}, extent = {{-20, -20}, {20, 20}})));

  Models.PodGroup catalogue(
    PodGroupName = "Catalogue",
    VmIp = {192, 168, 30, 2},
    IpRangeStart = {10, 30, 0, 61},
    IpRangeEnd = {10, 30, 0, 90},
    SourcePort = 8080)
    annotation(Placement(transformation(origin = {200, 160}, extent = {{-27, -27}, {27, 27}})));
  Models.Sidecar catalogueSidecar
    annotation(Placement(transformation(origin = {130, 160}, extent = {{-20, -20}, {20, 20}})));

  Models.PodGroup orders(
    PodGroupName = "Orders",
    VmIp = {192, 168, 30, 2},
    IpRangeStart = {10, 30, 0, 91},
    IpRangeEnd = {10, 30, 0, 120},
    SourcePort = 8080)
    annotation(Placement(transformation(origin = {200, 70}, extent = {{-27, -27}, {27, 27}})));
  Models.Sidecar ordersSidecar
    annotation(Placement(transformation(origin = {130, 70}, extent = {{-20, -20}, {20, 20}})));

  Models.PodGroup payment(
    PodGroupName = "Payment",
    VmIp = {192, 168, 30, 2},
    IpRangeStart = {10, 30, 0, 121},
    IpRangeEnd = {10, 30, 0, 150},
    SourcePort = 8080)
    annotation(Placement(transformation(origin = {200, -20}, extent = {{-27, -27}, {27, 27}})));
  Models.Sidecar paymentSidecar
    annotation(Placement(transformation(origin = {130, -20}, extent = {{-20, -20}, {20, 20}})));

  Models.PodGroup shipping(
    PodGroupName = "Shipping",
    VmIp = {192, 168, 30, 2},
    IpRangeStart = {10, 30, 0, 151},
    IpRangeEnd = {10, 30, 0, 180},
    SourcePort = 8080)
    annotation(Placement(transformation(origin = {200, -110}, extent = {{-27, -27}, {27, 27}})));
  Models.Sidecar shippingSidecar
    annotation(Placement(transformation(origin = {130, -110}, extent = {{-20, -20}, {20, 20}})));

  Models.PodGroup queueMaster(
    PodGroupName = "QueueMaster",
    VmIp = {192, 168, 30, 2},
    IpRangeStart = {10, 30, 0, 181},
    IpRangeEnd = {10, 30, 0, 210},
    SourcePort = 8080)
    annotation(Placement(transformation(origin = {200, -200}, extent = {{-27, -27}, {27, 27}})));
  Models.Sidecar queueMasterSidecar
    annotation(Placement(transformation(origin = {130, -200}, extent = {{-20, -20}, {20, 20}})));

  Models.PodGroup userService(
    PodGroupName = "UserService",
    VmIp = {192, 168, 30, 2},
    IpRangeStart = {10, 30, 0, 211},
    IpRangeEnd = {10, 30, 0, 240},
    SourcePort = 8080)
    annotation(Placement(transformation(origin = {200, -290}, extent = {{-27, -27}, {27, 27}})));
  Models.Sidecar userServiceSidecar
    annotation(Placement(transformation(origin = {130, -290}, extent = {{-20, -20}, {20, 20}})));

  Models.User sockShopUser(UserName = "user-sock-shop")
    annotation(Placement(transformation(origin = {-280, 190}, extent = {{-27, -27}, {27, 27}})));
  Models.IngressGateway ingress(UserName = "user-sock-shop")
    annotation(Placement(transformation(origin = {-210, 150}, extent = {{-20, -20}, {20, 20}})));

equation
  connect(clusterNetwork.NetworkCableUpper, userNetwork.NetworkCableLower[1]);
  connect(clusterNetwork.NetworkCableLower[1], node.NetworkCableUpper[1]);
  connect(node.VirtualNetworkCableLower[1], workloadVm.virtualNetworkCable);

  connect(sockShopUser.networkCable, ingress.networkCableToUpper);
  connect(ingress.networkCableToLower, userNetwork.NetworkCableLower[2]);

  connect(workloadVm.podSolts[1], frontEndSidecar.podSoltToVm);
  connect(frontEndSidecar.podSoltToPod, frontEnd.podSolt);
  connect(workloadVm.podSolts[2], cartsSidecar.podSoltToVm);
  connect(cartsSidecar.podSoltToPod, carts.podSolt);
  connect(workloadVm.podSolts[3], catalogueSidecar.podSoltToVm);
  connect(catalogueSidecar.podSoltToPod, catalogue.podSolt);
  connect(workloadVm.podSolts[4], ordersSidecar.podSoltToVm);
  connect(ordersSidecar.podSoltToPod, orders.podSolt);
  connect(workloadVm.podSolts[5], paymentSidecar.podSoltToVm);
  connect(paymentSidecar.podSoltToPod, payment.podSolt);
  connect(workloadVm.podSolts[6], shippingSidecar.podSoltToVm);
  connect(shippingSidecar.podSoltToPod, shipping.podSolt);
  connect(workloadVm.podSolts[7], queueMasterSidecar.podSoltToVm);
  connect(queueMasterSidecar.podSoltToPod, queueMaster.podSolt);
  connect(workloadVm.podSolts[8], userServiceSidecar.podSoltToVm);
  connect(userServiceSidecar.podSoltToPod, userService.podSolt);

  when terminal() then
    Functions.Statistics.FlushAll();
    Functions.PacketData.FlushAll();
  end when;
end SockShop;
