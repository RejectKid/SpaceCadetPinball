#pragma once

namespace TexturePacks
{
	void Load(const char* basePath);
	void Menu();
	Mix_Chunk* SoundForGroup(int groupIndex, Mix_Chunk* original);
	void Clear();
}
