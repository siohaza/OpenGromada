#ifndef ACT_H
#define ACT_H

#include "util/decomp.h"

class ACT {
public:
	ACT() {}

	ACT(int p_cmd, decomp_intptr p_a, decomp_intptr p_b, decomp_intptr p_c)
	{
		m_cmd = p_cmd;
		m_a = p_a;
		m_b = p_b;
		m_c = p_c;
	}

	ACT(const ACT& p_other)
	{
		m_cmd = p_other.m_cmd;
		m_a = p_other.m_a;
		m_b = p_other.m_b;
		m_c = p_other.m_c;
	}
	ACT& operator=(const ACT&) = default;

	int operator==(const ACT& p_other) const
	{
		return m_cmd == p_other.m_cmd && m_a == p_other.m_a && m_b == p_other.m_b && m_c == p_other.m_c;
	}

	union {
		int m_cmd; // 0x00
		unsigned char m_cmdByte;
	};

	decomp_intptr m_a; // 0x04
	decomp_intptr m_b; // 0x08
	decomp_intptr m_c; // 0x0c
};

// VTABLE: ALIEN 0x47a87c

class LIST_ACT {
public:
	LIST_ACT() : m_data(0)
	{
		m_n = 0;
		m_max = 0;
	}
	virtual ~LIST_ACT()
	{
		delete[] m_data;
		m_data = 0;
		m_n = 0;
	}

	int m_n;     // 0x04
	int m_max;   // 0x08
	ACT* m_data; // 0x0c

	void Release()
	{
		ACT* data = m_data;
		m_max = 0;
		m_n = 0;
		delete[] data;
		m_data = 0;
	}

	void Expand(int p_max);
	void SetNumber(int p_n);
	void Insert(ACT p_act);
	void InsertFirst(ACT p_act);
	void InsertBefore(int p_idx, ACT p_act);
	int Location(const ACT& p_act) const
	{
		int i = m_n;
		if (i) {
			ACT* item = m_data + i;
			do {
				--item;
				--i;
				if (*item == p_act) {
					return i;
				}
			} while (i);
		}
		return -1;
	}
};

inline constexpr int STOP_ACTION_STACK = 73;

// SYNTHETIC: ALIEN 0x446b70
// LIST_ACT::`scalar deleting destructor'

#endif
