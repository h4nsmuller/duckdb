#include "duckdb/planner/expression/bound_constant_expression.hpp"
#include "duckdb/common/types/hash.hpp"
#include "duckdb/common/type_visitor.hpp"
#include "duckdb/common/value_operations/value_operations.hpp"
#include "duckdb/common/vector_operations/vector_operations.hpp"

namespace duckdb {

BoundConstantExpression::BoundConstantExpression(Value value_p)
    : Expression(ExpressionType::VALUE_CONSTANT, ExpressionClass::BOUND_CONSTANT, value_p.type()),
      value(std::move(value_p)) {
}

BoundConstantExpression::BoundConstantExpression(Value value_p, Identifier alias_p, QueryLocation location)
    : BoundConstantExpression(std::move(value_p)) {
	alias = std::move(alias_p);
	query_location = location;
}

unique_ptr<Expression> BoundConstantExpression::WithValue(Value new_value) const {
	return make_uniq<BoundConstantExpression>(std::move(new_value), alias, query_location);
}

void BoundConstantExpression::SetReturnType(LogicalType type) {
	D_ASSERT(value.type() == type);
	value = value.WithType(type);
	return_type = std::move(type);
}

string BoundConstantExpression::ToString() const {
	return value.ToSQLString();
}

//! The children of a nested value (STRUCT / UNION fields, LIST / MAP entries, ARRAY elements)
static optional_ptr<const vector<Value>> NestedChildren(const Value &value) {
	switch (value.type().InternalType()) {
	case PhysicalType::STRUCT:
		return &StructValue::GetChildren(value);
	case PhysicalType::LIST:
		return &ListValue::GetChildren(value);
	case PhysicalType::ARRAY:
		return &ArrayValue::GetChildren(value);
	default:
		return nullptr;
	}
}

//! Two constants are the same expression if their values have the same representation. VARIANT values compare by
//! meaning - 1::TINYINT and 1::INTEGER are equal - but as constants they are different: variant_typeof tells them
//! apart, and they hash differently. Vectors compare a VARIANT as the STRUCT it is stored as. INTERVALs that are
//! only not distinct after normalization (e.g. INTERVAL 1 MONTH vs INTERVAL 30 DAY) can have different effects in
//! expressions - DATE '2008-05-17' + INTERVAL 1 MONTH is 2008-06-17, but + INTERVAL 30 DAY is 2008-06-16 - so
//! they compare by their raw (months, days, micros) fields, not by normalized equality. FLOAT and DOUBLE values
//! that are not distinct can differ as well - 0.0 and -0.0, NaNs of both signs: signbit tells them apart - so they
//! compare by their bits. A nested value compares its children the same way.
static bool SameRepresentation(const Value &left, const Value &right) {
	auto &type = left.type();
	auto has_raw_fields = [](const LogicalType &child_type) {
		switch (child_type.id()) {
		case LogicalTypeId::INTERVAL:
		case LogicalTypeId::FLOAT:
		case LogicalTypeId::DOUBLE:
			return true;
		default:
			return false;
		}
	};
	if (!TypeVisitor::Contains(type, has_raw_fields)) {
		if (!TypeVisitor::Contains(type, LogicalTypeId::VARIANT)) {
			return !ValueOperations::DistinctFrom(left, right);
		}
		Vector left_vector(left, count_t(1));
		Vector right_vector(right, count_t(1));
		return VectorOperations::NotDistinctFrom(left_vector, right_vector, nullptr, 1, nullptr, nullptr) == 1;
	}
	if (left.IsNull() || right.IsNull()) {
		return left.IsNull() == right.IsNull();
	}
	switch (type.id()) {
	case LogicalTypeId::INTERVAL:
		return left.GetValueUnsafe<interval_t>().SameFields(right.GetValueUnsafe<interval_t>());
	case LogicalTypeId::FLOAT: {
		auto left_value = left.GetValueUnsafe<float>();
		auto right_value = right.GetValueUnsafe<float>();
		return Load<uint32_t>(const_data_ptr_cast(&left_value)) == Load<uint32_t>(const_data_ptr_cast(&right_value));
	}
	case LogicalTypeId::DOUBLE: {
		auto left_value = left.GetValueUnsafe<double>();
		auto right_value = right.GetValueUnsafe<double>();
		return Load<uint64_t>(const_data_ptr_cast(&left_value)) == Load<uint64_t>(const_data_ptr_cast(&right_value));
	}
	default:
		break;
	}
	auto left_children = NestedChildren(left);
	auto right_children = NestedChildren(right);
	if (!left_children || !right_children) {
		return !ValueOperations::DistinctFrom(left, right);
	}
	if (left_children->size() != right_children->size()) {
		return false;
	}
	for (idx_t i = 0; i < left_children->size(); i++) {
		if (!SameRepresentation((*left_children)[i], (*right_children)[i])) {
			return false;
		}
	}
	return true;
}

bool BoundConstantExpression::Equals(const BaseExpression &other_p) const {
	if (!Expression::Equals(other_p)) {
		return false;
	}
	auto &other = other_p.Cast<BoundConstantExpression>();
	if (value.type() != other.value.type()) {
		return false;
	}
	return SameRepresentation(value, other.value);
}

hash_t BoundConstantExpression::Hash() const {
	hash_t result = Expression::Hash();
	if (value.type().id() == LogicalTypeId::INTERVAL && !value.IsNull()) {
		// Hash by the raw (months, days, micros) fields: Value::Hash normalizes first, which would put intervals
		// that are only equal after normalization in the same bucket and make Equals the deciding factor
		auto interval = value.GetValueUnsafe<interval_t>();
		return CombineHash(duckdb::Hash(interval.months) ^ duckdb::Hash(interval.days) ^ duckdb::Hash(interval.micros),
		                   result);
	}
	return CombineHash(value.Hash(), result);
}

unique_ptr<Expression> BoundConstantExpression::Copy() const {
	auto copy = make_uniq<BoundConstantExpression>(value);
	copy->CopyProperties(*this);
	return std::move(copy);
}

} // namespace duckdb
