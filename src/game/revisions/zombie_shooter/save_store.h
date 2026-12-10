#pragma once

#include <string>
#include <utility>
#include <vector>

namespace ZombieShooter
{

struct SavedArgument {
	std::string m_key;
	bool m_isString = false;
	int m_int = 0;
	std::string m_str;
};
struct SavedUser {
	std::string m_name;
	int m_slot = -1;
	std::vector<SavedArgument> m_args;
	std::vector<std::pair<int, std::vector<SavedArgument>>> m_levels;
};
struct SavedRecord {
	std::string m_name;
	int m_score = 0;
	int m_type = 0;
	bool m_unverified = false;
};
struct SaveStore {
	bool m_loaded = false;
	bool m_writeBlocked = false;
	int m_current = -1;
	std::vector<SavedUser> m_users;
	std::vector<SavedArgument> m_global;
	std::vector<SavedArgument> m_level;
	std::vector<SavedRecord> m_records;
};

int LoadNativeStore(SaveStore& p_store);
bool SaveNativeStore(SaveStore& p_store);
int LoadNativeLevel(int p_slot, int p_level, std::vector<SavedArgument>& p_bank);
bool DeleteNativeUser(int p_slot);
int FreeNativeSlot(const SaveStore& p_store);

}
