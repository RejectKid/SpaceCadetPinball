#include "pch.h"
#include "Arcade.h"
#include "options.h"
#include "pb.h"
#include "TableEffects.h"
#include "TPinballTable.h"
#include "TPlunger.h"
#include "winmain.h"
#include <sstream>

namespace
{
	using Arcade::Mode;
	constexpr int Duration = 300000;
	constexpr const char* Names[] = {"Classic", "Endless", "Time Attack", "Multiball Madness"};
	Mode selected = Mode::Classic;
	struct Session
	{
		Mode mode{};
		bool started{}, finished{}, launched{};
		double elapsed{};
		int drains{}, extras{}, nextFeed{};
	} run;

	long long Score()
	{
		return pb::MainTable->CurScoreE9 * 1000000000LL + pb::MainTable->CurScore;
	}

	std::string Key(Mode mode)
	{
		return std::string("ArcadeScores.") + Names[static_cast<int>(mode)];
	}

	std::vector<long long> Scores(Mode mode)
	{
		std::istringstream input(options::GetSetting(Key(mode), ""));
		std::vector<long long> scores;
		long long score;
		while (scores.size() < 5 && input >> score && score >= 0)
			scores.push_back(score);
		return scores;
	}

	void Finish()
	{
		if (!run.started || run.finished)
			return;
		run.finished = true;
		pb::mode_change(GameModes::GameOver);
		TableEffects::Reset();
		if (pb::MainTable->CheatsUsed)
			return;

		auto scores = Scores(run.mode);
		scores.push_back(Score());
		std::sort(scores.rbegin(), scores.rend());
		std::ostringstream output;
		for (size_t i = 0; i < scores.size() && i < 5; ++i)
			output << scores[i] << ' ';
		options::SetSetting(Key(run.mode), output.str());
	}
}

void Arcade::FinishEndless()
{
	if (run.mode == Mode::Endless)
		Finish();
}

bool Arcade::Active()
{
	return run.mode != Mode::Classic;
}

bool Arcade::Unlimited()
{
	return run.mode == Mode::Endless || run.mode == Mode::TimeAttack;
}

void Arcade::Start(Mode mode)
{
	selected = mode;
	winmain::new_game();
}

void Arcade::Replay(bool demo)
{
	if (demo)
		selected = Mode::Classic;
	auto table = pb::MainTable;
	if (selected != run.mode && table->LightShowTimer)
		table->Message(MessageCode::Reset, 0);
	// NewGame can finalize the previous game synchronously. Keep its rules until then.
	table->Message(MessageCode::NewGame, selected == Mode::Classic ? static_cast<float>(options::Options.Players) : 1.f);
	run = {};
	run.mode = selected;
	if (Unlimited())
		table->ChangeBallCount(0);
}

void Arcade::Fed()
{
	if (!Active() || run.finished)
		return;
	run.started = true;
	if (pb::MainTable->MultiballCount == 1)
	{
		run.extras = 2;
		run.launched = false;
	}
	run.nextFeed = pb::time_ticks + 1200;
}

void Arcade::Launched()
{
	if (run.mode == Mode::Multiball && !run.launched)
	{
		run.launched = true;
		run.nextFeed = pb::time_ticks + 1200;
	}
}

void Arcade::Drained()
{
	if (Active() && !run.finished)
		++run.drains;
}

float Arcade::LimitFrame(float ms)
{
	if (run.finished)
		return 0;
	if (run.started && run.mode == Mode::TimeAttack)
		return std::min(ms, static_cast<float>(Duration - run.elapsed));
	return ms;
}

void Arcade::Advance(float ms)
{
	if (run.started && !run.finished)
		run.elapsed += ms;
}

void Arcade::AfterFrame()
{
	if (!run.started || run.finished)
		return;
	if (run.mode == Mode::TimeAttack && run.elapsed >= Duration - 0.0001)
	{
		run.elapsed = Duration;
		Finish();
	}
	else if (run.mode == Mode::Multiball && run.launched && run.extras && pb::time_ticks >= run.nextFeed)
	{
		auto table = pb::MainTable;
		if (table->MultiballCount > 0 && table->MultiballCount < 3 && !table->TiltLockFlag &&
			!table->BallCountInRect(table->PlungerPosition, table->CollisionCompOffset * 2))
		{
			--run.extras;
			run.nextFeed = pb::time_ticks + 1200;
			table->Plunger->Message(MessageCode::PlungerRelaunchBall, 0);
		}
	}
}

void Arcade::GameOver()
{
	if (run.mode == Mode::Multiball)
		Finish();
}

void Arcade::Menu()
{
	if (ImGui::BeginMenu("Start mode"))
	{
		for (int i = 0; i < 4; ++i)
			if (ImGui::MenuItem(Names[i], nullptr, selected == static_cast<Mode>(i)))
				Start(static_cast<Mode>(i));
		ImGui::EndMenu();
	}
	if (run.mode == Mode::Endless && !run.finished && ImGui::MenuItem("Finish Endless", nullptr, false, run.started))
		FinishEndless();
	if (ImGui::BeginMenu("Mode scores"))
	{
		for (int i = 1; i < 4; ++i)
		{
			ImGui::TextUnformatted(Names[i]);
			auto scores = Scores(static_cast<Mode>(i));
			if (scores.empty())
				ImGui::TextDisabled("No completed runs");
			int rank = 0;
			for (auto score : scores)
				ImGui::Text("%d.  %lld", ++rank, score);
		}
		ImGui::EndMenu();
	}
}

void Arcade::Status()
{
	if (!Active())
		return;
	int seconds = run.mode == Mode::TimeAttack ? static_cast<int>(ceil((Duration - run.elapsed) / 1000)) :
		static_cast<int>(run.elapsed / 1000);
	ImGui::Text("%s  %d:%02d  |  %d drains  |  %lld%s", Names[static_cast<int>(run.mode)],
		seconds / 60, seconds % 60, run.drains, Score(), run.finished ? "  Finished" : "");
	if (pb::MainTable->CheatsUsed)
		ImGui::TextDisabled("Unranked");
}
