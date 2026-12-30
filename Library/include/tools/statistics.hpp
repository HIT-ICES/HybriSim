#pragma once

#include <cstddef>

#include "mworks/mo_type.h"
#include "utils/export.hpp"

namespace hybrisim::tools {

/** @brief Number of reports waiting for the asynchronous consumer. */
MWORKS_EXPORT std::size_t pending_stats_entry_count();

}  // namespace hybrisim::tools

extern "C" {

/**
 * @brief 上报一条统计数据点。
 *
 * @param tag 统计标签。
 * @param stat_type 统计类型。
 * @param current_time 当前时间槽。
 * @param data_point 统计值。
 */
MWORKS_EXPORT void report_stats(MoString tag, MoString stat_type, MoReal current_time,
                                MoReal data_point);

/**
 * @brief 注册一组固定统计项，返回批量上报凭据。
 *
 * @param tag 统计标签。
 * @param stat_types_spec 使用 `|` 拼接的统计类型列表。
 * @return 批量上报凭据。
 */
MWORKS_EXPORT MoReal register_stats_schema(MoString tag, MoString stat_types_spec);

/**
 * @brief 按注册顺序批量上报同一标签下的统计数据点。
 *
 * @param schema_cred 由 register_stats_schema 返回的凭据。
 * @param current_time 当前时间槽。
 * @param data_points 统计值数组。
 * @param data_point_count 统计值数量。
 */
MWORKS_EXPORT void report_stats_batch(MoReal schema_cred, MoReal current_time,
                                      const MoReal* data_points, MoInteger data_point_count);

/**
 * @brief 获取指定时间槽的统计 JSON 文本。
 *
 * 查询由独立线程执行。查询线程先在异步写入队列中插入提交屏障，
 * 再通过独立 DuckDB connection 读取，因此能看到调用前已经入队的数据，
 * 且不会与写入线程共用 connection。
 *
 * @param slot_selector 槽选择器；NaN 时返回最近完成槽。
 * @return JSON 文本字符串指针。
 */
MWORKS_EXPORT MoString get_slot_stats(MoReal slot_selector);

/**
 * @brief 获取当前运行计划使用的 Parquet 归档绝对路径。
 *
 * 运行结束并成功发布后仍返回最近一次归档路径；尚未开始运行时返回空串。
 */
MWORKS_EXPORT MoString get_stats_archive_path();

/**
 * @brief 手动触发统计数据的存盘操作。
 *
 * 强制异步写入器提交调用前已入队的数据，使独立查询 connection 可见。
 * 不会结束当前运行，也不会生成最终 Parquet 文件。
 */
MWORKS_EXPORT void stats_flush();

/**
 * @brief 将所有剩余统计数据写入磁盘。
 *
 * 仿真结束时调用：提交全部数据、导出一个带唯一运行 ID 的 Parquet 文件，
 * 并以不覆盖已有文件的方式原子发布。成功后删除运行期 DuckDB 临时文件。
 * @return 成功时为 true。导出/发布失败时运行期数据库及查询能力均保留，
 *         可在排除输出路径问题后再次调用重试。
 */
MWORKS_EXPORT MoBoolean stats_flush_all();

}  // extern "C"
