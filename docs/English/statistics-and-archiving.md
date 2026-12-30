# Statistics and Archiving

[User Guide](https://www.google.com/search?q=README.md) · [Statistics Configuration](https://www.google.com/search?q=configuration-reference.md%23statistics) · [Statistics Implementation](https://www.google.com/search?q=..%2FLibrary%2Fsrc%2Ftools%2Fstatistics.cpp)

During simulation, statistics are queried from DuckDB through an in-process C API; after the run finishes, results are read from Parquet. The runtime requires DuckDB 1.4 or later and executes `LOAD parquet` on startup. Packet snapshots have separate [persistence rules](https://www.google.com/search?q=configuration-reference.md%23packet-persistence) and should not be used to count total requests.

## Outputs and Time Slots

`flush_directory` in `policy/stats_policy.json` defaults to `logs/stats/`, resolved relative to the Sysplorer process working directory. Missing directories are created automatically; if a regular file occupies the path, statistics cannot start.

All reported slots are accepted during runtime. `save_interval_s = 0` retains every time slot; a positive value filters only integer multiples of that interval (tolerance `1e-9`) during final export. For periodic snapshots, set the interval to a multiple of the model's statistics reporting period.

| Stage | File and Operation | 
| ----- | ----- | 
| First metric registration | Creates `.statistics_<scenario>_<UTC>_p<PID>_r<sequence>.duckdb.inprogress`. Queryable only via the in-process API while writing | 
| `Functions.Statistics.FlushAll()` | Stops accepting reports, drains and commits the queue, stops the query thread and Appender, and exports a temporary Parquet file | 
| Successful publish | Atomically publishes `statistics_<scenario>_<UTC>_p<PID>_r<sequence>.parquet` and removes the temporary database, WAL, and temp directory | 

Each run is identified by scenario name, UTC start timestamp, process ID, and in-process run sequence; publishing refuses to overwrite an existing path. No file is created when statistics are disabled. If metrics are registered without any reported values, the archive still preserves the table schema.

## Live Queries

| C Interface | Semantics | 
| ----- | ----- | 
| `const char* get_slot_stats(double slot_selector)` | Exact match on `simulation_time_s` for normal numbers (empty string if not found). `NaN` returns the latest completed slot, excluding the slot currently receiving data | 
| `const char* get_stats_archive_path()` | Returns the planned absolute publish path while running, the most recently published path after success, or an empty string if never started | 
| `void stats_flush()` | Forces commit of all prior reports; simulation continues without exporting | 
| `MoBoolean stats_flush_all()` | Stops statistics and publishes the archive. `MoBoolean` is `int` (`1` on success, `0` on failure) | 

`get_slot_stats` returns a thread-local string that the caller must not free; it remains valid until the next call on the same thread. In the JSON payload, `slot` is the time slot and `tags[tag][metric]` is an array of records containing `timestamp` and `value`.

Reporting threads only validate, copy, and enqueue records. A dedicated writer thread owns one connection and two Appenders, committing roughly every 65,536 rows. The query thread uses a separate connection and inserts a commit barrier into the write queue so queries see all data enqueued before the call. DuckDB's internal thread count is `1`. The queue buffers up to 1,048,576 metric values; when full, reporting threads block rather than silently dropping data.

## Reading Parquet Files

Each row stores one metric value, compressed with ZSTD at a row-group size of 122,880.

| Column | DuckDB Type | Meaning | 
| ----- | ----- | ----- | 
| `simulation_time_s` | `DOUBLE` | Modelica simulation time slot | 
| `tag` | `VARCHAR` | Statistics schema tag | 
| `metric` | `VARCHAR` | Metric name within the schema | 
| `value` | `DOUBLE` | Metric value | 

Run identifiers and scenario names appear in the filename; the save interval comes from the corresponding policy. During runtime, `report_sequence` tracks batch enqueue order and `metric_index` is the 0-based metric position; both are used for ordering and are not written to the archive. Current models report each `(tag, metric)` pair once per time slot. Distinguishing repeated reports within the same slot or batch boundaries requires storing an additional event identifier.

Query archives using the DuckDB CLI, `duckdb.sql` in Python, pandas, Polars, Spark, or Arrow. For cross-run comparisons, retain `filename`, group by file, and use `ORDER BY` for deterministic output:

```
SELECT filename, simulation_time_s, tag, metric, value
FROM read_parquet('logs/stats/statistics_*.parquet', filename = true)
ORDER BY filename, simulation_time_s, tag, metric;

```

## Failure and Recovery

* **Commit succeeded, export or publish failed**: The temporary database is kept, reader/writer threads resume, and live queries remain available. After resolving permissions, disk space, path conflicts, or I/O errors, call `stats_flush_all` to retry the original path. `ScenarioConfig.Set` archives the previous run first and aborts scenario switching if archival fails.

* **Unrecoverable writer thread or Appender error**: Stop the simulation and preserve logs and the temporary database. Live queries may become unavailable.

* **Abnormal process exit**: Confirm the original process has exited before opening the temporary database with DuckDB. Committed data can be recovered from the WAL; data after the last commit may be lost. Read recoverable records in original reporting order:

```
SELECT v.simulation_time_s, s.tag, s.metric, v.value,
       v.report_sequence, v.metric_index
FROM stat_value v
JOIN stat_schema s USING (schema_id, metric_index)
ORDER BY v.report_sequence, v.metric_index;

```

Delete `.duckdb.inprogress`, matching `.wal`, `.tmp`, and leftover `.parquet.inprogress` files only after confirming recovery is no longer needed.

DuckDB references: [Concurrency](https://www.google.com/search?q=https%3A%2F%2Fduckdb.org%2Fdocs%2Fcurrent%2Fconnect%2Fconcurrency), [C API](https://www.google.com/search?q=https%3A%2F%2Fduckdb.org%2Fdocs%2Fcurrent%2Fclients%2Fc%2Fapi), [Appender](https://www.google.com/search?q=https%3A%2F%2Fduckdb.org%2Fdocs%2Fcurrent%2Fdata%2Fappender), and [Parquet](https://www.google.com/search?q=https%3A%2F%2Fduckdb.org%2Fdocs%2Fstable%2Fdata%2Fparquet%2Foverview).