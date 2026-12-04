//===----------------------------------------------------------------------===//
//                         DuckDB
//
// duckdb/storage/table/row_group_reorderer.hpp
//
//
//===----------------------------------------------------------------------===//

#pragma once

#include "duckdb/function/partition_stats.hpp"
#include "duckdb/storage/table/row_group.hpp"
#include "duckdb/storage/table/row_group_order_options.hpp"
#include "duckdb/storage/table/row_group_segment_tree.hpp"
#include "duckdb/storage/table/segment_tree.hpp"

namespace duckdb {

struct OffsetPruningResult {
	idx_t offset_remainder;
	idx_t pruned_row_group_count;
	idx_t leading_null_group_offset;
};

//! What a reorderer does with the row groups the optimizer pruned with an OFFSET (see OffsetPruningState)
enum class OffsetPruningRole : uint8_t {
	//! Follows the decision made for the scan. A follower never skips row groups itself.
	FOLLOW,
	//! Decides for the scan whether the pruned row groups can be skipped, and skips them
	DECIDE,
	//! Decides for the scan that the pruned row groups are not skipped
	DECLINE
};

class RowGroupReorderer {
public:
	RowGroupReorderer(const RowGroupOrderOptions &options_p, TransactionData transaction_p,
	                  OffsetPruningRole offset_pruning_role_p = OffsetPruningRole::FOLLOW);
	optional_ptr<SegmentNode<RowGroup>> GetRootSegment(RowGroupSegmentTree &row_groups);
	optional_ptr<SegmentNode<RowGroup>> GetNextRowGroup(SegmentNode<RowGroup> &row_group);
	//! The number of rows in the row groups that will be scanned (after pruning)
	idx_t ScanRowCount() const;

	static Value RetrieveStat(const BaseStatistics &stats, OrderByStatistics order_by, OrderByColumnType column_type);
	//! Prunes row groups with the offset. pruned_partitions receives the positions in stats of the pruned row groups.
	static OffsetPruningResult GetOffsetAfterPruning(OrderByStatistics order_by, OrderByColumnType column_type,
	                                                 OrderType order_type, OrderByNullType null_order,
	                                                 const StorageIndex &column_idx, idx_t row_offset,
	                                                 vector<PartitionStatistics> &stats, bool has_secondary_order,
	                                                 optional_ptr<vector<idx_t>> pruned_partitions = nullptr);

private:
	static OffsetPruningResult GetOffsetAfterPruningInternal(OrderByStatistics order_by, OrderByColumnType column_type,
	                                                         OrderType order_type, OrderByNullType null_order,
	                                                         const StorageIndex &column_idx, idx_t row_offset,
	                                                         vector<PartitionStatistics> &stats,
	                                                         bool has_secondary_order,
	                                                         vector<idx_t> &pruned_partitions);
	//! Marks the row groups that the scan skips for the offset. Returns whether the pruned row groups are skipped.
	bool SkipOffsetPrunedRowGroups(const vector<reference<SegmentNode<RowGroup>>> &row_groups,
	                               vector<bool> &skip_row_group) const;

private:
	const RowGroupOrderOptions options;
	const TransactionData transaction;
	const OffsetPruningRole offset_pruning_role;

	idx_t offset;
	bool initialized;
	vector<reference<SegmentNode<RowGroup>>> ordered_row_groups;
};

} // namespace duckdb
