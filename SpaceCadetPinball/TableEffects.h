#pragma once

struct render_sprite;

namespace TableEffects
{
	void Menu();
	void Reset();
	void Shutdown();
	void Hit(const render_sprite& bumper, int points);
	void Update(const std::vector<render_sprite*>& balls);
	void Shake(int& x, int& y);
	void Draw(const std::vector<render_sprite*>& sprites, int offsetX, int offsetY);
}
