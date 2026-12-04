//===----------------------------------------------------------------------===//
//                         DuckDB
//
// duckdb/storage/table/row_group_order_options.hpp
//
//
//===----------------------------------------------------------------------===//

#pragma once

#include "duckdb/common/enums/order_type.hpp"
#include "duckdb/common/mutex.hpp"
#include "duckdb/common/optional_idx.hpp"
#include "duckdb/common/shared_ptr.hpp"
#include "duckdb/storage/storage_index.hpp"

namespace duckdb {
class Serializer;
class Deserializer;

enum class OrderByStatistics : uint8_t { MIN, MAX };
enum class OrderByColumnType : uint8_t { NUMERIC, STRING };

//! Shared by a scan that can skip the row groups the optimizer pruned with an OFFSET and by the operator that applies
//! the rest of that OFFSET. Statistics and row counts can change between planning and scanning (writes of the same
//! statement, commits of other transactions), so the scan decides whether to skip when it starts, against the row
//! groups and the snapshot that it scans. If it does not skip, the operator applies the complete OFFSET.
class OffsetPruningState {
public:
	explicit OffsetPruningState(idx_t pruned_row_count_p) : pruned_row_count(pruned_row_count_p) {
	}

	//! Called by the scan when it starts. Returns whether the scan has to skip the pruned row groups.
	bool Resolve(bool can_skip) {
		lock_guard<mutex> guard(lock);
		if (decision == Decision::NEVER_SKIPPED) {
			return false;
		}
		decision = can_skip ? Decision::SKIPPED : Decision::NOT_SKIPPED;
		return can_skip;
	}

	//! Whether the scan skips the pruned row groups.
	//! If the scan has not started yet it will not skip them afterwards either.
	bool IsSkipped() {
		lock_guard<mutex> guard(lock);
		if (decision == Decision::UNDECIDED) {
			decision = Decision::NEVER_SKIPPED;
		}
		return decision == Decision::SKIPPED;
	}

	//! The number of rows the OFFSET still has to skip on top of the pruned offset
	idx_t UnprunedRowCount() {
		return IsSkipped() ? 0 : pruned_row_count;
	}

private:
	enum class Decision : uint8_t { UNDECIDED, SKIPPED, NOT_SKIPPED, NEVER_SKIPPED };

	//! The number of rows in the row groups that were pruned with the offset
	const idx_t pruned_row_count;
	mutex lock;
	Decision decision = Decision::UNDECIDED;
};

struct RowGroupOrderOptions {
	RowGroupOrderOptions(const StorageIndex &column_idx_p, OrderByStatistics order_by_p, OrderType order_type_p,
	                     OrderByNullType null_order_p, OrderByColumnType column_type_p,
	                     optional_idx row_limit_p = optional_idx(), idx_t row_group_offset_p = 0,
	                     idx_t leading_null_group_offset_p = 0, idx_t row_offset_p = 0, idx_t pruned_row_count_p = 0,
	                     bool has_secondary_order_p = false)
	    : column_idx(column_idx_p), order_by(order_by_p), order_type(order_type_p), null_order(null_order_p),
	      column_type(column_type_p), row_limit(row_limit_p), row_group_offset(row_group_offset_p),
	      leading_null_group_offset(leading_null_group_offset_p), row_offset(row_offset_p),
	      pruned_row_count(pruned_row_count_p), has_secondary_order(has_secondary_order_p) {
	}

	const StorageIndex column_idx;
	const OrderByStatistics order_by;
	const OrderType order_type;
	const OrderByNullType null_order;
	const OrderByColumnType column_type;
	//! The number of rows the scan has to produce in order: the LIMIT plus the offset left after pruning
	const optional_idx row_limit;
	//! The number of row groups (and of leading NULL-only row groups) the optimizer pruned with the OFFSET. This is
	//! what the plan expects: which row groups are skipped is decided when the scan starts (see OffsetPruningState).
	const idx_t row_group_offset;
	const idx_t leading_null_group_offset;
	//! The OFFSET before pruning
	const idx_t row_offset;
	//! The number of rows in the pruned row groups: the amount the OFFSET was reduced by
	const idx_t pruned_row_count;
	//! Whether the order has more columns than the one the row groups are ordered by
	const bool has_secondary_order;
	//! Set when the physical plan is created. Without it the scan does not skip the pruned row groups.
	shared_ptr<OffsetPruningState> offset_pruning_state;

	void Serialize(Serializer &serializer) const;
	static unique_ptr<RowGroupOrderOptions> Deserialize(Deserializer &deserializer);
};

} // namespace duckdb
