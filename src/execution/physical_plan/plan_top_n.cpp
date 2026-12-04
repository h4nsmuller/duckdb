#include "duckdb/execution/operator/order/physical_top_n.hpp"
#include "duckdb/execution/physical_plan_generator.hpp"
#include "duckdb/planner/operator/logical_top_n.hpp"
#include "duckdb/storage/table/row_group_order_options.hpp"

namespace duckdb {

PhysicalOperator &PhysicalPlanGenerator::CreatePlan(LogicalTopN &op) {
	D_ASSERT(op.children.size() == 1);
	shared_ptr<OffsetPruningState> offset_pruning;
	if (op.unpruned_offset.IsValid()) {
		// the scan decides when it starts whether it skips the row groups the offset was reduced for
		offset_pruning = LinkOffsetPruning(op);
		if (!offset_pruning) {
			op.offset = op.unpruned_offset.GetIndex();
		}
	}
	auto &plan = CreatePlanRecursive(*op.children[0]);
	auto &top_n =
	    Make<PhysicalTopN>(context, op.types, std::move(op.orders), NumericCast<idx_t>(op.limit),
	                       NumericCast<idx_t>(op.offset), std::move(op.dynamic_filter), op.estimated_cardinality);
	top_n.Cast<PhysicalTopN>().offset_pruning = std::move(offset_pruning);
	top_n.children.push_back(plan);
	return top_n;
}

} // namespace duckdb
