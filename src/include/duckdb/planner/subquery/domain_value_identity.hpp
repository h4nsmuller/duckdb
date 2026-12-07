//===----------------------------------------------------------------------===//
//                         DuckDB
//
// duckdb/planner/subquery/domain_value_identity.hpp
//
//===----------------------------------------------------------------------===//

#pragma once

#include "duckdb/common/vector.hpp"
#include "duckdb/planner/column_binding.hpp"

namespace duckdb {
class ClientContext;
class Expression;

//! Whether the expression reads the given columns only as operands of comparisons, which answer alike for two values
//! of one group of a duplicate-eliminated domain (0.0 and -0.0, 1 month and 30 days), or through a cast that does.
//! A subquery that is not planned yet reads its correlated columns in ways this cannot see.
bool ExpressionOnlyComparesColumns(ClientContext &context, const Expression &expr,
                                   const vector<ColumnBinding> &columns);

} // namespace duckdb
