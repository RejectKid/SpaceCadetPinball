#include "pch.h"
#include "Records.h"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace
{
	std::filesystem::path directory;
	long long generation;
	Records::Totals totals[4];
	bool saveFailed;

	auto Path(int slot)
	{
		return directory / (slot ? "career-1.dat" : "career-0.dat");
	}

	uint32_t Checksum(const std::string& text)
	{
		uint32_t hash = 2166136261u;
		for (unsigned char c : text)
			hash = (hash ^ c) * 16777619u;
		return hash;
	}

	void Read(int slot)
	{
		std::ifstream file(Path(slot), std::ios::binary | std::ios::ate);
		if (!file || file.tellg() > 1024)
			return;
		file.seekg(0);
		std::string payload;
		uint32_t hash;
		if (!std::getline(file, payload) || !(file >> hash) || hash != Checksum(payload))
			return;
		std::istringstream input(payload);
		std::string version;
		long long id;
		Records::Totals candidate[4];
		if (!(input >> version >> id) || version != "career1" || id <= generation || id % 2 != slot)
			return;
		for (auto& entry : candidate)
		{
			if (!(input >> entry.games >> entry.drains >> entry.ms >> entry.best) ||
				entry.games < 0 || entry.drains < 0 || entry.ms < 0 || entry.best < 0)
				return;
		}
		std::copy_n(candidate, 4, totals);
		generation = id;
	}

	void Save()
	{
		// Only overwrite the older slot. A partial write leaves the last valid save intact.
		auto id = generation + 1;
		std::ostringstream text;
		text << "career1 " << id;
		for (const auto& entry : totals)
			text << ' ' << entry.games << ' ' << entry.drains << ' ' << entry.ms << ' ' << entry.best;
		auto payload = text.str();
		std::ofstream file(Path(id % 2), std::ios::binary);
		file << payload << '\n' << Checksum(payload);
		file.close();
		saveFailed = !file;
		if (!saveFailed)
			generation = id;
	}
}

void Records::Load(const std::string& path)
{
	directory = std::filesystem::u8path(path);
	generation = 0;
	saveFailed = false;
	std::fill_n(totals, 4, Totals{});
	Read(0);
	Read(1);
}

const Records::Totals& Records::Get(Arcade::Mode mode)
{
	return totals[static_cast<int>(mode)];
}

void Records::ImportBest(Arcade::Mode mode, long long score)
{
	auto& entry = totals[static_cast<int>(mode)];
	entry.best = std::max(entry.best, score);
}

void Records::Complete(Arcade::Mode mode, long long score, int drains, long long ms)
{
	auto& entry = totals[static_cast<int>(mode)];
	++entry.games;
	entry.drains += drains;
	entry.ms += ms;
	ImportBest(mode, score);
	Save();
}

bool Records::SaveFailed()
{
	return saveFailed;
}
