package PacketData "C++层包JSON数据管理"
  annotation(__MWORKS(version="2025b"));

  function ClearAll
  external "C" packet_data_clear_all() 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end ClearAll;

  function Size "当前PacketDataStore条目数"
    output Integer Count;
  external "C" Count = packet_data_size()
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Size;

  function FlushAll "仿真结束时全量刷新所有剩余包数据到磁盘"
  external "C" packet_data_flush_all() 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end FlushAll;

end PacketData;