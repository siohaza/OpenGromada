#include "logic/logic.h"

#include "platform/paths.h"
#include "util/fstream.h"
#include "util/named_list_struct_logicvar.h"

#include <SDL3/SDL_stdinc.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

// FUNCTION: ALIEN 0x41f7d0
int LOGIC::Load(const STRING& p_name)
{
	const char* extension = std::strrchr(p_name.m_str, '.');
	const bool compiled = extension && SDL_strcasecmp(extension, ".lgd") == 0;
	FSTREAM stream;
	stream.m_file = *p_name.m_str ? Platform_FOpen(p_name.m_str, "rb") : nullptr;
	Release();
	m_name = p_name;
	if (!stream.m_file) {
		Error(7, empty_str, 0);
		return 1;
	}
	const int fileSize = compat_filelength(stream.m_file);
	if (fileSize < 4 || fileSize > 64 * 1024 * 1024) {
		RuntimeError("invalid compiled script size", fileSize);
		return 1;
	}
	std::vector<char> bytes(fileSize);
	if (fread(bytes.data(), 1, bytes.size(), stream.m_file) != bytes.size()) {
		RuntimeError("truncated compiled script", fileSize);
		return 1;
	}
	const int stackCount = LOGIC_BYTECODE::ReadInt32(bytes.data());
	if (!compiled && (stackCount & 0xff000000))
		return LoadLGC(m_name);
	const int result = LoadLegacyLgd(bytes);
	if (result != 0) {
		const int offset = m_runtimeOffset;
		Release();
		m_runtimeOffset = offset;
		m_runtimeFault = true;
	}
	return result;
}

int LOGIC::LoadLegacyLgd(std::span<const char> bytes)
{
	const int stackCount = LOGIC_BYTECODE::ReadInt32(bytes.data());
	size_t offset = 4;
	auto require = [&](size_t count) {
		if (count <= bytes.size() - offset)
			return true;
		m_runtimeOffset = int(offset);
		RuntimeError("truncated LGD field", int(count));
		return false;
	};
	auto readString = [&](STRING& out) {
		const char* begin = bytes.data() + offset;
		const char* end = (const char*) memchr(begin, 0, bytes.size() - offset);
		if (!end) {
			m_runtimeOffset = int(offset);
			RuntimeError("unterminated LGD string");
			return false;
		}
		out = begin;
		offset += size_t(end - begin) + 1;
		return true;
	};
	if (stackCount < 0 || size_t(stackCount) > bytes.size() - offset) {
		RuntimeError("invalid LGD stack count", stackCount);
		return 1;
	}
	m_stack.Expand(stackCount);
	m_stack.m_n = stackCount;
	for (int i = 0; i < stackCount; ++i) {
		if (!require(1))
			return 1;
		LOGICSTACK& item = ((LOGICSTACK*) m_stack.m_data)[i];
		item.m_type = bytes[offset++];
		if (!(item.m_type & 8))
			continue;
		if (item.m_type & 1) {
			if (!readString(item.m_str))
				return 1;
			for (size_t j = 0, n = strlen(item.m_str.m_str); j < n; ++j)
				item.m_str.m_str[j] ^= 0x17;
		}
		else {
			if (!require(4))
				return 1;
			item.m_num = LOGIC_BYTECODE::ReadInt32(bytes.data() + offset);
			offset += 4;
		}
	}
	if (!require(4))
		return 1;
	const int variableCount = LOGIC_BYTECODE::ReadInt32(bytes.data() + offset);
	offset += 4;
	if (variableCount < 0 || size_t(variableCount) > (bytes.size() - offset) / 21) {
		RuntimeError("invalid LGD symbol count", variableCount);
		return 1;
	}
	m_variables.Expand(variableCount);
	m_variables.m_n = variableCount;
	for (int i = 0; i < variableCount; ++i) {
		auto& symbol = m_variables.m_data[i];
		if (!readString(symbol.m_name) || !require(20))
			return 1;
		const char* record = bytes.data() + offset;
		symbol.m_var.m_flag = record[0];

		symbol.m_var.m_a = LOGIC_BYTECODE::ReadInt32(record + 8);
		symbol.m_var.m_type = LOGIC_BYTECODE::ReadInt32(record + 12);
		symbol.m_var.m_extra = LOGIC_BYTECODE::ReadInt32(record + 16);
		offset += 20;
	}
	for (int i = 0; i < variableCount; ++i) {
		if (!readString(m_variables.m_data[i].m_var.m_value))
			return 1;
	}
	if (!require(4))
		return 1;
	m_stackPos = LOGIC_BYTECODE::ReadInt32(bytes.data() + offset);
	offset += 4;
	if (m_stackPos < 0) {
		RuntimeError("negative bytecode size", m_stackPos);
		return 1;
	}
	if (!require(size_t(m_stackPos)))
		return 1;
	m_stackData = new char[m_stackPos];
	memcpy(m_stackData, bytes.data() + offset, m_stackPos);
	for (int i = 0; i < m_variables.m_n; ++i) {
		if (!strcmp(m_variables.GetName(i), "main"))
			m_main = i;
	}
	RebuildExternalSignatures();
	return 0;
}
