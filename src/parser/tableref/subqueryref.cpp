#include "duckdb/parser/tableref/subqueryref.hpp"

#include "duckdb/common/limits.hpp"
#include "duckdb/parser/expression/star_expression.hpp"
#include "duckdb/parser/query_node/select_node.hpp"
#include "duckdb/parser/tableref/expressionlistref.hpp"

namespace duckdb {

//! Returns the VALUES list if the subquery is exactly the select node that the parser makes of a VALUES clause
static optional_ptr<const ExpressionListRef> GetValuesClause(const SelectStatement &subquery) {
	if (subquery.node->type != QueryNodeType::SELECT_NODE) {
		return nullptr;
	}
	auto &node = subquery.node->Cast<SelectNode>();
	if (!node.from_table || node.from_table->type != TableReferenceType::EXPRESSION_LIST) {
		return nullptr;
	}
	if (node.select_list.size() != 1 || !node.select_list[0]->GetAlias().empty() ||
	    !node.select_list[0]->Equals(StarExpression())) {
		return nullptr;
	}
	if (node.where_clause || !node.groups.group_expressions.empty() || !node.groups.grouping_sets.empty() ||
	    node.having || node.qualify || node.sample || node.aggregate_handling != AggregateHandling::STANDARD_HANDLING ||
	    !node.modifiers.empty() || !node.cte_map.map.empty()) {
		return nullptr;
	}
	auto &values = node.from_table->Cast<ExpressionListRef>();
	if (values.alias != "valueslist" || values.sample || !values.expected_names.empty() ||
	    !values.column_name_alias.empty()) {
		return nullptr;
	}
	return values;
}

string SubqueryRef::ToString() const {
	return ToString(false);
}

string SubqueryRef::ToString(bool first_from_item) const {
	if (lateral == SubqueryLateralType::FROM_CLAUSE_WRAPPER && subquery->node->type == QueryNodeType::SELECT_NODE) {
		// print the parenthesized FROM item this wrapper was created for, so that it re-parses to the same wrapper
		auto &node = subquery->node->Cast<SelectNode>();
		if (node.from_table && !node.where_clause && node.modifiers.empty()) {
			return BaseToString("(" + node.from_table->ToString() + ")", column_name_alias);
		}
	}
	// an unrecorded subquery may have been written with LATERAL, which is a no-op if it is not correlated
	bool print_lateral = lateral == SubqueryLateralType::EXPLICIT ||
	                     (lateral == SubqueryLateralType::UNRECORDED && !sample && !first_from_item);
	string lateral_prefix = print_lateral ? "LATERAL " : "";
	auto values = GetValuesClause(*subquery);
	if (values && alias == values->alias && column_name_alias.empty()) {
		// this is the subquery that the printed form of a VALUES clause, (VALUES ...) AS valueslist, parses to:
		// print that form again instead of adding one more subquery around it for every print and parse
		return lateral_prefix + values->ToString() + SampleToString();
	}
	string result = lateral_prefix + "(" + subquery->ToString() + ")";
	return BaseToString(result, column_name_alias);
}

SubqueryRef::SubqueryRef() : TableRef(TableReferenceType::SUBQUERY) {
}

SubqueryRef::SubqueryRef(unique_ptr<SelectStatement> subquery_p, Identifier alias_p)
    : TableRef(TableReferenceType::SUBQUERY), subquery(std::move(subquery_p)) {
	this->alias = std::move(alias_p);
}

bool SubqueryRef::Equals(const TableRef &other_p) const {
	if (!TableRef::Equals(other_p)) {
		return false;
	}
	auto &other = other_p.Cast<SubqueryRef>();
	return lateral == other.lateral && subquery->Equals(*other.subquery);
}

unique_ptr<TableRef> SubqueryRef::Copy() {
	auto copy = make_uniq<SubqueryRef>(unique_ptr_cast<SQLStatement, SelectStatement>(subquery->Copy()), alias);
	copy->column_name_alias = column_name_alias;
	copy->lateral = lateral;
	CopyProperties(*copy);
	return std::move(copy);
}

} // namespace duckdb
