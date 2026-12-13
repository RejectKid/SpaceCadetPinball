#include "pch.h"
#include "Achievements.h"
#include "TableEffects.h"

#include "fullscrn.h"
#include "options.h"
#include "pb.h"
#include "render.h"
#include "TableTheme.h"
#include "TPinballTable.h"
#include "winmain.h"

#include <deque>

namespace
{
	constexpr int TrailMs = 160;
	constexpr int ImpactMs = 560;
	constexpr int MaxImpacts = 24;

	struct Sample
	{
		vector2 Center;
		float Radius;
		int Time;
	};
	struct Impact
	{
		Sample Origin;
		int Points;
	};

	std::map<const render_sprite*, std::deque<Sample>> trails;
	std::deque<Impact> hits;
	SDL_Texture* glow = nullptr;
	auto& settings = options::Options;

	Sample Position(const render_sprite& sprite)
	{
		const auto& rect = sprite.BmpRect;
		return {{rect.XPosition + rect.Width * .5f, rect.YPosition + rect.Height * .5f},
		        rect.Width * .5f, pb::time_ticks};
	}

	bool Visible(const render_sprite& ball)
	{
		const auto& rect = ball.DirtyRect;
		if (!ball.Bmp || ball.BmpRect.Width <= 0 || rect.Width <= 0 || rect.Height <= 0)
			return false;
		const auto& screen = *render::vscreen;
		for (int y = 0; y < rect.Height; ++y)
		{
			auto start = screen.Owners.begin() + (rect.YPosition + y) * screen.Stride + rect.XPosition;
			if (std::find(start, start + rect.Width, &ball) != start + rect.Width)
				return true;
		}
		return false;
	}

	SDL_Texture* MakeGlow()
	{
		constexpr int size = 64;
		ColorRgba pixels[size * size];
		for (int y = 0; y < size; ++y)
		{
			for (int x = 0; x < size; ++x)
			{
				const float dx = (x + .5f) / 32 - 1, dy = (y + .5f) / 32 - 1;
				const float falloff = std::max(0.f, 1.f - std::sqrt(dx * dx + dy * dy));
				pixels[y * size + x] = ColorRgba{255, 255, 255, static_cast<uint8_t>(255 * falloff * falloff)};
			}
		}
		UsingSdlHint filtering{SDL_HINT_RENDER_SCALE_QUALITY, "linear"};
		auto texture = SDL_CreateTexture(winmain::Renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, size, size);
		if (texture)
		{
			SDL_UpdateTexture(texture, nullptr, pixels, size * sizeof(ColorRgba));
			SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_ADD);
		}
		return texture;
	}

	struct View
	{
		float X, Y, ScaleX, ScaleY;

		void Light(vector2 point, float radius, ColorRgba color, float opacity, float stretch = 1, float angle = 0) const
		{
			if (!glow || opacity <= 0)
				return;
			const auto width = std::max(2, static_cast<int>(2 * radius * ScaleX * stretch));
			const auto height = std::max(2, static_cast<int>(2 * radius * ScaleY));
			SDL_Rect rect{static_cast<int>(X + point.X * ScaleX - width * .5f),
			              static_cast<int>(Y + point.Y * ScaleY - height * .5f), width, height};
			SDL_SetTextureColorMod(glow, color.GetRed(), color.GetGreen(), color.GetBlue());
			SDL_SetTextureAlphaMod(glow, static_cast<uint8_t>(std::min(255.f, opacity)));
			SDL_RenderCopyEx(winmain::Renderer, glow, nullptr, &rect, angle, nullptr, SDL_FLIP_NONE);
		}

		void Score(const Impact& hit, float age, const SDL_Rect& clip) const
		{
			if (!settings.ScorePopups || settings.ReducedMotion || hit.Points <= 0 || !ImGui::GetCurrentContext())
				return;
			char text[24];
			snprintf(text, sizeof text, "+%d", hit.Points);
			auto draw = ImGui::GetBackgroundDrawList();
			auto font = ImGui::GetFont();
			const float size = std::max(12.f, 11.f * ScaleY);
			const float width = font->CalcTextSizeA(size, FLT_MAX, 0, text).x;
			const auto point = hit.Origin.Center;
			float x = X + point.X * ScaleX - width * .5f;
			float y = Y + (point.Y - hit.Origin.Radius - 26 * age) * ScaleY - size;
			const int alpha = static_cast<int>(255 * std::min(1.f, (1 - age) * 2));
			draw->PushClipRect(ImVec2(static_cast<float>(clip.x), static_cast<float>(clip.y)),
			                   ImVec2(static_cast<float>(clip.x + clip.w), static_cast<float>(clip.y + clip.h)), true);
			draw->AddText(font, size, ImVec2(x + 1, y + 1), IM_COL32(0, 0, 0, alpha), text);
			draw->AddText(font, size, ImVec2(x, y), IM_COL32(255, 242, 168, alpha), text);
			draw->PopClipRect();
		}
	};

	void DrawHit(const View& view, const Impact& hit, ColorRgba accent, const SDL_Rect& clip)
	{
		const auto& origin = hit.Origin;
		const float age = (pb::time_ticks - origin.Time) / static_cast<float>(ImpactMs);
		const float fade = std::max(0.f, 1 - age * 1.45f);
		if (settings.DynamicGlow && !settings.ReducedMotion)
			view.Light(origin.Center, origin.Radius * (3 + age * 3), accent, 218 * fade * fade);
		view.Score(hit, age, clip);
		if (!settings.BumperSparks || settings.ReducedMotion || fade <= 0)
			return;

		// Derive the burst from the hit time without consuming gameplay randomness.
		for (int i = 0; i < 14; ++i)
		{
			float angle = i * 2.39996f + (origin.Time % 1000) * .01f;
			float distance = origin.Radius * (.75f + (1 - fade * fade) * (1.3f + .46f * (i % 5)));
			vector2 point{origin.Center.X + distance * std::cos(angle),
			              origin.Center.Y + distance * std::sin(angle) + age * age * origin.Radius * 2};
			view.Light(point, origin.Radius * .16f, i % 3 ? accent : ColorRgba::White(),
			           255 * fade, 1 + 3 * fade, angle * 180 / Pi);
		}
	}
}

