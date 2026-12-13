#pragma once

namespace FrontEnd
{
	void Open(bool startup);
	bool Visible();
	void Draw();
	bool Event(const SDL_Event& event);
	void Scoreboard();
}
