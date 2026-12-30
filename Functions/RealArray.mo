package RealArray "实数数组操作"
  annotation(__MWORKS(version="2025b"));

  function Create
    "创建实数数组并返回标识符"
    input Integer InitialCapacity;
    output Real Cred;
  external "C" Cred = real_array_create(InitialCapacity) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Create;

  function Destroy
    "销毁实数数组"
    input Real Cred;
  external "C" real_array_destroy(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Destroy;

  function Append
    "向实数数组添加元素"
    input Real Cred;
    input Real Value;
    output Boolean Result;
  external "C" Result = real_array_append(Cred, Value) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Append;

  function Get
    "获取实数数组元素"
    input Real Cred;
    input Integer Index;
    output Real Value;
    output Boolean Result;
  external "C" Result = real_array_get(Cred, Index, Value) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Get;

  function Set
    "设置实数数组元素"
    input Real Cred;
    input Integer Index;
    input Real Value;
    output Boolean Result;
  external "C" Result = real_array_set(Cred, Index, Value) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Set;

  function Size
    "获取实数数组大小"
    input Real Cred;
    output Integer Count;
  external "C" Count = real_array_size(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Size;

  function Clear
    "清空实数数组"
    input Real Cred;
  external "C" real_array_clear(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Clear;

  function Sum
    "实数数组求和"
    input Real Cred;
    output Real SumValue;
    output Boolean Result;
  external "C" Result = real_array_sum(Cred, SumValue) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Sum;

  function Sort
    "实数数组升序排序"
    input Real Cred;
    output Boolean Result;
  external "C" Result = real_array_sort(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Sort;

  function SortDesc
    "实数数组降序排序"
    input Real Cred;
    output Boolean Result;
  external "C" Result = real_array_sort_desc(Cred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end SortDesc;

  function Find
    "实数数组查找元素"
    input Real Cred;
    input Real Value;
    output Integer Index;
  external "C" Index = real_array_find(Cred, Value) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Find;

  function RemoveAt
    "实数数组删除指定索引的元素"
    input Real Cred;
    input Integer Index;
    output Boolean Result;
  external "C" Result = real_array_remove_at(Cred, Index) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end RemoveAt;

  function Min
    "实数数组获取最小值"
    input Real Cred;
    output Real MinValue;
    output Boolean Result;
  external "C" Result = real_array_min(Cred, MinValue) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Min;

  function Max
    "实数数组获取最大值"
    input Real Cred;
    output Real MaxValue;
    output Boolean Result;
  external "C" Result = real_array_max(Cred, MaxValue) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Max;

  function Average
    "实数数组获取平均值"
    input Real Cred;
    output Real AvgValue;
    output Boolean Result;
  external "C" Result = real_array_average(Cred, AvgValue) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Average;

end RealArray;