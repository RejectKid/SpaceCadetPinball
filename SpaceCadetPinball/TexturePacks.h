#pragma once

struct render_sprite;

namespace TexturePacks
{
	void Load(const char* basePath);
	void Menu();
	bool Theme(const std::string& id);
	void DrawSprites(const std::vector<render_sprite*>& sprites, const std::vector<render_sprite*>& balls,
	                 int offsetX, int offsetY);
	Mix_Chunk* SoundForGroup(int groupIndex, Mix_Chunk* original);
	void Clear();
}
