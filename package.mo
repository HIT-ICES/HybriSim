package hybrisim "Hybrid Simulation Framework for Service Mesh"
  annotation(__MWORKS(version="2025b"),experiment(DoublePrecision=false,StopTime=200,Interval=0.001,Algorithm=Euler,InlineIntegrator=false,InlineStepSize=false,StartTime=0,StoreEventValue=0,Tolerance=0.001));

  constant Real TICK_TIME = 0.0001 "仿真步长，单位：秒/tick（当前0.1ms，用户可按需调整）";
  constant Integer MAX_PKGS_PER_TICK = 5 "每个时隙每队列最大出队包数（当前5，用户可按需调整）";
  constant Real STATS_REPORT_INTERVAL = 1.0 "统计数据上报间隔，单位：秒（仿真时间）";

  constant Records.NetPackageRecord EMPTY_PKG = Records.NetPackageRecord(PkgCred=0);

end hybrisim;
