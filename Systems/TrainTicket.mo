model TrainTicket
  annotation(__MWORKS(version = "2025b",VisibleVariable={"networkGateway.NetworkCableLower.PkgCountToLower",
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
"virtualMachine.StatusPodEgressBytes",
"virtualMachine.StatusPodEgressPkgs",
"virtualMachine.StatusPodIngressBytes",
"virtualMachine.StatusPodIngressPkgs",
"virtualMachine.StatusUpstreamEgressBytes",
"virtualMachine.StatusUpstreamEgressPkgs",
"virtualMachine.StatusUpstreamIngressBytes",
"virtualMachine.StatusUpstreamIngressPkgs",
"virtualMachine.podSolts.PkgCountToPod",
"virtualMachine.podSolts.PkgCountToVm"
}), experiment(DoublePrecision = false,StopTime=10,Interval=0.0001,Algorithm=Euler,InlineIntegrator=false,InlineStepSize=false,StartTime=0,StoreEventValue=0,Tolerance=0.1,IntegratorStep=0.0001,ZeroCrossing=false), Diagram(coordinateSystem(extent={{-100,-100},{100,100}},
grid={2,2})));
  parameter String ScenarioDir = "trainticket" "资源子目录名";
  final parameter Integer _scenarioInit = Functions.ScenarioConfig.Set(ScenarioDir); // 此处的 parameter 的目的是在仿真最初时调用函数，不可去掉

  // -- 上层网关（用户接入） --
  Models.NetworkGateway networkGatewayUp(Ip = {10, 14, 14, 0}, MaskLevel = 24, LowerPortBandwidth = {1000000000, 1000000000}, LowerPortPropagationDelay = {0, 0}, LowerPortNum=2) 
    annotation(Placement(transformation(origin={-280,77},
extent={{-26,-27},{26,27}})));

  // -- 内部网关（192.168.10.0/24） --
  Models.NetworkGateway networkGateway(Ip = {192, 168, 10, 0}, MaskLevel = 24, LowerPortBandwidth = {1000000000}, LowerPortPropagationDelay = {0}, LowerPortNum=1) 
    annotation(Placement(transformation(origin={-160,77},
extent={{-26,-27},{26,27}})));

  // -- 物理机（承载单个VM，VM挂载全部46个微服务PodGroup） --
  Models.PhysicalMachine physicalMachine(UpperPortIp = {{192, 168, 10, 0}}, UpperPortMaskLevel = {24}, LowerPortNum = 1) 
    annotation(Placement(transformation(origin={-66,77},
extent={{-28,-27},{28,27}})));

  // -- 虚拟机（承载全部46个微服务PodGroup） --
  Models.VirtualMachine virtualMachine(PodCount = 46, Ip={192,168,10,2}, SubnetIp={10, 10, 30, 0}) 
    annotation(Placement(transformation(origin={46,77},
extent={{-27,-27},{27,27}})));

  // -- PodGroup 与 Sidecar（46个微服务，全部 real 模式） --
  // -- ts-admin-basic-info-service (port=18767, nodePort=30860) --
  Models.PodGroup podAdminBasicInfo (
    PodGroupName = "AdminBasicInfo_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 2},
    IpRangeEnd = {10, 10, 30, 5},
    SourcePort = 18767) 
    annotation(Placement(transformation(origin={363,522},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAdminBasicInfo 
    annotation(Placement(transformation(origin={282,522},
extent={{-20,-20},{20,20}})));

  // -- ts-admin-order-service (port=16112, nodePort=32233) --
  Models.PodGroup podAdminOrder (
    PodGroupName = "AdminOrder_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 6},
    IpRangeEnd = {10, 10, 30, 9},
    SourcePort = 16112) 
    annotation(Placement(transformation(origin={363,435},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAdminOrder 
    annotation(Placement(transformation(origin={282,435},
extent={{-20,-20},{20,20}})));

  // -- ts-admin-route-service (port=16113, nodePort=30935) --
  Models.PodGroup podAdminRoute (
    PodGroupName = "AdminRoute_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 10},
    IpRangeEnd = {10, 10, 30, 13},
    SourcePort = 16113) 
    annotation(Placement(transformation(origin={363,348},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAdminRoute 
    annotation(Placement(transformation(origin={282,348},
extent={{-20,-20},{20,20}})));

  // -- ts-admin-travel-service (port=16114, nodePort=30459) --
  Models.PodGroup podAdminTravel (
    PodGroupName = "AdminTravel_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 14},
    IpRangeEnd = {10, 10, 30, 17},
    SourcePort = 16114) 
    annotation(Placement(transformation(origin={363,261},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAdminTravel 
    annotation(Placement(transformation(origin={282,261},
extent={{-20,-20},{20,20}})));

  // -- ts-admin-user-service (port=16115, nodePort=30657) --
  Models.PodGroup podAdminUser (
    PodGroupName = "AdminUser_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 18},
    IpRangeEnd = {10, 10, 30, 21},
    SourcePort = 16115) 
    annotation(Placement(transformation(origin={363,174},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAdminUser 
    annotation(Placement(transformation(origin={282,174},
extent={{-20,-20},{20,20}})));

  // -- ts-assurance-service (port=18888, nodePort=32247) --
  Models.PodGroup podAssurance (
    PodGroupName = "Assurance_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 22},
    IpRangeEnd = {10, 10, 30, 25},
    SourcePort = 18888) 
    annotation(Placement(transformation(origin={363,-6},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAssurance 
    annotation(Placement(transformation(origin={282,-6},
extent={{-20,-20},{20,20}})));

  // -- ts-auth-service (port=12340, nodePort=31203) --
  Models.PodGroup podAuth (
    PodGroupName = "Auth_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 26},
    IpRangeEnd = {10, 10, 30, 29},
    SourcePort = 12340) 
    annotation(Placement(transformation(origin={363,-93},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAuth 
    annotation(Placement(transformation(origin={282,-93},
extent={{-20,-20},{20,20}})));

  // -- ts-avatar-service (port=17001, nodePort=31241) --
  Models.PodGroup podAvatar (
    PodGroupName = "Avatar_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 30},
    IpRangeEnd = {10, 10, 30, 33},
    SourcePort = 17001) 
    annotation(Placement(transformation(origin={363,-180},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarAvatar 
    annotation(Placement(transformation(origin={282,-180},
extent={{-20,-20},{20,20}})));

  // -- ts-basic-service (port=15680, nodePort=32466) --
  Models.PodGroup podBasic (
    PodGroupName = "Basic_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 34},
    IpRangeEnd = {10, 10, 30, 37},
    SourcePort = 15680) 
    annotation(Placement(transformation(origin={363,-267},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarBasic 
    annotation(Placement(transformation(origin={282,-267},
extent={{-20,-20},{20,20}})));

  // -- ts-cancel-service (port=18885, nodePort=31562) --
  Models.PodGroup podCancel (
    PodGroupName = "Cancel_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 38},
    IpRangeEnd = {10, 10, 30, 41},
    SourcePort = 18885) 
    annotation(Placement(transformation(origin={363,-354},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarCancel 
    annotation(Placement(transformation(origin={282,-354},
extent={{-20,-20},{20,20}})));

  // -- ts-config-service (port=15679, nodePort=31025) --
  Models.PodGroup podConfig (
    PodGroupName = "Config_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 42},
    IpRangeEnd = {10, 10, 30, 45},
    SourcePort = 15679) 
    annotation(Placement(transformation(origin={635,522},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarConfig 
    annotation(Placement(transformation(origin={554,522},
extent={{-20,-20},{20,20}})));

  // -- ts-consign-price-service (port=16110, nodePort=32203) --
  Models.PodGroup podConsignPrice (
    PodGroupName = "ConsignPrice_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 46},
    IpRangeEnd = {10, 10, 30, 49},
    SourcePort = 16110) 
    annotation(Placement(transformation(origin={635,435},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarConsignPrice 
    annotation(Placement(transformation(origin={554,435},
extent={{-20,-20},{20,20}})));

  // -- ts-consign-service (port=16111, nodePort=30592) --
  Models.PodGroup podConsign (
    PodGroupName = "Consign_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 50},
    IpRangeEnd = {10, 10, 30, 53},
    SourcePort = 16111) 
    annotation(Placement(transformation(origin={635,348},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarConsign 
    annotation(Placement(transformation(origin={554,348},
extent={{-20,-20},{20,20}})));

  // -- ts-contacts-service (port=12347, nodePort=31019) --
  Models.PodGroup podContacservice (
    PodGroupName = "Contacservice_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 54},
    IpRangeEnd = {10, 10, 30, 57},
    SourcePort = 12347) 
    annotation(Placement(transformation(origin={635,261},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarContacservice 
    annotation(Placement(transformation(origin={554,261},
extent={{-20,-20},{20,20}})));

  // -- ts-delivery-service (port=18808, nodePort=31104) --
  Models.PodGroup podDelivery (
    PodGroupName = "Delivery_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 58},
    IpRangeEnd = {10, 10, 30, 61},
    SourcePort = 18808) 
    annotation(Placement(transformation(origin={635,174},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarDelivery 
    annotation(Placement(transformation(origin={554,174},
extent={{-20,-20},{20,20}})));

  // -- ts-execute-service (port=12386, nodePort=30961) --
  Models.PodGroup podExecute (
    PodGroupName = "Execute_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 62},
    IpRangeEnd = {10, 10, 30, 65},
    SourcePort = 12386) 
    annotation(Placement(transformation(origin={635,-6},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarExecute 
    annotation(Placement(transformation(origin={554,-6},
extent={{-20,-20},{20,20}})));

  // -- ts-food-service (port=18856, nodePort=30206) --
  Models.PodGroup podFood (
    PodGroupName = "Food_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 66},
    IpRangeEnd = {10, 10, 30, 69},
    SourcePort = 18856) 
    annotation(Placement(transformation(origin={635,-93},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarFood 
    annotation(Placement(transformation(origin={554,-93},
extent={{-20,-20},{20,20}})));

  // -- ts-gateway-service (port=18888, nodePort=30467) --
  Models.PodGroup podGateway (
    PodGroupName = "Gateway_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 70},
    IpRangeEnd = {10, 10, 30, 73},
    SourcePort = 18888) 
    annotation(Placement(transformation(origin={635,-180},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarGateway 
    annotation(Placement(transformation(origin={554,-180},
extent={{-20,-20},{20,20}})));

  // -- ts-inside-payment-service (port=18673, nodePort=31083) --
  Models.PodGroup podInsidePayment (
    PodGroupName = "InsidePayment_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 74},
    IpRangeEnd = {10, 10, 30, 77},
    SourcePort = 18673) 
    annotation(Placement(transformation(origin={635,-267},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarInsidePayment 
    annotation(Placement(transformation(origin={554,-267},
extent={{-20,-20},{20,20}})));

  // -- ts-news-service (port=12862, nodePort=30660) --
  Models.PodGroup podNews (
    PodGroupName = "News_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 78},
    IpRangeEnd = {10, 10, 30, 81},
    SourcePort = 12862) 
    annotation(Placement(transformation(origin={635,-354},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarNews 
    annotation(Placement(transformation(origin={554,-354},
extent={{-20,-20},{20,20}})));

  // -- ts-notification-service (port=17853, nodePort=32212) --
  Models.PodGroup podNotification (
    PodGroupName = "Notification_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 82},
    IpRangeEnd = {10, 10, 30, 85},
    SourcePort = 17853) 
    annotation(Placement(transformation(origin={879,522},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarNotification 
    annotation(Placement(transformation(origin={798,522},
extent={{-20,-20},{20,20}})));

  // -- ts-order-other-service (port=12032, nodePort=31828) --
  Models.PodGroup podOrderOther (
    PodGroupName = "OrderOther_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 86},
    IpRangeEnd = {10, 10, 30, 89},
    SourcePort = 12032) 
    annotation(Placement(transformation(origin={879,435},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarOrderOther 
    annotation(Placement(transformation(origin={798,435},
extent={{-20,-20},{20,20}})));

  // -- ts-order-service (port=12031, nodePort=31216) --
  Models.PodGroup podOrder (
    PodGroupName = "Order_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 90},
    IpRangeEnd = {10, 10, 30, 93},
    SourcePort = 12031) 
    annotation(Placement(transformation(origin={879,348},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarOrder 
    annotation(Placement(transformation(origin={798,348},
extent={{-20,-20},{20,20}})));

  // -- ts-payment-service (port=19001, nodePort=32129) --
  Models.PodGroup podPayment (
    PodGroupName = "Payment_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 94},
    IpRangeEnd = {10, 10, 30, 97},
    SourcePort = 19001) 
    annotation(Placement(transformation(origin={879,261},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarPayment 
    annotation(Placement(transformation(origin={798,261},
extent={{-20,-20},{20,20}})));

  // -- ts-preserve-other-service (port=14569, nodePort=32186) --
  Models.PodGroup podPreserveOther (
    PodGroupName = "PreserveOther_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 98},
    IpRangeEnd = {10, 10, 30, 101},
    SourcePort = 14569) 
    annotation(Placement(transformation(origin={879,174},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarPreserveOther 
    annotation(Placement(transformation(origin={798,174},
extent={{-20,-20},{20,20}})));

  // -- ts-preserve-service (port=14568, nodePort=30123) --
  Models.PodGroup podPreserve (
    PodGroupName = "Preserve_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 102},
    IpRangeEnd = {10, 10, 30, 105},
    SourcePort = 14568) 
    annotation(Placement(transformation(origin={879,-6},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarPreserve 
    annotation(Placement(transformation(origin={798,-6},
extent={{-20,-20},{20,20}})));

  // -- ts-price-service (port=16579, nodePort=30890) --
  Models.PodGroup podPrice (
    PodGroupName = "Price_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 106},
    IpRangeEnd = {10, 10, 30, 109},
    SourcePort = 16579) 
    annotation(Placement(transformation(origin={879,-93},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarPrice 
    annotation(Placement(transformation(origin={798,-93},
extent={{-20,-20},{20,20}})));

  // -- ts-rebook-service (port=18886, nodePort=30746) --
  Models.PodGroup podRebook (
    PodGroupName = "Rebook_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 110},
    IpRangeEnd = {10, 10, 30, 113},
    SourcePort = 18886) 
    annotation(Placement(transformation(origin={879,-180},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarRebook 
    annotation(Placement(transformation(origin={798,-180},
extent={{-20,-20},{20,20}})));

  // -- ts-route-plan-service (port=14578, nodePort=32254) --
  Models.PodGroup podRoutePlan (
    PodGroupName = "RoutePlan_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 114},
    IpRangeEnd = {10, 10, 30, 117},
    SourcePort = 14578) 
    annotation(Placement(transformation(origin={879,-267},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarRoutePlan 
    annotation(Placement(transformation(origin={798,-267},
extent={{-20,-20},{20,20}})));

  // -- ts-route-service (port=11178, nodePort=31031) --
  Models.PodGroup podRoute (
    PodGroupName = "Route_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 118},
    IpRangeEnd = {10, 10, 30, 121},
    SourcePort = 11178) 
    annotation(Placement(transformation(origin={879,-354},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarRoute 
    annotation(Placement(transformation(origin={798,-354},
extent={{-20,-20},{20,20}})));

  // -- ts-seat-service (port=18898, nodePort=32496) --
  Models.PodGroup podSeat (
    PodGroupName = "Seat_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 122},
    IpRangeEnd = {10, 10, 30, 125},
    SourcePort = 18898) 
    annotation(Placement(transformation(origin={1145,522},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarSeat 
    annotation(Placement(transformation(origin={1064,522},
extent={{-20,-20},{20,20}})));

  // -- ts-security-service (port=11188, nodePort=30281) --
  Models.PodGroup podSecurity (
    PodGroupName = "Security_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 126},
    IpRangeEnd = {10, 10, 30, 129},
    SourcePort = 11188) 
    annotation(Placement(transformation(origin={1145,435},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarSecurity 
    annotation(Placement(transformation(origin={1064,435},
extent={{-20,-20},{20,20}})));

  // -- ts-station-food-service (port=18855, nodePort=30480) --
  Models.PodGroup podStationFood (
    PodGroupName = "StationFood_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 130},
    IpRangeEnd = {10, 10, 30, 133},
    SourcePort = 18855) 
    annotation(Placement(transformation(origin={1145,348},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarStationFood 
    annotation(Placement(transformation(origin={1064,348},
extent={{-20,-20},{20,20}})));

  // -- ts-station-service (port=12345, nodePort=31446) --
  Models.PodGroup podStation (
    PodGroupName = "Station_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 134},
    IpRangeEnd = {10, 10, 30, 137},
    SourcePort = 12345) 
    annotation(Placement(transformation(origin={1145,261},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarStation 
    annotation(Placement(transformation(origin={1064,261},
extent={{-20,-20},{20,20}})));

  // -- ts-ticket-office-service (port=16108, nodePort=30190) --
  Models.PodGroup podTicketOffice (
    PodGroupName = "TicketOffice_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 138},
    IpRangeEnd = {10, 10, 30, 141},
    SourcePort = 16108) 
    annotation(Placement(transformation(origin={1145,174},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTicketOffice 
    annotation(Placement(transformation(origin={1064,174},
extent={{-20,-20},{20,20}})));

  // -- ts-train-food-service (port=19999, nodePort=30458) --
  Models.PodGroup podTrainFood (
    PodGroupName = "TrainFood_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 142},
    IpRangeEnd = {10, 10, 30, 145},
    SourcePort = 19999) 
    annotation(Placement(transformation(origin={1145,-6},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTrainFood 
    annotation(Placement(transformation(origin={1064,-6},
extent={{-20,-20},{20,20}})));

  // -- ts-train-service (port=14567, nodePort=32264) --
  Models.PodGroup podTrain (
    PodGroupName = "Train_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 146},
    IpRangeEnd = {10, 10, 30, 149},
    SourcePort = 14567) 
    annotation(Placement(transformation(origin={1145,-93},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTrain 
    annotation(Placement(transformation(origin={1064,-93},
extent={{-20,-20},{20,20}})));

  // -- ts-travel-plan-service (port=14322, nodePort=31186) --
  Models.PodGroup podTravelPlan (
    PodGroupName = "TravelPlan_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 150},
    IpRangeEnd = {10, 10, 30, 153},
    SourcePort = 14322) 
    annotation(Placement(transformation(origin={1145,-180},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTravelPlan 
    annotation(Placement(transformation(origin={1064,-180},
extent={{-20,-20},{20,20}})));

  // -- ts-travel-service (port=12346, nodePort=32132) --
  Models.PodGroup podTravel (
    PodGroupName = "Travel_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 154},
    IpRangeEnd = {10, 10, 30, 157},
    SourcePort = 12346) 
    annotation(Placement(transformation(origin={1145,-267},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTravel 
    annotation(Placement(transformation(origin={1064,-267},
extent={{-20,-20},{20,20}})));

  // -- ts-travel2-service (port=16346, nodePort=32391) --
  Models.PodGroup podTravel2 (
    PodGroupName = "Travel2_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 158},
    IpRangeEnd = {10, 10, 30, 161},
    SourcePort = 16346) 
    annotation(Placement(transformation(origin={1145,-354},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarTravel2 
    annotation(Placement(transformation(origin={1064,-354},
extent={{-20,-20},{20,20}})));

  // -- ts-ui-dashboard (port=8080, nodePort=32677) --
  Models.PodGroup podUiDashboard (
    PodGroupName = "UiDashboard_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 162},
    IpRangeEnd = {10, 10, 30, 165},
    SourcePort = 8080) 
    annotation(Placement(transformation(origin={1419.1917,292},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarUiDashboard 
    annotation(Placement(transformation(origin={1338.1917,292},
extent={{-20,-20},{20,20}})));

  // -- ts-user-service (port=12342, nodePort=30306) --
  Models.PodGroup podUser (
    PodGroupName = "User_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 166},
    IpRangeEnd = {10, 10, 30, 169},
    SourcePort = 12342) 
    annotation(Placement(transformation(origin={1419.1917,205},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarUser 
    annotation(Placement(transformation(origin={1338.1917,205},
extent={{-20,-20},{20,20}})));

  // -- ts-verification-code-service (port=15678, nodePort=31664) --
  Models.PodGroup podVerificationCode (
    PodGroupName = "VerificationCode_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 170},
    IpRangeEnd = {10, 10, 30, 173},
    SourcePort = 15678) 
    annotation(Placement(transformation(origin={1419.1917,118},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarVerificationCode 
    annotation(Placement(transformation(origin={1338.1917,118},
extent={{-20,-20},{20,20}})));

  // -- ts-voucher-service (port=16101, nodePort=32251) --
  Models.PodGroup podVoucher (
    PodGroupName = "Voucher_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 174},
    IpRangeEnd = {10, 10, 30, 177},
    SourcePort = 16101) 
    annotation(Placement(transformation(origin={1419.1917,31},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarVoucher 
    annotation(Placement(transformation(origin={1338.1917,31},
extent={{-20,-20},{20,20}})));

  // -- ts-food-delivery-service (port=18957, nodePort=31091) --
  Models.PodGroup podFoodDelivery (
    PodGroupName = "FoodDelivery_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 178},
    IpRangeEnd = {10, 10, 30, 181},
    SourcePort = 18957) 
    annotation(Placement(transformation(origin={1419.1917,-56},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarFoodDelivery 
    annotation(Placement(transformation(origin={1338.1917,-56},
extent={{-20,-20},{20,20}})));

  // -- ts-wait-order-service (port=17525, nodePort=31092) --
  Models.PodGroup podWaitOrder (
    PodGroupName = "WaitOrder_real",
    VmIp = {192, 168, 10, 2},
    IpRangeStart = {10, 10, 30, 182},
    IpRangeEnd = {10, 10, 30, 185},
    SourcePort = 17525) 
    annotation(Placement(transformation(origin={1419.1917,-143},
extent={{-27,-27},{27,27}})));
  Models.Sidecar sidecarWaitOrder 
    annotation(Placement(transformation(origin={1338.1917,-143},
extent={{-20,-20},{20,20}})));

  // -- 用户（通过 ts-gateway-service 接入） --
  Models.User user (UserName="user-trainticket") 
    annotation (Placement(transformation(origin={-140,232},
extent={{-27,-27},{27,27}})));

  // -- 入口网关（用户 → ts-gateway-service 负载均衡） --
  Models.IngressGateway ingressGateway (UserName="user-trainticket") 
    annotation(Placement(transformation(origin={-252,181},
extent={{-20,-20},{20,20}})));

equation
  // -- 网关连接 --
  // GatewayUp → Gateway
  connect(networkGateway.NetworkCableUpper, networkGatewayUp.NetworkCableLower[1]) 
    annotation(Line(origin={-187,23},
points={{1,54},{-67,54}},
color={0,0,0}));

  // GatewayUp → IngressGateway
  connect(networkGatewayUp.NetworkCableLower[2], ingressGateway.networkCableToLower) 
    annotation(Line(origin={-187,45},
points={{-67,32},{-29,32},{-29,136},{-45,136}},
color={0,0,0}));

  // IngressGateway → User
  connect(ingressGateway.networkCableToUpper, user.networkCable) 
    annotation(Line(origin={-144,104},
points={{-128,77},{-144,77},{-144,128},{-23,128}},
color={0,0,0}));

  // -- Gateway → PhysicalMachine --
  connect(networkGateway.NetworkCableLower[1], physicalMachine.NetworkCableUpper[1]) 
    annotation(Line(origin={-96,23},
points={{-38,54},{2,54}},
color={0,0,0}));

  // -- PM → VM --
  connect(physicalMachine.VirtualNetworkCableLower[1], virtualMachine.virtualNetworkCable) 
    annotation(Line(origin={-21,138},
points={{-17,-61},{40,-61}},
color={0,0,0}));

  // -- VM → Sidecars → PodGroups --
  // ts-admin-basic-info-service
  connect(virtualMachine.podSolts[1], sidecarAdminBasicInfo.podSoltToVm) 
    annotation(Line(origin={119,304},
points={{-46,-227},{21,-227},{21,218},{143,218}},
color={0,0,0}));
  connect(sidecarAdminBasicInfo.podSoltToPod, podAdminBasicInfo.podSolt) 
    annotation(Line(origin={310,431},
points={{-8,91},{25.8083,91}},
color={0,0,0}));

  // ts-admin-order-service
  connect(virtualMachine.podSolts[2], sidecarAdminOrder.podSoltToVm) 
    annotation(Line(origin={119,301},
points={{-46,-224},{21,-224},{21,134},{143,134}},
color={0,0,0}));
  connect(sidecarAdminOrder.podSoltToPod, podAdminOrder.podSolt) 
    annotation(Line(origin={310,397},
points={{-8,38},{25.8083,38}},
color={0,0,0}));

  // ts-admin-route-service
  connect(virtualMachine.podSolts[3], sidecarAdminRoute.podSoltToVm) 
    annotation(Line(origin={119,298},
points={{-46,-221},{21,-221},{21,50},{143,50}},
color={0,0,0}));
  connect(sidecarAdminRoute.podSoltToPod, podAdminRoute.podSolt) 
    annotation(Line(origin={273,344},
points={{29,4},{62.8083,4}},
color={0,0,0}));

  // ts-admin-travel-service
  connect(virtualMachine.podSolts[4], sidecarAdminTravel.podSoltToVm) 
    annotation(Line(origin={119,295},
points={{-46,-218},{21,-218},{21,-34},{143,-34}},
color={0,0,0}));
  connect(sidecarAdminTravel.podSoltToPod, podAdminTravel.podSolt) 
    annotation(Line(origin={273,251},
points={{29,10},{62.8083,10}},
color={0,0,0}));

  // ts-admin-user-service
  connect(virtualMachine.podSolts[5], sidecarAdminUser.podSoltToVm) 
    annotation(Line(origin={119,292},
points={{-46,-215},{21,-215},{21,-118},{143,-118}},
color={0,0,0}));
  connect(sidecarAdminUser.podSoltToPod, podAdminUser.podSolt) 
    annotation(Line(origin={273,248},
points={{29,-74},{62.8083,-74}},
color={0,0,0}));

  // ts-assurance-service
  connect(virtualMachine.podSolts[6], sidecarAssurance.podSoltToVm) 
    annotation(Line(origin={82,97},
points={{-9,-20},{58,-20},{58,-103},{180,-103}},
color={0,0,0}));
  connect(sidecarAssurance.podSoltToPod, podAssurance.podSolt) 
    annotation(Line(origin={273,152},
points={{29,-158},{62.8083,-158}},
color={0,0,0}));

  // ts-auth-service
  connect(virtualMachine.podSolts[7], sidecarAuth.podSoltToVm) 
    annotation(Line(origin={82,94},
points={{-9,-17},{58,-17},{58,-187},{180,-187}},
color={0,0,0}));
  connect(sidecarAuth.podSoltToPod, podAuth.podSolt) 
    annotation(Line(origin={273,149},
points={{29,-242},{62.8083,-242}},
color={0,0,0}));

  // ts-avatar-service
  connect(virtualMachine.podSolts[8], sidecarAvatar.podSoltToVm) 
    annotation(Line(origin={82,91},
points={{-9,-14},{58,-14},{58,-271},{180,-271}},
color={0,0,0}));
  connect(sidecarAvatar.podSoltToPod, podAvatar.podSolt) 
    annotation(Line(origin={273,146},
points={{29,-326},{62.8083,-326}},
color={0,0,0}));

  // ts-basic-service
  connect(virtualMachine.podSolts[9], sidecarBasic.podSoltToVm) 
    annotation(Line(origin={82,88},
points={{-9,-11},{58,-11},{58,-355},{180,-355}},
color={0,0,0}));
  connect(sidecarBasic.podSoltToPod, podBasic.podSolt) 
    annotation(Line(origin={273,143},
points={{29,-410},{62.8083,-410}},
color={0,0,0}));

  // ts-cancel-service
  connect(virtualMachine.podSolts[10], sidecarCancel.podSoltToVm) 
    annotation(Line(origin={82,-5},
points={{-9,82},{58,82},{58,-349},{180,-349}},
color={0,0,0}));
  connect(sidecarCancel.podSoltToPod, podCancel.podSolt) 
    annotation(Line(origin={273,140},
points={{29,-494},{62.8083,-494}},
color={0,0,0}));

  // ts-config-service
  connect(virtualMachine.podSolts[11], sidecarConfig.podSoltToVm) 
    annotation(Line(origin={472,1135},
points={{-399,-1058},{-8,-1058},{-8,-613},{62,-613}},
color={0,0,0}));
  connect(sidecarConfig.podSoltToPod, podConfig.podSolt) 
    annotation(Line(origin={545,1100},
points={{29,-578},{62.8083,-578}},
color={0,0,0}));

  // ts-consign-price-service
  connect(virtualMachine.podSolts[12], sidecarConsignPrice.podSoltToVm) 
    annotation(Line(origin={472,1132},
points={{-399,-1055},{-8,-1055},{-8,-697},{62,-697}},
color={0,0,0}));
  connect(sidecarConsignPrice.podSoltToPod, podConsignPrice.podSolt) 
    annotation(Line(origin={545,1097},
points={{29,-662},{62.8083,-662}},
color={0,0,0}));

  // ts-consign-service
  connect(virtualMachine.podSolts[13], sidecarConsign.podSoltToVm) 
    annotation(Line(origin={472,1129},
points={{-399,-1052},{-9,-1052},{-9,-781},{62,-781}},
color={0,0,0}));
  connect(sidecarConsign.podSoltToPod, podConsign.podSolt) 
    annotation(Line(origin={545,1094},
points={{29,-746},{62.8083,-746}},
color={0,0,0}));

  // ts-contacts-service
  connect(virtualMachine.podSolts[14], sidecarContacservice.podSoltToVm) 
    annotation(Line(origin={472,1126},
points={{-399,-1049},{-9,-1049},{-9,-865},{62,-865}},
color={0,0,0}));
  connect(sidecarContacservice.podSoltToPod, podContacservice.podSolt) 
    annotation(Line(origin={545,1091},
points={{29,-830},{62.8083,-830}},
color={0,0,0}));

  // ts-delivery-service
  connect(virtualMachine.podSolts[15], sidecarDelivery.podSoltToVm) 
    annotation(Line(origin={472,1123},
points={{-399,-1046},{-9,-1046},{-9,-949},{62,-949}},
color={0,0,0}));
  connect(sidecarDelivery.podSoltToPod, podDelivery.podSolt) 
    annotation(Line(origin={545,1088},
points={{29,-914},{62.8083,-914}},
color={0,0,0}));

  // ts-execute-service
  connect(virtualMachine.podSolts[16], sidecarExecute.podSoltToVm) 
    annotation(Line(origin={472,1120},
points={{-399,-1043},{-9,-1043},{-9,-1126},{62,-1126}},
color={0,0,0}));
  connect(sidecarExecute.podSoltToPod, podExecute.podSolt) 
    annotation(Line(origin={545,992},
points={{29,-998},{62.8083,-998}},
color={0,0,0}));

  // ts-food-service
  connect(virtualMachine.podSolts[17], sidecarFood.podSoltToVm) 
    annotation(Line(origin={472,1117},
points={{-399,-1040},{-9,-1040},{-9,-1210},{62,-1210}},
color={0,0,0}));
  connect(sidecarFood.podSoltToPod, podFood.podSolt) 
    annotation(Line(origin={545,989},
points={{29,-1082},{62.8083,-1082}},
color={0,0,0}));

  // ts-gateway-service
  connect(virtualMachine.podSolts[18], sidecarGateway.podSoltToVm) 
    annotation(Line(origin={472,1114},
points={{-399,-1037},{-9,-1037},{-9,-1294},{62,-1294}},
color={0,0,0}));
  connect(sidecarGateway.podSoltToPod, podGateway.podSolt) 
    annotation(Line(origin={545,986},
points={{29,-1166},{62.8083,-1166}},
color={0,0,0}));

  // ts-inside-payment-service
  connect(virtualMachine.podSolts[19], sidecarInsidePayment.podSoltToVm) 
    annotation(Line(origin={472,1111},
points={{-399,-1034},{-9,-1034},{-9,-1378},{62,-1378}},
color={0,0,0}));
  connect(sidecarInsidePayment.podSoltToPod, podInsidePayment.podSolt) 
    annotation(Line(origin={545,983},
points={{29,-1250},{62.8083,-1250}},
color={0,0,0}));

  // ts-news-service
  connect(virtualMachine.podSolts[20], sidecarNews.podSoltToVm) 
    annotation(Line(origin={472,1108},
points={{-399,-1031},{-9,-1031},{-9,-1462},{62,-1462}},
color={0,0,0}));
  connect(sidecarNews.podSoltToPod, podNews.podSolt) 
    annotation(Line(origin={545,980},
points={{29,-1334},{62.8083,-1334}},
color={0,0,0}));

  // ts-notification-service
  connect(virtualMachine.podSolts[21], sidecarNotification.podSoltToVm) 
    annotation(Line(origin={805,1874},
points={{-732,-1797},{-73,-1797},{-73,-1352},{-27,-1352}},
color={0,0,0}));
  connect(sidecarNotification.podSoltToPod, podNotification.podSolt) 
    annotation(Line(origin={789,1940},
points={{29,-1418},{62.8083,-1418}},
color={0,0,0}));

  // ts-order-other-service
  connect(virtualMachine.podSolts[22], sidecarOrderOther.podSoltToVm) 
    annotation(Line(origin={805,1871},
points={{-732,-1794},{-73,-1794},{-73,-1436},{-27,-1436}},
color={0,0,0}));
  connect(sidecarOrderOther.podSoltToPod, podOrderOther.podSolt) 
    annotation(Line(origin={789,1937},
points={{29,-1502},{62.8083,-1502}},
color={0,0,0}));

  // ts-order-service
  connect(virtualMachine.podSolts[23], sidecarOrder.podSoltToVm) 
    annotation(Line(origin={805,1868},
points={{-732,-1791},{-73,-1791},{-73,-1520},{-27,-1520}},
color={0,0,0}));
  connect(sidecarOrder.podSoltToPod, podOrder.podSolt) 
    annotation(Line(origin={789,1934},
points={{29,-1586},{62.8083,-1586}},
color={0,0,0}));

  // ts-payment-service
  connect(virtualMachine.podSolts[24], sidecarPayment.podSoltToVm) 
    annotation(Line(origin={805,1865},
points={{-732,-1788},{-73,-1788},{-73,-1604},{-27,-1604}},
color={0,0,0}));
  connect(sidecarPayment.podSoltToPod, podPayment.podSolt) 
    annotation(Line(origin={789,1931},
points={{29,-1670},{62.8083,-1670}},
color={0,0,0}));

  // ts-preserve-other-service
  connect(virtualMachine.podSolts[25], sidecarPreserveOther.podSoltToVm) 
    annotation(Line(origin={805,1862},
points={{-732,-1785},{-73,-1785},{-73,-1688},{-27,-1688}},
color={0,0,0}));
  connect(sidecarPreserveOther.podSoltToPod, podPreserveOther.podSolt) 
    annotation(Line(origin={789,1928},
points={{29,-1754},{62.8083,-1754}},
color={0,0,0}));

  // ts-preserve-service
  connect(virtualMachine.podSolts[26], sidecarPreserve.podSoltToVm) 
    annotation(Line(origin={805,1859},
points={{-732,-1782},{-73,-1782},{-73,-1865},{-27,-1865}},
color={0,0,0}));
  connect(sidecarPreserve.podSoltToPod, podPreserve.podSolt) 
    annotation(Line(origin={789,1832},
points={{29,-1838},{62.8083,-1838}},
color={0,0,0}));

  // ts-price-service
  connect(virtualMachine.podSolts[27], sidecarPrice.podSoltToVm) 
    annotation(Line(origin={805,1856},
points={{-732,-1779},{-73,-1779},{-73,-1949},{-27,-1949}},
color={0,0,0}));
  connect(sidecarPrice.podSoltToPod, podPrice.podSolt) 
    annotation(Line(origin={789,1829},
points={{29,-1922},{62.8083,-1922}},
color={0,0,0}));

  // ts-rebook-service
  connect(virtualMachine.podSolts[28], sidecarRebook.podSoltToVm) 
    annotation(Line(origin={805,1853},
points={{-732,-1776},{-73,-1776},{-73,-2033},{-27,-2033}},
color={0,0,0}));
  connect(sidecarRebook.podSoltToPod, podRebook.podSolt) 
    annotation(Line(origin={789,1826},
points={{29,-2006},{62.8083,-2006}},
color={0,0,0}));

  // ts-route-plan-service
  connect(virtualMachine.podSolts[29], sidecarRoutePlan.podSoltToVm) 
    annotation(Line(origin={805,1850},
points={{-732,-1773},{-73,-1773},{-73,-2117},{-27,-2117}},
color={0,0,0}));
  connect(sidecarRoutePlan.podSoltToPod, podRoutePlan.podSolt) 
    annotation(Line(origin={789,1823},
points={{29,-2090},{62.8083,-2090}},
color={0,0,0}));

  // ts-route-service
  connect(virtualMachine.podSolts[30], sidecarRoute.podSoltToVm) 
    annotation(Line(origin={805,1847},
points={{-732,-1770},{-73,-1770},{-73,-2201},{-27,-2201}},
color={0,0,0}));
  connect(sidecarRoute.podSoltToPod, podRoute.podSolt) 
    annotation(Line(origin={789,1820},
points={{29,-2174},{62.8083,-2174}},
color={0,0,0}));

  // ts-seat-service
  connect(virtualMachine.podSolts[31], sidecarSeat.podSoltToVm) 
    annotation(Line(origin={982,2815},
points={{-909,-2738},{-9,-2738},{-9,-2293},{62,-2293}},
color={0,0,0}));
  connect(sidecarSeat.podSoltToPod, podSeat.podSolt) 
    annotation(Line(origin={1055,2780},
points={{29,-2258},{62.8083,-2258}},
color={0,0,0}));

  // ts-security-service
  connect(virtualMachine.podSolts[32], sidecarSecurity.podSoltToVm) 
    annotation(Line(origin={982,2812},
points={{-909,-2735},{-9,-2735},{-9,-2377},{62,-2377}},
color={0,0,0}));
  connect(sidecarSecurity.podSoltToPod, podSecurity.podSolt) 
    annotation(Line(origin={1055,2777},
points={{29,-2342},{62.8083,-2342}},
color={0,0,0}));

  // ts-station-food-service
  connect(virtualMachine.podSolts[33], sidecarStationFood.podSoltToVm) 
    annotation(Line(origin={982,2809},
points={{-909,-2732},{-9,-2732},{-9,-2461},{62,-2461}},
color={0,0,0}));
  connect(sidecarStationFood.podSoltToPod, podStationFood.podSolt) 
    annotation(Line(origin={1055,2774},
points={{29,-2426},{62.8083,-2426}},
color={0,0,0}));

  // ts-station-service
  connect(virtualMachine.podSolts[34], sidecarStation.podSoltToVm) 
    annotation(Line(origin={982,2806},
points={{-909,-2729},{-9,-2729},{-9,-2545},{62,-2545}},
color={0,0,0}));
  connect(sidecarStation.podSoltToPod, podStation.podSolt) 
    annotation(Line(origin={1055,2771},
points={{29,-2510},{62.8083,-2510}},
color={0,0,0}));

  // ts-ticket-office-service
  connect(virtualMachine.podSolts[35], sidecarTicketOffice.podSoltToVm) 
    annotation(Line(origin={982,2803},
points={{-909,-2726},{-9,-2726},{-9,-2629},{62,-2629}},
color={0,0,0}));
  connect(sidecarTicketOffice.podSoltToPod, podTicketOffice.podSolt) 
    annotation(Line(origin={1055,2768},
points={{29,-2594},{62.8083,-2594}},
color={0,0,0}));

  // ts-train-food-service
  connect(virtualMachine.podSolts[36], sidecarTrainFood.podSoltToVm) 
    annotation(Line(origin={982,2707},
points={{-909,-2630},{-9,-2630},{-9,-2713},{62,-2713}},
color={0,0,0}));
  connect(sidecarTrainFood.podSoltToPod, podTrainFood.podSolt) 
    annotation(Line(origin={1055,2672},
points={{29,-2678},{62.8083,-2678}},
color={0,0,0}));

  // ts-train-service
  connect(virtualMachine.podSolts[37], sidecarTrain.podSoltToVm) 
    annotation(Line(origin={982,2704},
points={{-909,-2627},{-9,-2627},{-9,-2797},{62,-2797}},
color={0,0,0}));
  connect(sidecarTrain.podSoltToPod, podTrain.podSolt) 
    annotation(Line(origin={1055,2669},
points={{29,-2762},{62.8083,-2762}},
color={0,0,0}));

  // ts-travel-plan-service
  connect(virtualMachine.podSolts[38], sidecarTravelPlan.podSoltToVm) 
    annotation(Line(origin={982,2701},
points={{-909,-2624},{-9,-2624},{-9,-2881},{62,-2881}},
color={0,0,0}));
  connect(sidecarTravelPlan.podSoltToPod, podTravelPlan.podSolt) 
    annotation(Line(origin={1055,2666},
points={{29,-2846},{62.8083,-2846}},
color={0,0,0}));

  // ts-travel-service
  connect(virtualMachine.podSolts[39], sidecarTravel.podSoltToVm) 
    annotation(Line(origin={982,2698},
points={{-909,-2621},{-9,-2621},{-9,-2965},{62,-2965}},
color={0,0,0}));
  connect(sidecarTravel.podSoltToPod, podTravel.podSolt) 
    annotation(Line(origin={1055,2663},
points={{29,-2930},{62.8083,-2930}},
color={0,0,0}));

  // ts-travel2-service
  connect(virtualMachine.podSolts[40], sidecarTravel2.podSoltToVm) 
    annotation(Line(origin={982,2695},
points={{-909,-2618},{-9,-2618},{-9,-3049},{62,-3049}},
color={0,0,0}));
  connect(sidecarTravel2.podSoltToPod, podTravel2.podSolt) 
    annotation(Line(origin={1055,2660},
points={{29,-3014},{62.8083,-3014}},
color={0,0,0}));

  // ts-ui-dashboard
  connect(virtualMachine.podSolts[41], sidecarUiDashboard.podSoltToVm) 
    annotation(Line(origin={1256.1917,3425},
points={{-1183.1917,-3348},{-9,-3348},{-9,-3133},{62,-3133}},
color={0,0,0}));
  connect(sidecarUiDashboard.podSoltToPod, podUiDashboard.podSolt) 
    annotation(Line(origin={1329.1917,3390},
points={{29,-3098},{62.8083,-3098}},
color={0,0,0}));

  // ts-user-service
  connect(virtualMachine.podSolts[42], sidecarUser.podSoltToVm) 
    annotation(Line(origin={1256.1917,3422},
points={{-1183.1917,-3345},{-9,-3345},{-9,-3217},{62,-3217}},
color={0,0,0}));
  connect(sidecarUser.podSoltToPod, podUser.podSolt) 
    annotation(Line(origin={1329.1917,3387},
points={{29,-3182},{62.8083,-3182}},
color={0,0,0}));

  // ts-verification-code-service
  connect(virtualMachine.podSolts[43], sidecarVerificationCode.podSoltToVm) 
    annotation(Line(origin={1256.1917,3419},
points={{-1183.1917,-3342},{-9,-3342},{-9,-3301},{62,-3301}},
color={0,0,0}));
  connect(sidecarVerificationCode.podSoltToPod, podVerificationCode.podSolt) 
    annotation(Line(origin={1329.1917,3384},
points={{29,-3266},{62.8083,-3266}},
color={0,0,0}));

  // ts-voucher-service
  connect(virtualMachine.podSolts[44], sidecarVoucher.podSoltToVm) 
    annotation(Line(origin={1256.1917,3416},
points={{-1183.1917,-3339},{-9,-3339},{-9,-3385},{62,-3385}},
color={0,0,0}));
  connect(sidecarVoucher.podSoltToPod, podVoucher.podSolt) 
    annotation(Line(origin={1329.1917,3381},
points={{29,-3350},{62.8083,-3350}},
color={0,0,0}));

  // ts-food-delivery-service
  connect(virtualMachine.podSolts[45], sidecarFoodDelivery.podSoltToVm) 
    annotation(Line(origin={1256.1917,3413},
points={{-1183.1917,-3336},{-9,-3336},{-9,-3469},{62,-3469}},
color={0,0,0}));
  connect(sidecarFoodDelivery.podSoltToPod, podFoodDelivery.podSolt) 
    annotation(Line(origin={1329.1917,3378},
points={{29,-3434},{62.8083,-3434}},
color={0,0,0}));

  // ts-wait-order-service
  connect(virtualMachine.podSolts[46], sidecarWaitOrder.podSoltToVm) 
    annotation(Line(origin={1256.1917,3410},
points={{-1183.1917,-3333},{-9,-3333},{-9,-3553},{62,-3553}},
color={0,0,0}));
  connect(sidecarWaitOrder.podSoltToPod, podWaitOrder.podSolt) 
    annotation(Line(origin={1329.1917,3375},
points={{29,-3518},{62.8083,-3518}},
color={0,0,0}));

equation
  when terminal() then
    Functions.Statistics.FlushAll();
    Functions.PacketData.FlushAll();
  end when;
end TrainTicket;