void TableEffects::Menu()
{
	if (!ImGui::BeginMenu("Table Effects"))
		return;
	ImGui::MenuItem("Ball trails", nullptr, &settings.BallTrails.V);
	ImGui::MenuItem("Bumper sparks", nullptr, &settings.BumperSparks.V);
	ImGui::MenuItem("Dynamic lighting and glow", nullptr, &settings.DynamicGlow.V);
	ImGui::MenuItem("Bumper scores", nullptr, &settings.ScorePopups.V);
	ImGui::MenuItem("Screen shake", nullptr, &settings.ScreenShake.V);
	ImGui::Separator();
	ImGui::MenuItem("High-contrast ball", nullptr, &settings.HighContrastBall.V);
	ImGui::MenuItem("Reduced motion", nullptr, &settings.ReducedMotion.V);
	if (settings.ReducedMotion)
		ImGui::TextDisabled("Trails, bursts, scores and shake paused");
	ImGui::EndMenu();
}

void TableEffects::Reset()
{
	trails.clear();
	hits.clear();
}

void TableEffects::Shutdown()
{
	Reset();
	if (glow)
		SDL_DestroyTexture(glow);
	glow = nullptr;
}

void TableEffects::Hit(const render_sprite& bumper, int points)
{
	if (settings.ReducedMotion)
		return;
	if (hits.size() >= MaxImpacts)
		hits.pop_front();
	hits.push_back({Position(bumper), points});
}

void TableEffects::Update(const std::vector<render_sprite*>& balls)
{
	const auto now = pb::time_ticks;
	while (!hits.empty() && now - hits.front().Origin.Time >= ImpactMs)
		hits.pop_front();
	for (auto it = trails.begin(); it != trails.end();)
	{
		auto& path = it->second;
		while (!path.empty() && now - path.front().Time >= TrailMs)
			path.pop_front();
		if (path.empty())
			it = trails.erase(it);
		else
			++it;
	}

	for (auto ball : balls)
	{
		if ((!settings.BallTrails && !settings.DynamicGlow) || !Visible(*ball))
		{
			trails.erase(ball);
			continue;
		}
		auto& path = trails[ball];
		const auto sample = Position(*ball);
		if (!path.empty())
		{
			auto delta = maths::vector_sub(sample.Center, path.back().Center);
			if (std::sqrt(maths::magnitudeSq(delta)) > sample.Radius * 10)
				path.clear();
			else if (sample.Center.X == path.back().Center.X && sample.Center.Y == path.back().Center.Y)
			{
				path.back().Time = now;
				continue;
			}
		}
		path.push_back(sample);
	}
}

