#pragma once
#include "Arcade.h"
#include <string>

namespace Records
{
	struct Totals
	{
		long long games{}, drains{}, ms{}, best{};
	};
	void Load(const std::string& path);
	const Totals& Get(Arcade::Mode mode);
	void ImportBest(Arcade::Mode mode, long long score);
	void Complete(Arcade::Mode mode, long long score, int drains, long long ms);
	bool SaveFailed();
}
