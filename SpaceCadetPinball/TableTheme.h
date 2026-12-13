#pragma once

#include <algorithm>
#include <string>
#include "gdrv.h"

// Each accent maps the chromatic part of a pixel. Neutral highlights stay
// neutral so the ball and white lettering remain easy to follow.
struct TableTheme
{
	const char* Id;
	const char* Name;
	ColorRgba Cool;
	ColorRgba Warm;

	ColorRgba Tint(ColorRgba pixel) const
	{
		const int red = pixel.GetRed(), green = pixel.GetGreen(), blue = pixel.GetBlue();
		const int neutral = std::min(red, std::min(green, blue));
		const int chroma = std::max(red, std::max(green, blue)) - neutral;
		const auto& accent = red > blue && red >= green ? Warm : Cool;
		auto channel = [neutral, chroma](int value) {
			return static_cast<uint8_t>(neutral + (value * chroma + 127) / 255);
		};
		return ColorRgba{channel(accent.GetRed()), channel(accent.GetGreen()),
		                 channel(accent.GetBlue()), pixel.GetAlpha()};
	}
};

constexpr TableTheme TableThemes[] = {
	{"classic", "Classic", {}, {}},
	{"neon", "Neon Overdrive", ColorRgba{12, 202, 255, 255}, ColorRgba{255, 32, 150, 255}},
	{"deep-space", "Deep Space", ColorRgba{111, 82, 255, 255}, ColorRgba{255, 179, 66, 255}},
};

static inline const TableTheme& FindTableTheme(const std::string& id)
{
	for (const auto& theme : TableThemes)
	{
		if (id == theme.Id)
			return theme;
	}
	return TableThemes[0];
}
