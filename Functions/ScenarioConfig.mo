within hybrisim.Functions;
package ScenarioConfig "Scenario resource directory configuration"
  annotation(__MWORKS(version="2025b"));

  function Set "Set the scenario resource subdirectory under resources/"
    input String ScenarioDir "Subdirectory name (e.g. \"sock-shop\")";
    output Integer dummy = 0;
  external "C" config_set_scenario_dir(ScenarioDir) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end Set;

end ScenarioConfig;