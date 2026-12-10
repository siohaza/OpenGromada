#include "logic/logicstack.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// FUNCTION: ALIEN 0x41f7b0
LOGICSTACK::LOGICSTACK() : m_type(0), m_unk0x01{}, m_num(0), m_str()
{
}

LOGICSTACK::~LOGICSTACK() = default;

// FUNCTION: ALIEN 0x4243a0
LOGICSTACK::LOGICSTACK(int p_value) : m_type(2), m_unk0x01{}, m_num(p_value), m_str()
{
}

LOGICSTACK::LOGICSTACK(const STRING& p_value) : m_type(1), m_unk0x01{}, m_num(0), m_str(p_value)
{
}

// FUNCTION: ALIEN 0x4243c0
LOGICSTACK& LOGICSTACK::operator=(const LOGICSTACK& p_other)
{
	if (this != &p_other) {
		m_type = p_other.m_type;
		m_num = p_other.m_num;
		m_str = p_other.m_str;
	}
	return *this;
}

// FUNCTION: ALIEN 0x4243f0
LOGICSTACK::LOGICSTACK(const LOGICSTACK& p_other)
	: m_type(p_other.m_type), m_unk0x01{}, m_num(p_other.m_num), m_str(p_other.m_str)
{
}

// FUNCTION: ALIEN 0x4244b0
char LOGICSTACK::Read(STREAM* p_stream)
{
	p_stream->Read(this, 1);
	if ((m_type & 8) != 0) {
		if ((m_type & 1) != 0) {
			m_str.Read_res(p_stream);
			for (int i = 0; i < (int) strlen(m_str.m_str); ++i) {
				m_str.m_str[i] ^= 0x17;
			}
			return 1;
		}
		else {
			// The saved format is 32-bit; m_num is wider in memory.
			int stored = 0;
			char r = p_stream->Read(&stored, 4);
			m_num = stored;
			return r;
		}
	}
	return 1;
}

// FUNCTION: ALIEN 0x424520
char LOGICSTACK::Write(STREAM* p_stream) const
{
	p_stream->Write(this, 1);
	if ((m_type & 8) != 0) {
		if ((m_type & 1) != 0) {
			for (int i = 0; i < (int) strlen(m_str.m_str); ++i) {
				m_str.m_str[i] ^= 0x17;
			}
			p_stream->Write(m_str.m_str, strlen(m_str.m_str) + 1);
			for (int j = 0; j < (int) strlen(m_str.m_str); ++j) {
				m_str.m_str[j] ^= 0x17;
			}
			return 1;
		}
		else {
			int stored = (int) m_num;
			return p_stream->Write(&stored, 4);
		}
	}
	return 1;
}

// script: Applies binary operator opcodes 6 through 23 to the current stack value.
// FUNCTION: ALIEN 0x4245e0
bool LOGICSTACK::BinarOperator(int p_operation, const LOGICSTACK& p_other)
{
	if ((m_type & 1) && (p_other.m_type & 1)) {
		if (p_operation == 8) {
			m_str += p_other.m_str;
			m_type = 1;
			return true;
		}
		if (p_operation == 13 || p_operation == 20) {
			m_num = (strcmp(m_str.m_str, p_other.m_str.m_str) == 0) == (p_operation == 13);
			m_type = 2;
			return true;
		}
	}

	const auto leftValue = Value();
	const auto rightValue = p_other.Value();
	const int32_t left = static_cast<int32_t>(leftValue);
	const int32_t right = static_cast<int32_t>(rightValue);
	const int32_t shift = right & 31;
	if (p_operation == 7 && right == 0)
		return false;

	switch (p_operation) {
	case 8:
		m_num = static_cast<int32_t>(int64_t(left) + right);
		break;
	case 9:
		m_num = static_cast<int32_t>(int64_t(left) - right);
		break;
	case 19:
		m_num = static_cast<int32_t>(int64_t(left) * right);
		break;
	case 6:
		m_num = right ? static_cast<int32_t>(int64_t(left) / right) : 0x0fffffff;
		break;
	case 7:
		m_num = int64_t(left) % right;
		break;
	case 11:
		m_num = left | right;
		break;
	case 10:
		m_num = left ^ right;
		break;
	case 12:
		m_num = left & right;
		break;
	case 23:
		m_num = static_cast<int32_t>(uint32_t(left) << shift);
		break;
	case 22:
		m_num = left >> shift;
		break;
	case 21:
		m_num = left && right;
		break;
	case 14:
		m_num = left || right;
		break;
	case 16:
		m_num = left < right;
		break;
	case 18:
		m_num = left <= right;
		break;
	case 15:
		m_num = left > right;
		break;
	case 17:
		m_num = left >= right;
		break;
	case 13:
	case 20: {
		const bool equal = leftValue == rightValue;
		m_num = p_operation == 13 ? equal : !equal;
		break;
	}
	default:
		return false;
	}
	m_type = 2;
	return true;
}

// FUNCTION: ALIEN 0x439dd0
LOGICSTACK::LOGICSTACK(const void* p_object) : m_type(18), m_unk0x01{}, m_num((intptr_t) p_object), m_str()
{
	if (!p_object) {
		m_type = 2;
	}
}

// FUNCTION: ALIEN 0x439df0
int LOGICSTACK::Int()
{
	if (m_type & 1) {
		if (m_str.m_str[1] != 'x') {
			return atoi(m_str.m_str);
		}

		int value = 0;
		sscanf(m_str.m_str, "%i", &value);
		return value;
	}
	return m_num;
}

decomp_intptr LOGICSTACK::Value() const
{
	return (m_type & 1) ? m_str.Int() : m_num;
}

void LOGICSTACK::AssignValue(const LOGICSTACK& p_source)
{
	m_type &= 0xaf;
	m_num = p_source.Value();
	if (p_source.m_type & 0x10) {
		m_type |= 0x10;
	}
}

// FUNCTION: ALIEN 0x439e30
STRING* LOGICSTACK::String()
{
	return (m_type & 2) ? &(m_str = Int2Str((int) m_num)) : &m_str;
}

void LOGICSTACK::AddInteger(int p_delta)
{
	m_type &= ~0x10;
	if (m_type & 0x22) {
		m_num = static_cast<int32_t>(int64_t(static_cast<int32_t>(m_num)) + p_delta);
	}
}
