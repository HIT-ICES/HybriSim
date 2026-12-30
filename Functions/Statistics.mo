package Statistics "统计上报"
  annotation(__MWORKS(version="2025b"));

  function ReportStats
    input String Tag;
    input String StatType;
    input Real CurrentTime;
    input Real DataPoint;
  external "C" report_stats(Tag, StatType, CurrentTime, DataPoint) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end ReportStats;

  function RegisterStatsSchema
    input String Tag;
    input String StatTypesSpec;
    output Real SchemaCred;
  external "C" SchemaCred = register_stats_schema(Tag, StatTypesSpec) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end RegisterStatsSchema;

  function ReportStatsBatch
    input Real SchemaCred;
    input Real CurrentTime;
    input Real DataPoints[:];
  external "C" report_stats_batch(SchemaCred, CurrentTime, DataPoints, size(DataPoints, 1)) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end ReportStatsBatch;

  function FlushAll "仿真结束时将本次统计数据发布为一个 Parquet 文件"
    output Boolean Ok;
  external "C" Ok = stats_flush_all()
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end FlushAll;

end Statistics;