void TableEffects::Shake(int& x, int& y)
{
	if (settings.ReducedMotion || !settings.ScreenShake || hits.empty())
		return;
	const auto& hit = hits.back().Origin;
	const auto age = pb::time_ticks - hit.Time;
	if (age < 120)
	{
		const float amplitude = hit.Radius * .18f * (1 - age / 120.f);
		x += static_cast<int>(round(amplitude * std::cos(age * .19f)));
		y += static_cast<int>(round(amplitude * std::sin(age * .24f)));
	}
}

void TableEffects::Draw(const std::vector<render_sprite*>& sprites, int offsetX, int offsetY)
{
	if (!settings.DynamicGlow && (settings.ReducedMotion || (!settings.BallTrails && hits.empty())))
		return;
	if (!glow)
		glow = MakeGlow();
	auto renderer = winmain::Renderer;
	const auto& dest = render::DestinationRect;
	View view{dest.x + offsetX * fullscrn::ScaleX, dest.y + offsetY * fullscrn::ScaleY,
	          static_cast<float>(dest.w) / render::vscreen->Width, static_cast<float>(dest.h) / render::vscreen->Height};
	SDL_Rect clip{dest.x, dest.y, static_cast<int>(pb::MainTable->Width * view.ScaleX), dest.h};
	SDL_Rect previous;
	SDL_RenderGetClipRect(renderer, &previous);
	const bool clipped = SDL_RenderIsClipEnabled(renderer);
	if (clipped)
		SDL_IntersectRect(&clip, &previous, &clip);
	SDL_RenderSetClipRect(renderer, &clip);

	const auto& theme = FindTableTheme(settings.TableThemeId.V);
	const bool classic = &theme == &TableThemes[0];
	auto cool = classic ? ColorRgba{46, 205, 255, 255} : theme.Cool;
	auto warm = classic ? ColorRgba{255, 157, 59, 255} : theme.Warm;
	Achievements::Apply(cool, warm);
	if (settings.DynamicGlow)
	{
		for (auto sprite : sprites)
		{
			if (!sprite->IsLamp || !sprite->Bmp)
				continue;
			auto lamp = Position(*sprite);
			const auto& bmp = *sprite->Bmp;
			auto color = bmp.BmpBufPtr1[bmp.Height / 2 * bmp.Stride + bmp.Width / 2];
			view.Light(lamp.Center, lamp.Radius * 2.6f, classic ? color : theme.Tint(color), 94);
		}
	}

	for (auto& entry : trails)
	{
		const auto& path = entry.second;
		const auto& head = path.back();
		if (settings.DynamicGlow)
			view.Light(head.Center, head.Radius * 4.6f, cool, settings.ReducedMotion ? 42.f : 85.f);
		if (!settings.BallTrails || settings.ReducedMotion)
			continue;
		for (size_t i = 1; i < path.size(); ++i)
		{
			const auto& start = path[i - 1];
			const auto& end = path[i];
			const float fade = 1 - (pb::time_ticks - start.Time) / static_cast<float>(TrailMs);
			auto delta = maths::vector_sub(end.Center, start.Center);
			int steps = std::max(1, static_cast<int>(std::ceil(std::sqrt(maths::magnitudeSq(delta)) / (head.Radius * .55f))));
			for (int step = 0; step < steps; ++step)
			{
				const float t = static_cast<float>(step) / steps;
				vector2 point{start.Center.X + t * delta.X, start.Center.Y + t * delta.Y};
				view.Light(point, head.Radius * (fade + .45f), cool, 125 * fade * fade);
			}
		}
	}
	for (const auto& hit : hits)
		DrawHit(view, hit, warm, clip);
	SDL_RenderSetClipRect(renderer, clipped ? &previous : nullptr);
}
