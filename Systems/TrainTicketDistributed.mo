model TrainTicketDistributed
  annotation(__MWORKS(version = "2025b", VisibleVariable = {
      "networkGateway.NetworkCableLower.PkgCountToLower",
      "networkGateway.NetworkCableLower.PkgCountToUpper",
      "networkGateway.NetworkCableUpper.PkgCountToLower",
      "networkGateway.NetworkCableUpper.PkgCountToUpper",
      "networkGatewayUp.NetworkCableLower.PkgCountToLower",
      "networkGatewayUp.NetworkCableLower.PkgCountToUpper",
      "networkGatewayUp.NetworkCableUpper.PkgCountToLower",
      "networkGatewayUp.NetworkCableUpper.PkgCountToUpper",
      "podAdminBasicInfo.PodCount",
      "podAdminBasicInfo.StatusResponseQueueDrops",
      "podAdminBasicInfo.StatusResponseQueueLength",
      "podAdminOrder.PodCount",
      "podAdminOrder.StatusResponseQueueDrops",
      "podAdminOrder.StatusResponseQueueLength",
      "podAdminRoute.PodCount",
      "podAdminRoute.StatusResponseQueueDrops",
      "podAdminRoute.StatusResponseQueueLength",
      "podAdminTravel.PodCount",
      "podAdminTravel.StatusResponseQueueLength",
      "podAdminUser.PodCount",
      "podAdminUser.StatusResponseQueueDrops",
      "podAdminUser.StatusResponseQueueLength",
      "podAssurance.PodCount",
      "podAssurance.StatusResponseQueueDrops",
      "podAssurance.StatusResponseQueueLength",
      "podAuth.PodCount",
      "podAuth.StatusResponseQueueDrops",
      "podAuth.StatusResponseQueueLength",
      "podAvatar.PodCount",
      "podAvatar.StatusResponseQueueDrops",
      "podAvatar.StatusResponseQueueLength",
      "podBasic.PodCount",
      "podBasic.StatusResponseQueueDrops",
      "podBasic.StatusResponseQueueLength",
      "podCancel.PodCount",
      "podCancel.StatusResponseQueueDrops",
      "podCancel.StatusResponseQueueLength",
      "podConfig.PodCount",
      "podConfig.StatusResponseQueueDrops",
      "podConfig.StatusResponseQueueLength",
      "podConsign.PodCount",
      "podConsign.StatusResponseQueueDrops",
      "podConsign.StatusResponseQueueLength",
      "podConsignPrice.PodCount",
      "podConsignPrice.StatusResponseQueueDrops",
      "podConsignPrice.StatusResponseQueueLength",
      "podContacservice.PodCount",
      "podContacservice.StatusResponseQueueDrops",
      "podContacservice.StatusResponseQueueLength",
      "podDelivery.PodCount",
      "podDelivery.StatusResponseQueueDrops",
      "podDelivery.StatusResponseQueueLength",
      "podExecute.PodCount",
      "podExecute.StatusResponseQueueDrops",
      "podExecute.StatusResponseQueueLength",
      "podFood.PodCount",
      "podFood.StatusResponseQueueDrops",
      "podFood.StatusResponseQueueLength",
      "podFoodDelivery.PodCount",
      "podFoodDelivery.StatusResponseQueueDrops",
      "podFoodDelivery.StatusResponseQueueLength",
      "podGateway.PodCount",
      "podGateway.StatusInflightCount",
      "podGateway.StatusPayloadFromDownstreamBytes",
      "podGateway.StatusPayloadFromVmBytes",
      "podGateway.StatusPayloadToDownstreamBytes",
      "podGateway.StatusPayloadToVmBytes",
      "podGateway.StatusResponseQueueDrops",
      "podGateway.StatusResponseQueueLength",
      "podGateway.StatusTotalDownstreamRequests",
      "podGateway.StatusTotalDownstreamResponses",
      "podGateway.StatusTotalIngressRequests",
      "podGateway.StatusTotalUpstreamResponses",
      "podGateway.podSolt.PkgCountToPod",
      "podGateway.podSolt.PkgCountToVm",
      "podInsidePayment.PodCount",
      "podInsidePayment.StatusResponseQueueDrops",
      "podInsidePayment.StatusResponseQueueLength",
      "podNews.PodCount",
      "podNews.StatusResponseQueueDrops",
      "podNews.StatusResponseQueueLength",
      "podNotification.PodCount",
      "podNotification.StatusResponseQueueDrops",
      "podNotification.StatusResponseQueueLength",
      "podOrder.PodCount",
      "podOrder.StatusResponseQueueDrops",
      "podOrder.StatusResponseQueueLength",
      "podOrderOther.PodCount",
      "podOrderOther.StatusResponseQueueDrops",
      "podOrderOther.StatusResponseQueueLength",
      "podPayment.PodCount",
      "podPayment.StatusResponseQueueDrops",
      "podPayment.StatusResponseQueueLength",
      "podPreserve.PodCount",
      "podPreserve.StatusResponseQueueDrops",
      "podPreserve.StatusResponseQueueLength",
      "podPreserveOther.PodCount",
      "podPreserveOther.StatusResponseQueueDrops",
      "podPreserveOther.StatusResponseQueueLength",
      "podPrice.PodCount",
      "podPrice.StatusResponseQueueDrops",
      "podPrice.StatusResponseQueueLength",
      "podRebook.PodCount",
      "podRebook.StatusResponseQueueDrops",
      "podRebook.StatusResponseQueueLength",
      "podRoute.PodCount",
      "podRoute.StatusResponseQueueDrops",
      "podRoute.StatusResponseQueueLength",
      "podRoutePlan.PodCount",
      "podRoutePlan.StatusResponseQueueDrops",
      "podRoutePlan.StatusResponseQueueLength",
      "podSeat.PodCount",
      "podSeat.StatusResponseQueueDrops",
      "podSeat.StatusResponseQueueLength",
      "podSecurity.PodCount",
      "podSecurity.StatusResponseQueueDrops",
      "podSecurity.StatusResponseQueueLength",
      "podStation.PodCount",
      "podStation.StatusResponseQueueDrops",
      "podStation.StatusResponseQueueLength",
      "podStationFood.PodCount",
      "podStationFood.StatusResponseQueueDrops",
      "podStationFood.StatusResponseQueueLength",
      "podTicketOffice.PodCount",
      "podTicketOffice.StatusResponseQueueDrops",
      "podTicketOffice.StatusResponseQueueLength",
      "podTrain.PodCount",
      "podTrain.StatusResponseQueueDrops",
      "podTrain.StatusResponseQueueLength",
      "podTrainFood.PodCount",
      "podTrainFood.StatusResponseQueueDrops",
      "podTrainFood.StatusResponseQueueLength",
      "podTravel.PodCount",
      "podTravel.StatusResponseQueueDrops",
      "podTravel.StatusResponseQueueLength",
      "podTravel2.PodCount",
      "podTravel2.StatusResponseQueueDrops",
      "podTravel2.StatusResponseQueueLength",
      "podTravelPlan.PodCount",
      "podTravelPlan.StatusResponseQueueDrops",
      "podTravelPlan.StatusResponseQueueLength",
      "podUiDashboard.PodCount",
      "podUiDashboard.StatusResponseQueueDrops",
      "podUiDashboard.StatusResponseQueueLength",
      "podUser.PodCount",
      "podUser.StatusResponseQueueDrops",
      "podUser.StatusResponseQueueLength",
      "podVerificationCode.PodCount",
      "podVerificationCode.StatusResponseQueueDrops",
      "podVerificationCode.StatusResponseQueueLength",
      "podVoucher.PodCount",
      "podVoucher.StatusResponseQueueDrops",
      "podVoucher.StatusResponseQueueLength",
      "podWaitOrder.PodCount",
      "podWaitOrder.StatusResponseQueueDrops",
      "podWaitOrder.StatusResponseQueueLength",
      "user.networkCable.PkgCountToLower",
      "user.networkCable.PkgCountToUpper",
      "virtualMachineEdge.StatusPodEgressBytes",
      "virtualMachineEdge.StatusPodEgressPkgs",
      "virtualMachineEdge.StatusPodIngressBytes",
      "virtualMachineEdge.StatusPodIngressPkgs",
      "virtualMachineEdge.StatusUpstreamEgressBytes",
      "virtualMachineEdge.StatusUpstreamEgressPkgs",
      "virtualMachineEdge.StatusUpstreamIngressBytes",
      "virtualMachineEdge.StatusUpstreamIngressPkgs",
      "virtualMachineEdge.podSolts.PkgCountToPod",
      "virtualMachineEdge.podSolts.PkgCountToVm",
      "virtualMachineJourney.StatusPodEgressBytes",
      "virtualMachineJourney.StatusPodEgressPkgs",
      "virtualMachineJourney.StatusPodIngressBytes",
      "virtualMachineJourney.StatusPodIngressPkgs",
      "virtualMachineJourney.StatusUpstreamEgressBytes",
      "virtualMachineJourney.StatusUpstreamEgressPkgs",
      "virtualMachineJourney.StatusUpstreamIngressBytes",
      "virtualMachineJourney.StatusUpstreamIngressPkgs",
      "virtualMachineJourney.podSolts.PkgCountToPod",
      "virtualMachineJourney.podSolts.PkgCountToVm",
      "virtualMachineOrder.StatusPodEgressBytes",
      "virtualMachineOrder.StatusPodEgressPkgs",
      "virtualMachineOrder.StatusPodIngressBytes",
      "virtualMachineOrder.StatusPodIngressPkgs",
      "virtualMachineOrder.StatusUpstreamEgressBytes",
      "virtualMachineOrder.StatusUpstreamEgressPkgs",
      "virtualMachineOrder.StatusUpstreamIngressBytes",
      "virtualMachineOrder.StatusUpstreamIngressPkgs",
      "virtualMachineOrder.podSolts.PkgCountToPod",
      "virtualMachineOrder.podSolts.PkgCountToVm",
      "virtualMachineSupport.StatusPodEgressBytes",
      "virtualMachineSupport.StatusPodEgressPkgs",
      "virtualMachineSupport.StatusPodIngressBytes",
      "virtualMachineSupport.StatusPodIngressPkgs",
      "virtualMachineSupport.StatusUpstreamEgressBytes",
      "virtualMachineSupport.StatusUpstreamEgressPkgs",
      "virtualMachineSupport.StatusUpstreamIngressBytes",
      "virtualMachineSupport.StatusUpstreamIngressPkgs",
      "virtualMachineSupport.podSolts.PkgCountToPod",
      "virtualMachineSupport.podSolts.PkgCountToVm",
      "physicalMachineA.StatusLocalForwardPackets",
      "physicalMachineA.StatusLocalForwardBytes",
      "physicalMachineA.StatusUpperDroppedNoRoute",
      "physicalMachineA.StatusCpuUsed",
      "physicalMachineA.StatusMemUsed",
      "physicalMachineB.StatusLocalForwardPackets",
      "physicalMachineB.StatusLocalForwardBytes",
      "physicalMachineB.StatusUpperDroppedNoRoute",
      "physicalMachineB.StatusCpuUsed",
      "physicalMachineB.StatusMemUsed"
    }),
    experiment(DoublePrecision = false, StopTime = 10, Interval = 0.0001,
      Algorithm = Euler, InlineIntegrator = false, InlineStepSize = false,
      StartTime = 0, StoreEventValue = 0, Tolerance = 0.1,
      IntegratorStep = 0.0001, ZeroCrossing = false),
    Diagram(coordinateSystem(extent = {{-550, 0}, {1500, 1280}}, grid = {2, 2}),
      graphics = {
        Rectangle(origin = {340, 580}, lineColor = {80, 120, 180},
          pattern = LinePattern.Dash, extent = {{-310, 605}, {310, -560}}, radius = 12),
        Text(origin = {340, 1240}, lineColor = {40, 80, 140},
          extent = {{-180, 20}, {180, -20}}, textString = "PHYSICAL NODE A"),
        Rectangle(origin = {1110, 580}, lineColor = {80, 150, 100},
          pattern = LinePattern.Dash, extent = {{-310, 605}, {310, -560}}, radius = 12),
        Text(origin = {1110, 1240}, lineColor = {40, 110, 60},
          extent = {{-180, 20}, {180, -20}}, textString = "PHYSICAL NODE B"),
        Rectangle(origin = {172, 520}, lineColor = {190, 205, 225},
          pattern = LinePattern.Dot, extent = {{-125, 490}, {125, -480}}, radius = 8),
        Rectangle(origin = {512, 520}, lineColor = {190, 205, 225},
          pattern = LinePattern.Dot, extent = {{-125, 490}, {125, -480}}, radius = 8),
        Rectangle(origin = {942, 520}, lineColor = {195, 220, 200},
          pattern = LinePattern.Dot, extent = {{-125, 490}, {125, -480}}, radius = 8),
        Rectangle(origin = {1282, 520}, lineColor = {195, 220, 200},
          pattern = LinePattern.Dot, extent = {{-125, 490}, {125, -480}}, radius = 8)}));
  parameter String ScenarioDir = "trainticket-distributed" "资源子目录名";
  final parameter Integer _scenarioInit = Functions.ScenarioConfig.Set(ScenarioDir); // 此处的 parameter 的目的是在仿真最初时调用函数，不可去掉

  // -- External and internal gateways --
  Models.NetworkGateway networkGatewayUp(
    Ip = {10, 14, 14, 0}, MaskLevel = 24,
    LowerPortBandwidth = {1000000000, 1000000000},
    LowerPortPropagationDelay = {0, 0}, LowerPortNum = 2)
    annotation(Placement(transformation(origin = {-200, 1130},
      extent = {{-26, -27}, {26, 27}})));

  Models.NetworkGateway networkGateway(
    Ip = {192, 168, 10, 0}, MaskLevel = 24,
    LowerPortBandwidth = {1000000000, 1000000000},
    LowerPortPropagationDelay = {0, 0}, LowerPortNum = 2)
    annotation(Placement(transformation(origin = {-70, 1130},
      extent = {{-26, -27}, {26, 27}})));

  // -- Physical node A: edge/control plane + journey/reference data --
  Models.PhysicalMachine physicalMachineA(
    UpperPortIp = {{192, 168, 10, 0}}, UpperPortMaskLevel = {24},
    LowerPortNum = 2)
    annotation(Placement(transformation(origin = {280, 1130},
      extent = {{-28, -27}, {28, 27}})));

  // -- Physical node B: order transaction + planning/support --
  Models.PhysicalMachine physicalMachineB(
    UpperPortIp = {{192, 168, 10, 0}}, UpperPortMaskLevel = {24},
    LowerPortNum = 2)
    annotation(Placement(transformation(origin = {1050, 1130},
      extent = {{-28, -27}, {28, 27}})));

  // -- Two VMs on physical node A --
  Models.VirtualMachine virtualMachineEdge(
    PodCount = 12, Ip = {192, 168, 10, 2}, SubnetIp = {10, 10, 31, 0})
    annotation(Placement(transformation(origin = {100, 960},
      extent = {{-27, -27}, {27, 27}})));
  Models.VirtualMachine virtualMachineJourney(
    PodCount = 11, Ip = {192, 168, 10, 3}, SubnetIp = {10, 10, 32, 0})
    annotation(Placement(transformation(origin = {440, 960},
      extent = {{-27, -27}, {27, 27}})));

  // -- Two VMs on physical node B --
  Models.VirtualMachine virtualMachineOrder(
    PodCount = 12, Ip = {192, 168, 10, 4}, SubnetIp = {10, 10, 33, 0})
    annotation(Placement(transformation(origin = {870, 960},
      extent = {{-27, -27}, {27, 27}})));
  Models.VirtualMachine virtualMachineSupport(
    PodCount = 11, Ip = {192, 168, 10, 5}, SubnetIp = {10, 10, 34, 0})
    annotation(Placement(transformation(origin = {1210, 960},
      extent = {{-27, -27}, {27, 27}})));

  // -- PodGroup 与 Sidecar（46个微服务，全部 real 模式） --
  // -- ts-admin-basic-info-service (port=18767, nodePort=30860) --
  Models.PodGroup podAdminBasicInfo (
    PodGroupName = "AdminBasicInfo_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 26},
    IpRangeEnd = {10, 10, 31, 29},
    SourcePort = 18767)
    annotation(Placement(transformation(origin = {245, 442},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAdminBasicInfo
    annotation(Placement(transformation(origin = {170, 442},
extent={{-20,-20},{20,20}})));

  // -- ts-admin-order-service (port=16112, nodePort=32233) --
  Models.PodGroup podAdminOrder (
    PodGroupName = "AdminOrder_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 30},
    IpRangeEnd = {10, 10, 31, 33},
    SourcePort = 16112)
    annotation(Placement(transformation(origin = {245, 374},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAdminOrder
    annotation(Placement(transformation(origin = {170, 374},
extent={{-20,-20},{20,20}})));

  // -- ts-admin-route-service (port=16113, nodePort=30935) --
  Models.PodGroup podAdminRoute (
    PodGroupName = "AdminRoute_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 34},
    IpRangeEnd = {10, 10, 31, 37},
    SourcePort = 16113)
    annotation(Placement(transformation(origin = {245, 306},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAdminRoute
    annotation(Placement(transformation(origin = {170, 306},
extent={{-20,-20},{20,20}})));

  // -- ts-admin-travel-service (port=16114, nodePort=30459) --
  Models.PodGroup podAdminTravel (
    PodGroupName = "AdminTravel_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 38},
    IpRangeEnd = {10, 10, 31, 41},
    SourcePort = 16114)
    annotation(Placement(transformation(origin = {245, 238},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAdminTravel
    annotation(Placement(transformation(origin = {170, 238},
extent={{-20,-20},{20,20}})));

  // -- ts-admin-user-service (port=16115, nodePort=30657) --
  Models.PodGroup podAdminUser (
    PodGroupName = "AdminUser_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 22},
    IpRangeEnd = {10, 10, 31, 25},
    SourcePort = 16115)
    annotation(Placement(transformation(origin = {245, 510},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAdminUser
    annotation(Placement(transformation(origin = {170, 510},
extent={{-20,-20},{20,20}})));

  // -- ts-assurance-service (port=18888, nodePort=32247) --
  Models.PodGroup podAssurance (
    PodGroupName = "Assurance_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 42},
    IpRangeEnd = {10, 10, 33, 45},
    SourcePort = 18888)
    annotation(Placement(transformation(origin = {1015, 170},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAssurance
    annotation(Placement(transformation(origin = {940, 170},
extent={{-20,-20},{20,20}})));

  // -- ts-auth-service (port=12340, nodePort=31203) --
  Models.PodGroup podAuth (
    PodGroupName = "Auth_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 14},
    IpRangeEnd = {10, 10, 31, 17},
    SourcePort = 12340)
    annotation(Placement(transformation(origin = {245, 646},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAuth
    annotation(Placement(transformation(origin = {170, 646},
extent={{-20,-20},{20,20}})));

  // -- ts-avatar-service (port=17001, nodePort=31241) --
  Models.PodGroup podAvatar (
    PodGroupName = "Avatar_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 34},
    IpRangeEnd = {10, 10, 32, 37},
    SourcePort = 17001)
    annotation(Placement(transformation(origin = {585, 306},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAvatar
    annotation(Placement(transformation(origin = {510, 306},
extent={{-20,-20},{20,20}})));

  // -- ts-basic-service (port=15680, nodePort=32466) --
  Models.PodGroup podBasic (
    PodGroupName = "Basic_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 6},
    IpRangeEnd = {10, 10, 32, 9},
    SourcePort = 15680)
    annotation(Placement(transformation(origin = {585, 782},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarBasic
    annotation(Placement(transformation(origin = {510, 782},
extent={{-20,-20},{20,20}})));

  // -- ts-cancel-service (port=18885, nodePort=31562) --
  Models.PodGroup podCancel (
    PodGroupName = "Cancel_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 26},
    IpRangeEnd = {10, 10, 33, 29},
    SourcePort = 18885)
    annotation(Placement(transformation(origin = {1015, 442},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarCancel
    annotation(Placement(transformation(origin = {940, 442},
extent={{-20,-20},{20,20}})));

  // -- ts-config-service (port=15679, nodePort=31025) --
  Models.PodGroup podConfig (
    PodGroupName = "Config_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 42},
    IpRangeEnd = {10, 10, 31, 45},
    SourcePort = 15679)
    annotation(Placement(transformation(origin = {245, 170},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarConfig
    annotation(Placement(transformation(origin = {170, 170},
extent={{-20,-20},{20,20}})));

  // -- ts-consign-price-service (port=16110, nodePort=32203) --
  Models.PodGroup podConsignPrice (
    PodGroupName = "ConsignPrice_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 34},
    IpRangeEnd = {10, 10, 34, 37},
    SourcePort = 16110)
    annotation(Placement(transformation(origin = {1355, 306},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarConsignPrice
    annotation(Placement(transformation(origin = {1280, 306},
extent={{-20,-20},{20,20}})));

  // -- ts-consign-service (port=16111, nodePort=30592) --
  Models.PodGroup podConsign (
    PodGroupName = "Consign_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 46},
    IpRangeEnd = {10, 10, 33, 49},
    SourcePort = 16111)
    annotation(Placement(transformation(origin = {1015, 102},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarConsign
    annotation(Placement(transformation(origin = {940, 102},
extent={{-20,-20},{20,20}})));

  // -- ts-contacts-service (port=12347, nodePort=31019) --
  Models.PodGroup podContacservice (
    PodGroupName = "Contacservice_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 38},
    IpRangeEnd = {10, 10, 34, 41},
    SourcePort = 12347)
    annotation(Placement(transformation(origin = {1355, 238},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarContacservice
    annotation(Placement(transformation(origin = {1280, 238},
extent={{-20,-20},{20,20}})));

  // -- ts-delivery-service (port=18808, nodePort=31104) --
  Models.PodGroup podDelivery (
    PodGroupName = "Delivery_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 30},
    IpRangeEnd = {10, 10, 34, 33},
    SourcePort = 18808)
    annotation(Placement(transformation(origin = {1355, 374},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarDelivery
    annotation(Placement(transformation(origin = {1280, 374},
extent={{-20,-20},{20,20}})));

  // -- ts-execute-service (port=12386, nodePort=30961) --
  Models.PodGroup podExecute (
    PodGroupName = "Execute_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 30},
    IpRangeEnd = {10, 10, 33, 33},
    SourcePort = 12386)
    annotation(Placement(transformation(origin = {1015, 374},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarExecute
    annotation(Placement(transformation(origin = {940, 374},
extent={{-20,-20},{20,20}})));

  // -- ts-food-service (port=18856, nodePort=30206) --
  Models.PodGroup podFood (
    PodGroupName = "Food_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 14},
    IpRangeEnd = {10, 10, 34, 17},
    SourcePort = 18856)
    annotation(Placement(transformation(origin = {1355, 646},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarFood
    annotation(Placement(transformation(origin = {1280, 646},
extent={{-20,-20},{20,20}})));

  // -- ts-gateway-service (port=18888, nodePort=30467) --
  Models.PodGroup podGateway (
    PodGroupName = "Gateway_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 2},
    IpRangeEnd = {10, 10, 31, 5},
    SourcePort = 18888)
    annotation(Placement(transformation(origin = {245, 850},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarGateway
    annotation(Placement(transformation(origin = {170, 850},
extent={{-20,-20},{20,20}})));

  // -- ts-inside-payment-service (port=18673, nodePort=31083) --
  Models.PodGroup podInsidePayment (
    PodGroupName = "InsidePayment_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 18},
    IpRangeEnd = {10, 10, 33, 21},
    SourcePort = 18673)
    annotation(Placement(transformation(origin = {1015, 578},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarInsidePayment
    annotation(Placement(transformation(origin = {940, 578},
extent={{-20,-20},{20,20}})));

  // -- ts-news-service (port=12862, nodePort=30660) --
  Models.PodGroup podNews (
    PodGroupName = "News_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 38},
    IpRangeEnd = {10, 10, 32, 41},
    SourcePort = 12862)
    annotation(Placement(transformation(origin = {585, 238},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarNews
    annotation(Placement(transformation(origin = {510, 238},
extent={{-20,-20},{20,20}})));

  // -- ts-notification-service (port=17853, nodePort=32212) --
  Models.PodGroup podNotification (
    PodGroupName = "Notification_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 42},
    IpRangeEnd = {10, 10, 34, 45},
    SourcePort = 17853)
    annotation(Placement(transformation(origin = {1355, 170},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarNotification
    annotation(Placement(transformation(origin = {1280, 170},
extent={{-20,-20},{20,20}})));

  // -- ts-order-other-service (port=12032, nodePort=31828) --
  Models.PodGroup podOrderOther (
    PodGroupName = "OrderOther_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 14},
    IpRangeEnd = {10, 10, 33, 17},
    SourcePort = 12032)
    annotation(Placement(transformation(origin = {1015, 646},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarOrderOther
    annotation(Placement(transformation(origin = {940, 646},
extent={{-20,-20},{20,20}})));

  // -- ts-order-service (port=12031, nodePort=31216) --
  Models.PodGroup podOrder (
    PodGroupName = "Order_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 10},
    IpRangeEnd = {10, 10, 33, 13},
    SourcePort = 12031)
    annotation(Placement(transformation(origin = {1015, 714},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarOrder
    annotation(Placement(transformation(origin = {940, 714},
extent={{-20,-20},{20,20}})));

  // -- ts-payment-service (port=19001, nodePort=32129) --
  Models.PodGroup podPayment (
    PodGroupName = "Payment_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 22},
    IpRangeEnd = {10, 10, 33, 25},
    SourcePort = 19001)
    annotation(Placement(transformation(origin = {1015, 510},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarPayment
    annotation(Placement(transformation(origin = {940, 510},
extent={{-20,-20},{20,20}})));

  // -- ts-preserve-other-service (port=14569, nodePort=32186) --
  Models.PodGroup podPreserveOther (
    PodGroupName = "PreserveOther_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 6},
    IpRangeEnd = {10, 10, 33, 9},
    SourcePort = 14569)
    annotation(Placement(transformation(origin = {1015, 782},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarPreserveOther
    annotation(Placement(transformation(origin = {940, 782},
extent={{-20,-20},{20,20}})));

  // -- ts-preserve-service (port=14568, nodePort=30123) --
  Models.PodGroup podPreserve (
    PodGroupName = "Preserve_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 2},
    IpRangeEnd = {10, 10, 33, 5},
    SourcePort = 14568)
    annotation(Placement(transformation(origin = {1015, 850},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarPreserve
    annotation(Placement(transformation(origin = {940, 850},
extent={{-20,-20},{20,20}})));

  // -- ts-price-service (port=16579, nodePort=30890) --
  Models.PodGroup podPrice (
    PodGroupName = "Price_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 22},
    IpRangeEnd = {10, 10, 32, 25},
    SourcePort = 16579)
    annotation(Placement(transformation(origin = {585, 510},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarPrice
    annotation(Placement(transformation(origin = {510, 510},
extent={{-20,-20},{20,20}})));

  // -- ts-rebook-service (port=18886, nodePort=30746) --
  Models.PodGroup podRebook (
    PodGroupName = "Rebook_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 34},
    IpRangeEnd = {10, 10, 33, 37},
    SourcePort = 18886)
    annotation(Placement(transformation(origin = {1015, 306},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarRebook
    annotation(Placement(transformation(origin = {940, 306},
extent={{-20,-20},{20,20}})));

  // -- ts-route-plan-service (port=14578, nodePort=32254) --
  Models.PodGroup podRoutePlan (
    PodGroupName = "RoutePlan_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 30},
    IpRangeEnd = {10, 10, 32, 33},
    SourcePort = 14578)
    annotation(Placement(transformation(origin = {585, 374},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarRoutePlan
    annotation(Placement(transformation(origin = {510, 374},
extent={{-20,-20},{20,20}})));

  // -- ts-route-service (port=11178, nodePort=31031) --
  Models.PodGroup podRoute (
    PodGroupName = "Route_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 10},
    IpRangeEnd = {10, 10, 32, 13},
    SourcePort = 11178)
    annotation(Placement(transformation(origin = {585, 714},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarRoute
    annotation(Placement(transformation(origin = {510, 714},
extent={{-20,-20},{20,20}})));

  // -- ts-seat-service (port=18898, nodePort=32496) --
  Models.PodGroup podSeat (
    PodGroupName = "Seat_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 10},
    IpRangeEnd = {10, 10, 34, 13},
    SourcePort = 18898)
    annotation(Placement(transformation(origin = {1355, 714},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarSeat
    annotation(Placement(transformation(origin = {1280, 714},
extent={{-20,-20},{20,20}})));

  // -- ts-security-service (port=11188, nodePort=30281) --
  Models.PodGroup podSecurity (
    PodGroupName = "Security_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 46},
    IpRangeEnd = {10, 10, 31, 49},
    SourcePort = 11188)
    annotation(Placement(transformation(origin = {245, 102},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarSecurity
    annotation(Placement(transformation(origin = {170, 102},
extent={{-20,-20},{20,20}})));

  // -- ts-station-food-service (port=18855, nodePort=30480) --
  Models.PodGroup podStationFood (
    PodGroupName = "StationFood_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 22},
    IpRangeEnd = {10, 10, 34, 25},
    SourcePort = 18855)
    annotation(Placement(transformation(origin = {1355, 510},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarStationFood
    annotation(Placement(transformation(origin = {1280, 510},
extent={{-20,-20},{20,20}})));

  // -- ts-station-service (port=12345, nodePort=31446) --
  Models.PodGroup podStation (
    PodGroupName = "Station_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 14},
    IpRangeEnd = {10, 10, 32, 17},
    SourcePort = 12345)
    annotation(Placement(transformation(origin = {585, 646},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarStation
    annotation(Placement(transformation(origin = {510, 646},
extent={{-20,-20},{20,20}})));

  // -- ts-ticket-office-service (port=16108, nodePort=30190) --
  Models.PodGroup podTicketOffice (
    PodGroupName = "TicketOffice_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 26},
    IpRangeEnd = {10, 10, 32, 29},
    SourcePort = 16108)
    annotation(Placement(transformation(origin = {585, 442},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTicketOffice
    annotation(Placement(transformation(origin = {510, 442},
extent={{-20,-20},{20,20}})));

  // -- ts-train-food-service (port=19999, nodePort=30458) --
  Models.PodGroup podTrainFood (
    PodGroupName = "TrainFood_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 18},
    IpRangeEnd = {10, 10, 34, 21},
    SourcePort = 19999)
    annotation(Placement(transformation(origin = {1355, 578},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTrainFood
    annotation(Placement(transformation(origin = {1280, 578},
extent={{-20,-20},{20,20}})));

  // -- ts-train-service (port=14567, nodePort=32264) --
  Models.PodGroup podTrain (
    PodGroupName = "Train_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 18},
    IpRangeEnd = {10, 10, 32, 21},
    SourcePort = 14567)
    annotation(Placement(transformation(origin = {585, 578},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTrain
    annotation(Placement(transformation(origin = {510, 578},
extent={{-20,-20},{20,20}})));

  // -- ts-travel-plan-service (port=14322, nodePort=31186) --
  Models.PodGroup podTravelPlan (
    PodGroupName = "TravelPlan_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 6},
    IpRangeEnd = {10, 10, 34, 9},
    SourcePort = 14322)
    annotation(Placement(transformation(origin = {1355, 782},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTravelPlan
    annotation(Placement(transformation(origin = {1280, 782},
extent={{-20,-20},{20,20}})));

  // -- ts-travel-service (port=12346, nodePort=32132) --
  Models.PodGroup podTravel (
    PodGroupName = "Travel_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 2},
    IpRangeEnd = {10, 10, 32, 5},
    SourcePort = 12346)
    annotation(Placement(transformation(origin = {585, 850},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTravel
    annotation(Placement(transformation(origin = {510, 850},
extent={{-20,-20},{20,20}})));

  // -- ts-travel2-service (port=16346, nodePort=32391) --
  Models.PodGroup podTravel2 (
    PodGroupName = "Travel2_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 2},
    IpRangeEnd = {10, 10, 34, 5},
    SourcePort = 16346)
    annotation(Placement(transformation(origin = {1355, 850},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTravel2
    annotation(Placement(transformation(origin = {1280, 850},
extent={{-20,-20},{20,20}})));

  // -- ts-ui-dashboard (port=8080, nodePort=32677) --
  Models.PodGroup podUiDashboard (
    PodGroupName = "UiDashboard_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 6},
    IpRangeEnd = {10, 10, 31, 9},
    SourcePort = 8080)
    annotation(Placement(transformation(origin = {245, 782},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarUiDashboard
    annotation(Placement(transformation(origin = {170, 782},
extent={{-20,-20},{20,20}})));

  // -- ts-user-service (port=12342, nodePort=30306) --
  Models.PodGroup podUser (
    PodGroupName = "User_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 10},
    IpRangeEnd = {10, 10, 31, 13},
    SourcePort = 12342)
    annotation(Placement(transformation(origin = {245, 714},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarUser
    annotation(Placement(transformation(origin = {170, 714},
extent={{-20,-20},{20,20}})));

  // -- ts-verification-code-service (port=15678, nodePort=31664) --
  Models.PodGroup podVerificationCode (
    PodGroupName = "VerificationCode_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 31, 18},
    IpRangeEnd = {10, 10, 31, 21},
    SourcePort = 15678)
    annotation(Placement(transformation(origin = {245, 578},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarVerificationCode
    annotation(Placement(transformation(origin = {170, 578},
extent={{-20,-20},{20,20}})));

  // -- ts-voucher-service (port=16101, nodePort=32251) --
  Models.PodGroup podVoucher (
    PodGroupName = "Voucher_real",
    VmIp = {192, 168, 10, 3},
    IpRangeStart = {10, 10, 32, 42},
    IpRangeEnd = {10, 10, 32, 45},
    SourcePort = 16101)
    annotation(Placement(transformation(origin = {585, 170},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarVoucher
    annotation(Placement(transformation(origin = {510, 170},
extent={{-20,-20},{20,20}})));

  // -- ts-food-delivery-service (port=18957, nodePort=31091) --
  Models.PodGroup podFoodDelivery (
    PodGroupName = "FoodDelivery_real",
    VmIp = {192, 168, 10, 5},
    IpRangeStart = {10, 10, 34, 26},
    IpRangeEnd = {10, 10, 34, 29},
    SourcePort = 18957)
    annotation(Placement(transformation(origin = {1355, 442},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarFoodDelivery
    annotation(Placement(transformation(origin = {1280, 442},
extent={{-20,-20},{20,20}})));

  // -- ts-wait-order-service (port=17525, nodePort=31092) --
  Models.PodGroup podWaitOrder (
    PodGroupName = "WaitOrder_real",
    VmIp = {192, 168, 10, 4},
    IpRangeStart = {10, 10, 33, 38},
    IpRangeEnd = {10, 10, 33, 41},
    SourcePort = 17525)
    annotation(Placement(transformation(origin = {1015, 238},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarWaitOrder
    annotation(Placement(transformation(origin = {940, 238},
extent={{-20,-20},{20,20}})));

  // -- 用户（通过 ts-gateway-service 接入） --
  Models.User user (UserName="user-trainticket")
    annotation (Placement(transformation(origin = {-450, 1200},
extent={{-27,-27},{27,27}})));

  // -- 入口网关（用户 → ts-gateway-service 负载均衡） --
  Models.IngressGateway ingressGateway (UserName="user-trainticket")
    annotation(Placement(transformation(origin = {-330, 1130},
extent={{-20,-20},{20,20}})));

equation
  // -- User access path --
  connect(networkGateway.NetworkCableUpper, networkGatewayUp.NetworkCableLower[1])
    annotation(Line(points = {{-96, 1130}, {-174, 1130}}, color = {0, 0, 0}));
  connect(networkGatewayUp.NetworkCableLower[2], ingressGateway.networkCableToLower)
    annotation(Line(points = {{-174, 1130}, {-310, 1130}}, color = {0, 0, 0}));
  connect(ingressGateway.networkCableToUpper, user.networkCable)
    annotation(Line(points = {{-350, 1130}, {-390, 1130}, {-390, 1200}, {-477, 1200}},
      color = {0, 0, 0}));

  // -- Internal gateway to the two physical nodes --
  connect(networkGateway.NetworkCableLower[1], physicalMachineA.NetworkCableUpper[1])
    annotation(Line(points = {{-44, 1130}, {252, 1130}}, color = {0, 0, 0}));
  connect(networkGateway.NetworkCableLower[2], physicalMachineB.NetworkCableUpper[1])
    annotation(Line(points = {{-44, 1130}, {0, 1130}, {0, 1200}, {1000, 1200},
      {1000, 1130}, {1022, 1130}}, color = {0, 0, 0}));

  // -- Physical node A to edge and journey VMs --
  connect(physicalMachineA.VirtualNetworkCableLower[1], virtualMachineEdge.virtualNetworkCable)
    annotation(Line(points = {{308, 1130}, {330, 1130}, {330, 1035}, {73, 1035}, {73, 960}},
      color = {0, 0, 0}));
  connect(physicalMachineA.VirtualNetworkCableLower[2], virtualMachineJourney.virtualNetworkCable)
    annotation(Line(points = {{308, 1130}, {360, 1130}, {360, 1035}, {413, 1035}, {413, 960}},
      color = {0, 0, 0}));

  // -- Physical node B to order and support VMs --
  connect(physicalMachineB.VirtualNetworkCableLower[1], virtualMachineOrder.virtualNetworkCable)
    annotation(Line(points = {{1078, 1130}, {1100, 1130}, {1100, 1035}, {843, 1035}, {843, 960}},
      color = {0, 0, 0}));
  connect(physicalMachineB.VirtualNetworkCableLower[2], virtualMachineSupport.virtualNetworkCable)
    annotation(Line(points = {{1078, 1130}, {1130, 1130}, {1130, 1035}, {1183, 1035}, {1183, 960}},
      color = {0, 0, 0}));

  // -- VM → Sidecars → PodGroups --
  // ts-admin-basic-info-service
  connect(virtualMachineEdge.podSolts[7], sidecarAdminBasicInfo.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 442}, {150, 442}}, color = {0, 0, 0}));
  connect(sidecarAdminBasicInfo.podSoltToPod, podAdminBasicInfo.podSolt)
    annotation(Line(points = {{190, 442}, {218, 442}}, color = {0, 0, 0}));

  // ts-admin-order-service
  connect(virtualMachineEdge.podSolts[8], sidecarAdminOrder.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 374}, {150, 374}}, color = {0, 0, 0}));
  connect(sidecarAdminOrder.podSoltToPod, podAdminOrder.podSolt)
    annotation(Line(points = {{190, 374}, {218, 374}}, color = {0, 0, 0}));

  // ts-admin-route-service
  connect(virtualMachineEdge.podSolts[9], sidecarAdminRoute.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 306}, {150, 306}}, color = {0, 0, 0}));
  connect(sidecarAdminRoute.podSoltToPod, podAdminRoute.podSolt)
    annotation(Line(points = {{190, 306}, {218, 306}}, color = {0, 0, 0}));

  // ts-admin-travel-service
  connect(virtualMachineEdge.podSolts[10], sidecarAdminTravel.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 238}, {150, 238}}, color = {0, 0, 0}));
  connect(sidecarAdminTravel.podSoltToPod, podAdminTravel.podSolt)
    annotation(Line(points = {{190, 238}, {218, 238}}, color = {0, 0, 0}));

  // ts-admin-user-service
  connect(virtualMachineEdge.podSolts[6], sidecarAdminUser.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 510}, {150, 510}}, color = {0, 0, 0}));
  connect(sidecarAdminUser.podSoltToPod, podAdminUser.podSolt)
    annotation(Line(points = {{190, 510}, {218, 510}}, color = {0, 0, 0}));

  // ts-assurance-service
  connect(virtualMachineOrder.podSolts[11], sidecarAssurance.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 170}, {920, 170}}, color = {0, 0, 0}));
  connect(sidecarAssurance.podSoltToPod, podAssurance.podSolt)
    annotation(Line(points = {{960, 170}, {988, 170}}, color = {0, 0, 0}));

  // ts-auth-service
  connect(virtualMachineEdge.podSolts[4], sidecarAuth.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 646}, {150, 646}}, color = {0, 0, 0}));
  connect(sidecarAuth.podSoltToPod, podAuth.podSolt)
    annotation(Line(points = {{190, 646}, {218, 646}}, color = {0, 0, 0}));

  // ts-avatar-service
  connect(virtualMachineJourney.podSolts[9], sidecarAvatar.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 306}, {490, 306}}, color = {0, 0, 0}));
  connect(sidecarAvatar.podSoltToPod, podAvatar.podSolt)
    annotation(Line(points = {{530, 306}, {558, 306}}, color = {0, 0, 0}));

  // ts-basic-service
  connect(virtualMachineJourney.podSolts[2], sidecarBasic.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 782}, {490, 782}}, color = {0, 0, 0}));
  connect(sidecarBasic.podSoltToPod, podBasic.podSolt)
    annotation(Line(points = {{530, 782}, {558, 782}}, color = {0, 0, 0}));

  // ts-cancel-service
  connect(virtualMachineOrder.podSolts[7], sidecarCancel.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 442}, {920, 442}}, color = {0, 0, 0}));
  connect(sidecarCancel.podSoltToPod, podCancel.podSolt)
    annotation(Line(points = {{960, 442}, {988, 442}}, color = {0, 0, 0}));

  // ts-config-service
  connect(virtualMachineEdge.podSolts[11], sidecarConfig.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 170}, {150, 170}}, color = {0, 0, 0}));
  connect(sidecarConfig.podSoltToPod, podConfig.podSolt)
    annotation(Line(points = {{190, 170}, {218, 170}}, color = {0, 0, 0}));

  // ts-consign-price-service
  connect(virtualMachineSupport.podSolts[9], sidecarConsignPrice.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 306}, {1260, 306}}, color = {0, 0, 0}));
  connect(sidecarConsignPrice.podSoltToPod, podConsignPrice.podSolt)
    annotation(Line(points = {{1300, 306}, {1328, 306}}, color = {0, 0, 0}));

  // ts-consign-service
  connect(virtualMachineOrder.podSolts[12], sidecarConsign.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 102}, {920, 102}}, color = {0, 0, 0}));
  connect(sidecarConsign.podSoltToPod, podConsign.podSolt)
    annotation(Line(points = {{960, 102}, {988, 102}}, color = {0, 0, 0}));

  // ts-contacts-service
  connect(virtualMachineSupport.podSolts[10], sidecarContacservice.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 238}, {1260, 238}}, color = {0, 0, 0}));
  connect(sidecarContacservice.podSoltToPod, podContacservice.podSolt)
    annotation(Line(points = {{1300, 238}, {1328, 238}}, color = {0, 0, 0}));

  // ts-delivery-service
  connect(virtualMachineSupport.podSolts[8], sidecarDelivery.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 374}, {1260, 374}}, color = {0, 0, 0}));
  connect(sidecarDelivery.podSoltToPod, podDelivery.podSolt)
    annotation(Line(points = {{1300, 374}, {1328, 374}}, color = {0, 0, 0}));

  // ts-execute-service
  connect(virtualMachineOrder.podSolts[8], sidecarExecute.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 374}, {920, 374}}, color = {0, 0, 0}));
  connect(sidecarExecute.podSoltToPod, podExecute.podSolt)
    annotation(Line(points = {{960, 374}, {988, 374}}, color = {0, 0, 0}));

  // ts-food-service
  connect(virtualMachineSupport.podSolts[4], sidecarFood.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 646}, {1260, 646}}, color = {0, 0, 0}));
  connect(sidecarFood.podSoltToPod, podFood.podSolt)
    annotation(Line(points = {{1300, 646}, {1328, 646}}, color = {0, 0, 0}));

  // ts-gateway-service
  connect(virtualMachineEdge.podSolts[1], sidecarGateway.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 850}, {150, 850}}, color = {0, 0, 0}));
  connect(sidecarGateway.podSoltToPod, podGateway.podSolt)
    annotation(Line(points = {{190, 850}, {218, 850}}, color = {0, 0, 0}));

  // ts-inside-payment-service
  connect(virtualMachineOrder.podSolts[5], sidecarInsidePayment.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 578}, {920, 578}}, color = {0, 0, 0}));
  connect(sidecarInsidePayment.podSoltToPod, podInsidePayment.podSolt)
    annotation(Line(points = {{960, 578}, {988, 578}}, color = {0, 0, 0}));

  // ts-news-service
  connect(virtualMachineJourney.podSolts[10], sidecarNews.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 238}, {490, 238}}, color = {0, 0, 0}));
  connect(sidecarNews.podSoltToPod, podNews.podSolt)
    annotation(Line(points = {{530, 238}, {558, 238}}, color = {0, 0, 0}));

  // ts-notification-service
  connect(virtualMachineSupport.podSolts[11], sidecarNotification.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 170}, {1260, 170}}, color = {0, 0, 0}));
  connect(sidecarNotification.podSoltToPod, podNotification.podSolt)
    annotation(Line(points = {{1300, 170}, {1328, 170}}, color = {0, 0, 0}));

  // ts-order-other-service
  connect(virtualMachineOrder.podSolts[4], sidecarOrderOther.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 646}, {920, 646}}, color = {0, 0, 0}));
  connect(sidecarOrderOther.podSoltToPod, podOrderOther.podSolt)
    annotation(Line(points = {{960, 646}, {988, 646}}, color = {0, 0, 0}));

  // ts-order-service
  connect(virtualMachineOrder.podSolts[3], sidecarOrder.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 714}, {920, 714}}, color = {0, 0, 0}));
  connect(sidecarOrder.podSoltToPod, podOrder.podSolt)
    annotation(Line(points = {{960, 714}, {988, 714}}, color = {0, 0, 0}));

  // ts-payment-service
  connect(virtualMachineOrder.podSolts[6], sidecarPayment.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 510}, {920, 510}}, color = {0, 0, 0}));
  connect(sidecarPayment.podSoltToPod, podPayment.podSolt)
    annotation(Line(points = {{960, 510}, {988, 510}}, color = {0, 0, 0}));

  // ts-preserve-other-service
  connect(virtualMachineOrder.podSolts[2], sidecarPreserveOther.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 782}, {920, 782}}, color = {0, 0, 0}));
  connect(sidecarPreserveOther.podSoltToPod, podPreserveOther.podSolt)
    annotation(Line(points = {{960, 782}, {988, 782}}, color = {0, 0, 0}));

  // ts-preserve-service
  connect(virtualMachineOrder.podSolts[1], sidecarPreserve.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 850}, {920, 850}}, color = {0, 0, 0}));
  connect(sidecarPreserve.podSoltToPod, podPreserve.podSolt)
    annotation(Line(points = {{960, 850}, {988, 850}}, color = {0, 0, 0}));

  // ts-price-service
  connect(virtualMachineJourney.podSolts[6], sidecarPrice.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 510}, {490, 510}}, color = {0, 0, 0}));
  connect(sidecarPrice.podSoltToPod, podPrice.podSolt)
    annotation(Line(points = {{530, 510}, {558, 510}}, color = {0, 0, 0}));

  // ts-rebook-service
  connect(virtualMachineOrder.podSolts[9], sidecarRebook.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 306}, {920, 306}}, color = {0, 0, 0}));
  connect(sidecarRebook.podSoltToPod, podRebook.podSolt)
    annotation(Line(points = {{960, 306}, {988, 306}}, color = {0, 0, 0}));

  // ts-route-plan-service
  connect(virtualMachineJourney.podSolts[8], sidecarRoutePlan.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 374}, {490, 374}}, color = {0, 0, 0}));
  connect(sidecarRoutePlan.podSoltToPod, podRoutePlan.podSolt)
    annotation(Line(points = {{530, 374}, {558, 374}}, color = {0, 0, 0}));

  // ts-route-service
  connect(virtualMachineJourney.podSolts[3], sidecarRoute.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 714}, {490, 714}}, color = {0, 0, 0}));
  connect(sidecarRoute.podSoltToPod, podRoute.podSolt)
    annotation(Line(points = {{530, 714}, {558, 714}}, color = {0, 0, 0}));

  // ts-seat-service
  connect(virtualMachineSupport.podSolts[3], sidecarSeat.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 714}, {1260, 714}}, color = {0, 0, 0}));
  connect(sidecarSeat.podSoltToPod, podSeat.podSolt)
    annotation(Line(points = {{1300, 714}, {1328, 714}}, color = {0, 0, 0}));

  // ts-security-service
  connect(virtualMachineEdge.podSolts[12], sidecarSecurity.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 102}, {150, 102}}, color = {0, 0, 0}));
  connect(sidecarSecurity.podSoltToPod, podSecurity.podSolt)
    annotation(Line(points = {{190, 102}, {218, 102}}, color = {0, 0, 0}));

  // ts-station-food-service
  connect(virtualMachineSupport.podSolts[6], sidecarStationFood.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 510}, {1260, 510}}, color = {0, 0, 0}));
  connect(sidecarStationFood.podSoltToPod, podStationFood.podSolt)
    annotation(Line(points = {{1300, 510}, {1328, 510}}, color = {0, 0, 0}));

  // ts-station-service
  connect(virtualMachineJourney.podSolts[4], sidecarStation.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 646}, {490, 646}}, color = {0, 0, 0}));
  connect(sidecarStation.podSoltToPod, podStation.podSolt)
    annotation(Line(points = {{530, 646}, {558, 646}}, color = {0, 0, 0}));

  // ts-ticket-office-service
  connect(virtualMachineJourney.podSolts[7], sidecarTicketOffice.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 442}, {490, 442}}, color = {0, 0, 0}));
  connect(sidecarTicketOffice.podSoltToPod, podTicketOffice.podSolt)
    annotation(Line(points = {{530, 442}, {558, 442}}, color = {0, 0, 0}));

  // ts-train-food-service
  connect(virtualMachineSupport.podSolts[5], sidecarTrainFood.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 578}, {1260, 578}}, color = {0, 0, 0}));
  connect(sidecarTrainFood.podSoltToPod, podTrainFood.podSolt)
    annotation(Line(points = {{1300, 578}, {1328, 578}}, color = {0, 0, 0}));

  // ts-train-service
  connect(virtualMachineJourney.podSolts[5], sidecarTrain.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 578}, {490, 578}}, color = {0, 0, 0}));
  connect(sidecarTrain.podSoltToPod, podTrain.podSolt)
    annotation(Line(points = {{530, 578}, {558, 578}}, color = {0, 0, 0}));

  // ts-travel-plan-service
  connect(virtualMachineSupport.podSolts[2], sidecarTravelPlan.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 782}, {1260, 782}}, color = {0, 0, 0}));
  connect(sidecarTravelPlan.podSoltToPod, podTravelPlan.podSolt)
    annotation(Line(points = {{1300, 782}, {1328, 782}}, color = {0, 0, 0}));

  // ts-travel-service
  connect(virtualMachineJourney.podSolts[1], sidecarTravel.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 850}, {490, 850}}, color = {0, 0, 0}));
  connect(sidecarTravel.podSoltToPod, podTravel.podSolt)
    annotation(Line(points = {{530, 850}, {558, 850}}, color = {0, 0, 0}));

  // ts-travel2-service
  connect(virtualMachineSupport.podSolts[1], sidecarTravel2.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 850}, {1260, 850}}, color = {0, 0, 0}));
  connect(sidecarTravel2.podSoltToPod, podTravel2.podSolt)
    annotation(Line(points = {{1300, 850}, {1328, 850}}, color = {0, 0, 0}));

  // ts-ui-dashboard
  connect(virtualMachineEdge.podSolts[2], sidecarUiDashboard.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 782}, {150, 782}}, color = {0, 0, 0}));
  connect(sidecarUiDashboard.podSoltToPod, podUiDashboard.podSolt)
    annotation(Line(points = {{190, 782}, {218, 782}}, color = {0, 0, 0}));

  // ts-user-service
  connect(virtualMachineEdge.podSolts[3], sidecarUser.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 714}, {150, 714}}, color = {0, 0, 0}));
  connect(sidecarUser.podSoltToPod, podUser.podSolt)
    annotation(Line(points = {{190, 714}, {218, 714}}, color = {0, 0, 0}));

  // ts-verification-code-service
  connect(virtualMachineEdge.podSolts[5], sidecarVerificationCode.podSoltToVm)
    annotation(Line(points = {{127, 960}, {145, 960}, {145, 578}, {150, 578}}, color = {0, 0, 0}));
  connect(sidecarVerificationCode.podSoltToPod, podVerificationCode.podSolt)
    annotation(Line(points = {{190, 578}, {218, 578}}, color = {0, 0, 0}));

  // ts-voucher-service
  connect(virtualMachineJourney.podSolts[11], sidecarVoucher.podSoltToVm)
    annotation(Line(points = {{467, 960}, {485, 960}, {485, 170}, {490, 170}}, color = {0, 0, 0}));
  connect(sidecarVoucher.podSoltToPod, podVoucher.podSolt)
    annotation(Line(points = {{530, 170}, {558, 170}}, color = {0, 0, 0}));

  // ts-food-delivery-service
  connect(virtualMachineSupport.podSolts[7], sidecarFoodDelivery.podSoltToVm)
    annotation(Line(points = {{1237, 960}, {1255, 960}, {1255, 442}, {1260, 442}}, color = {0, 0, 0}));
  connect(sidecarFoodDelivery.podSoltToPod, podFoodDelivery.podSolt)
    annotation(Line(points = {{1300, 442}, {1328, 442}}, color = {0, 0, 0}));

  // ts-wait-order-service
  connect(virtualMachineOrder.podSolts[10], sidecarWaitOrder.podSoltToVm)
    annotation(Line(points = {{897, 960}, {915, 960}, {915, 238}, {920, 238}}, color = {0, 0, 0}));
  connect(sidecarWaitOrder.podSoltToPod, podWaitOrder.podSolt)
    annotation(Line(points = {{960, 238}, {988, 238}}, color = {0, 0, 0}));

equation
  when terminal() then
    Functions.Statistics.FlushAll();
    Functions.PacketData.FlushAll();
  end when;
end TrainTicketDistributed;
