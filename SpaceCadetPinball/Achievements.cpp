#include "pch.h"
#include "Achievements.h"
#include "Records.h"
#include "options.h"
#include "winmain.h"
#include <array>

namespace
{
	struct Goal
	{
		const char* name;
		const char* metric;
		long long value, target;
	};

	struct Palette
	{
		const char* name;
		int required;
		ColorRgba ball, sparks;
	};

	const Palette palettes[] = {
		{"Theme colors", 0, ColorRgba{}, ColorRgba{}},
		{"Aurora", 5, ColorRgba{65, 255, 167, 255}, ColorRgba{166, 97, 255, 255}},
		{"Afterburner", 10, ColorRgba{255, 89, 33, 255}, ColorRgba{255, 221, 69, 255}},
		{"Ice storm", 15, ColorRgba{179, 247, 255, 255}, ColorRgba{79, 135, 255, 255}},
		{"Supernova", 20, ColorRgba{255, 69, 172, 255}, ColorRgba{81, 250, 239, 255}},
		{"Solar gold", 25, ColorRgba{255, 214, 76, 255}, ColorRgba{255, 252, 217, 255}}
	};

	bool visible, resumeOnClose;
	int unlocked;

	auto Goals()
	{
		using Mode = Arcade::Mode;
		const auto& c = Records::Get(Mode::Classic);
		const auto& e = Records::Get(Mode::Endless);
		const auto& t = Records::Get(Mode::TimeAttack);
		const auto& m = Records::Get(Mode::Multiball);
		auto minutes = (c.ms + e.ms + t.ms + m.ms) / 60000;
		return std::array<Goal, 25>{{
			{"First flight", "Classic games", c.games, 1},
			{"Regular pilot", "Classic games", c.games, 10},
			{"Liftoff", "Classic best", c.best, 100000},
			{"Orbit", "Classic best", c.best, 1000000},
			{"Escape velocity", "Classic best", c.best, 5000000},
			{"Free flight", "Endless games", e.games, 1},
			{"Deep explorer", "Endless games", e.games, 10},
			{"Long haul", "Endless minutes", e.ms / 60000, 30},
			{"Light year", "Endless best", e.best, 1000000},
			{"Beyond the rim", "Endless best", e.best, 10000000},
			{"At the buzzer", "Time Attack games", t.games, 1},
			{"Clockwork", "Time Attack games", t.games, 10},
			{"Quick start", "Time Attack best", t.best, 100000},
			{"Sprint", "Time Attack best", t.best, 500000},
			{"Warp speed", "Time Attack best", t.best, 2000000},
			{"Triple threat", "Multiball games", m.games, 1},
			{"Juggler", "Multiball games", m.games, 10},
			{"Meteor shower", "Multiball drains", m.drains, 50},
			{"Chain reaction", "Multiball best", m.best, 500000},
			{"Critical mass", "Multiball best", m.best, 3000000},
			{"All stations", "Modes completed", (c.games > 0) + (e.games > 0) + (t.games > 0) + (m.games > 0), 4},
			{"Flight time", "Minutes played", minutes, 60},
			{"Space veteran", "Minutes played", minutes, 300},
			{"Centurion", "Games completed", c.games + e.games + t.games + m.games, 100},
			{"Back in action", "Total drains", c.drains + e.drains + t.drains + m.drains, 250}
		}};
	}
}

int Achievements::Refresh()
{
	// Goals use only cumulative counters and personal bests. Each contributes at most once.
	unlocked = 0;
	for (const auto& goal : Goals())
		if (goal.value >= goal.target)
			++unlocked;
	return unlocked;
}

void Achievements::Menu()
{
	if (ImGui::MenuItem("Achievements and rewards"))
	{
		resumeOnClose = !winmain::single_step;
		visible = true;
		winmain::pause(false);
	}
}

void Achievements::Window()
{
	constexpr auto title = "Achievements and rewards";
	if (visible)
	{
		ImGui::OpenPopup(title);
		visible = false;
	}
	if (!ImGui::IsPopupOpen(title))
		return;
	bool open = true;
	auto area = ImGui::GetIO().DisplaySize;
	ImGui::SetNextWindowSize(ImVec2(std::min(area.x * .92f, ImGui::GetFontSize() * 36),
		std::min(area.y * .85f, ImGui::GetFontSize() * 30)), ImGuiCond_Appearing);
	ImGui::SetNextWindowPos(ImVec2(area.x / 2, area.y / 2), ImGuiCond_Appearing, ImVec2(.5f, .5f));
	if (ImGui::BeginPopupModal(title, &open))
	{
		ImGui::Text("%d of 25 earned", unlocked);
		ImGui::ProgressBar(unlocked / 25.f);
		ImGui::TextWrapped("Finish games to unlock trail, glow and spark colors.");
		auto& choice = options::Options.RewardPalette.V;
		for (auto& palette : palettes)
		{
			if (palette.required > unlocked)
			{
				ImGui::TextDisabled("%s unlocks at %d", palette.name, palette.required);
				break;
			}
			if (palette.required)
			{
				auto color = palette.ball;
				ImGui::TextColored(ImVec4(color.GetRed()/255.f, color.GetGreen()/255.f, color.GetBlue()/255.f, 1), "*");
				ImGui::SameLine();
			}
			if (ImGui::RadioButton(palette.name, choice == palette.name))
				choice = palette.name;
		}
		ImGui::Separator();
		for (auto& goal : Goals())
		{
			if (goal.value >= goal.target)
				ImGui::TextColored(ImVec4(.43f, .94f, .73f, 1), "Earned   %s", goal.name);
			else
				ImGui::TextUnformatted(goal.name);
			ImGui::TextDisabled("%s    %lld / %lld", goal.metric, goal.value, goal.target);
			ImGui::Spacing();
		}
		ImGui::EndPopup();
	}
	if (!open && resumeOnClose)
		winmain::end_pause();
}

void Achievements::Apply(ColorRgba& ball, ColorRgba& sparks)
{
	for (const auto& palette : palettes)
		if (palette.required && palette.required <= unlocked && options::Options.RewardPalette.V == palette.name)
		{
			ball = palette.ball;
			sparks = palette.sparks;
			return;
		}
}
