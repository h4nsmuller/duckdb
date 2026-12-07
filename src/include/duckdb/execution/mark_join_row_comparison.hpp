//===----------------------------------------------------------------------===//
//                         DuckDB
//
// duckdb/execution/mark_join_row_comparison.hpp
//
//
//===----------------------------------------------------------------------===//

#pragma once

#include "duckdb/common/enums/expression_type.hpp"
#include "duckdb/common/types/data_chunk.hpp"

namespace duckdb {

struct MarkJoinRowComparison {
	static void Compare(const Vector &left, const Vector &right, ExpressionType comparison_type, Vector &result);
	static void CompareEquality(const Vector &left, idx_t left_row, idx_t left_count, const Vector &right,
	                            idx_t right_count, bool row_is_false[], bool row_is_unknown[]);
	//! CompareEquality row by row: left[row] against right[row] for the first count rows of two flat vectors
	static void CompareEqualityPairwise(const Vector &left, const Vector &right, idx_t count, bool row_is_false[],
	                                    bool row_is_unknown[]);
};

} // namespace duckdb
