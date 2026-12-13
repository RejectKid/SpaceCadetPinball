#pragma once

namespace Arcade
{
	enum class Mode { Classic, Endless, TimeAttack, Multiball };
	bool Active();
	bool Unlimited();
	void LoadRecords(const char* path);
	Mode Selected();
	void Start(Mode mode);
	void Replay(bool demo);
	void Fed();
	void Drained();
	float LimitFrame(float ms);
	void Advance(float ms);
	void AfterFrame();
	void GameOver();
	bool CanFinishEndless();
	void FinishEndless();
	void Launched();
	void Menu();
	void Status();
}
