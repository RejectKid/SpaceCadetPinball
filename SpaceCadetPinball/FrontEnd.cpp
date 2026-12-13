#include "pch.h"
#include "FrontEnd.h"
#include "Arcade.h"
#include "midi.h"
#include "options.h"
#include "pb.h"
#include "render.h"
#include "score.h"
#include "Sound.h"
#include "TableTheme.h"
#include "TexturePacks.h"
#include "TPinballTable.h"
#include "winmain.h"

namespace
{
	enum class Page { Home, Audio, Controls, Quit };
	Page page;
	bool visible, initial, waiting, themeFailed;
	int index, mode, axis[2];
	auto& settings = options::Options;
	const char* modes[] = {"Classic", "Endless", "Time Attack", "Multiball Madness"};
	const char* hints[] = {"Three balls per player", "Finish your run from the Game menu",
		"Five minutes to set a high score", "Launch three waves of multiball"};
	const char* actions[] = {"Left flipper", "Right flipper", "Plunger", "Nudge left",
		"Nudge right", "Nudge up", "Restart", "Pause"};
	constexpr int actionCount = 8;

	int Count()
	{
		switch (page)
		{
		case Page::Controls: return actionCount + 2;
		case Page::Audio: return 5;
		case Page::Quit: return 2;
		default: return initial ? 6 : 7;
		}
	}

	void Go(Page next, int row = 0)
	{
		page = next;
		index = row;
		waiting = false;
	}

	void Close()
	{
		visible = false;
		winmain::end_pause();
	}

	void Back()
	{
		if (waiting)
			waiting = false;
		else if (page != Page::Home)
			Go(Page::Home, (page == Page::Audio ? 3 : page == Page::Controls ? 4 : 5) + !initial);
		else if (initial)
			Go(Page::Quit);
		else
			Close();
	}

	void Start()
	{
		visible = false;
		Arcade::Start(static_cast<Arcade::Mode>(mode));
	}

	void Adjust(int delta)
	{
		if (page == Page::Home)
		{
			int row = index - !initial;
			if (row == 1)
				mode = (mode + delta + 4) % 4;
			if (row == 2)
			{
				int theme = static_cast<int>(&FindTableTheme(settings.TableThemeId.V) - TableThemes);
				themeFailed = !TexturePacks::Theme(TableThemes[(theme + delta + 3) % 3].Id);
			}
		}
		else if (page == Page::Audio)
		{
			if (index == 0)
				options::toggle(Menu1::Sounds);
			else if (index == 1)
			{
				settings.SoundVolume.V = std::clamp(settings.SoundVolume.V + delta * 8, 0, MIX_MAX_VOLUME);
				Sound::SetVolume(settings.SoundVolume);
			}
			else if (index == 2)
				settings.Music ^= true;
			else if (index == 3)
			{
				settings.MusicVolume.V = std::clamp(settings.MusicVolume.V + delta * 8, 0, MIX_MAX_VOLUME);
				midi::SetVolume(settings.MusicVolume);
			}
		}
	}

	void Select()
	{
		switch (page)
		{
		case Page::Home:
			switch (index - !initial)
			{
			case -1: Close(); break;
			case 0: Start(); break;
			case 1: case 2: Adjust(1); break;
			case 3: Go(Page::Audio); break;
			case 4: Go(Page::Controls); break;
			case 5: Go(Page::Quit); break;
			}
			break;
		case Page::Audio:
			if (index == 4) Back();
			else Adjust(1);
			break;
		case Page::Controls:
			if (index < actionCount)
				waiting = true;
			else if (index == actionCount)
			{
				for (int i = 0; i < actionCount; ++i)
					settings.Key[i].Reset();
			}
			else Back();
			break;
		case Page::Quit:
			if (index == 0) Back();
			else
			{
				SDL_Event event{SDL_QUIT};
				SDL_PushEvent(&event);
			}
			break;
		}
	}

	void Bind(GameInput input)
	{
		int slot = input.Type == InputTypes::Keyboard ? 0 : 2;
		auto& previous = settings.Key[index].Inputs[slot];
		for (int i = 0; i < actionCount; ++i)
		{
			auto& other = settings.Key[i].Inputs[slot];
			if (other == input)
				other = previous;
		}
		previous = input;
		waiting = false;
	}

	struct Canvas
	{
		ImDrawList* draw = ImGui::GetBackgroundDrawList();
		ImVec2 size = ImGui::GetIO().DisplaySize;
		float scale = std::min(size.x / 960, size.y / 540);
		ImVec2 At(float x, float y) const
		{
			return {size.x / 2 + (x - 480) * scale, size.y / 2 + (y - 270) * scale};
		}
		void Text(float x, float y, float h, ImU32 color, const std::string& text, bool right = false) const
		{
			auto p = At(x,y);
			auto font = ImGui::GetFont();
			if (right)
				p.x -= font->CalcTextSizeA(h * scale, FLT_MAX, 0, text.c_str()).x;
			draw->AddText(font, h * scale, p, color, text.c_str());
		}
		void Line(float x, float y, float u, float v, ImU32 color, float w = 1) const
		{
			draw->AddLine(At(x,y), At(u,v), color, std::max(1.f, scale * w));
		}
	};

	constexpr auto cyan = IM_COL32(57,238,255,255), pink = IM_COL32(255,70,157,255);
	constexpr auto white = IM_COL32(241,247,255,255), muted = IM_COL32(157,177,212,255);

	void Horizon(const Canvas& c)
	{
		auto d = c.draw;
		auto sky = IM_COL32(7,10,34,255), dusk = IM_COL32(48,13,73,255);
		d->AddRectFilledMultiColor({0,0}, c.size, sky, sky, dusk, dusk);
		for (int i = 0; i < 115; ++i)
			d->AddCircleFilled(c.At(float((i*773)%960), float((i*i*7+31*i)%340)), c.scale * (i%4 ? 1 : 1.7f), muted);
		for (int i = -122; i <= 122; ++i)
		{
			if (i > 0 && i%15 < 2+i/27) continue;
			float w = std::sqrt(float(122*122 - i*i));
			c.Line(236-w, 221.f+i, 236+w, 221.f+i, IM_COL32(255,131-i/2,124+i/3,255), 1.6f);
		}
		for (int i=0; i<35; ++i)
		{
			float x=i*15.f, y=341.f-(i*37%58);
			d->AddRectFilled(c.At(x,y),c.At(x+15,344),sky);
			c.Line(x,y,x+14,y,IM_COL32(132,79,227,255));
			for (float j=y+5;j<341;j+=7)
				c.Line(x+4,j,x+7,j, i%2 ? pink : cyan);
		}
		d->AddRectFilled(c.At(0,344),c.At(960,540),sky);
		for (int i=-18;i<=18;++i)
			c.Line(236+i*19.f,344,236+i*116.f,540,IM_COL32(79,49,142,255));
		for (int i=1;i<=9;++i)
			c.Line(0,344+i*i*2.4f,960,344+i*i*2.4f,IM_COL32(106,48,153,255));
		c.Line(0,344,960,344,pink,2);
		d->AddRectFilled(c.At(0,495),c.At(960,540),sky);
		// Slanted pixel lettering, drawn at output resolution.
		const int letters[][7] = {{30,17,17,30,16,16,16},{31,4,4,4,4,4,31},
			{17,25,25,21,19,19,17},{30,17,17,30,17,17,30},{14,17,17,31,17,17,17},
			{16,16,16,16,16,16,31},{16,16,16,16,16,16,31}};
		for (int layer=0;layer<2;++layer)
			for (int n=0;n<7;++n)
				for (int j=0;j<7;++j)
					for (int i=0;i<5;++i)
						if (letters[n][j] & (16>>i))
						{
							float x=35.f+n*57+i*9+2*(7-j), y=187.f+12*j+(!layer)*6;
							float border = layer ? 0.f : 3.f;
							d->AddRectFilled(c.At(x-border,y-border),c.At(x+10+border,y+13+border),
								!layer ? sky : j<4 ? white : cyan);
						}
		c.Text(55,64,22,white,"S P A C E   C A D E T");
		d->AddRectFilled(c.At(35,372),c.At(450,454),IM_COL32(6,9,32,237),5*c.scale);
		c.Line(37,375,37,451,pink,3);
		c.Text(55,381,25,cyan,modes[mode]);
		c.Text(55,416,19,muted,hints[mode]);
	}

	void Row(const Canvas& c, int i, const std::string& name, const std::string& value = {})
	{
		float h = page == Page::Controls ? 36.f : 49.f;
		float y = 108+i*h;
		bool active = i == index;
		c.draw->AddRectFilled(c.At(493,y),c.At(905,y+h-4),
			active ? cyan : IM_COL32(26,29,61,255), 4*c.scale);
		c.Text(510,y+h/2-13,21,active ? IM_COL32(6,16,40,255) : white,name);
		c.Text(889,y+h/2-12,19,active ? IM_COL32(6,16,40,255) : cyan,value,true);
	}
}

void FrontEnd::Open(bool startup)
{
	initial = startup;
	mode = static_cast<int>(Arcade::Selected());
	if (!startup)
		pb::loose_focus();
	visible = true;
	themeFailed = false;
	axis[0] = axis[1] = 0;
	Go(Page::Home);
	winmain::pause(false);
}

bool FrontEnd::Visible()
{
	return visible;
}

void FrontEnd::Draw()
{
	Canvas c;
	Horizon(c);
	c.draw->AddRectFilled(c.At(470,38),c.At(928,499),IM_COL32(9,13,37,250),12*c.scale);
	c.Text(493,61,24,white,page == Page::Home ? "MAIN MENU" : page == Page::Audio ? "AUDIO" :
		page == Page::Controls ? "CONTROLS" : "QUIT GAME?");
	c.Line(493,94,905,94,pink,2);
	int i = 0;
	switch (page)
	{
	case Page::Home:
		if (!initial) Row(c,i++,"Resume");
		Row(c,i++,initial ? "Play" : "New game");
		Row(c,i++,"Mode",std::string("<  ")+modes[mode]+"  >");
		Row(c,i++,"Theme",std::string("<  ")+FindTableTheme(settings.TableThemeId.V).Name+"  >");
		Row(c,i++,"Audio");
		Row(c,i++,"Controls");
		Row(c,i++,"Quit");
		if (themeFailed)
			c.Text(493,460,16,pink,"Neon pack unavailable. Check theme files.");
		else if (!initial && Arcade::CanFinishEndless())
			c.Text(493,460,18,pink,"F / X    Finish Endless and save score");
		break;
	case Page::Audio:
		Row(c,0,"Effects",settings.Sounds ? "On" : "Off");
		Row(c,1,"Effects volume","<  "+std::to_string(settings.SoundVolume.V*100/128)+"%  >");
		Row(c,2,"Music",settings.Music ? "On" : "Off");
		Row(c,3,"Music volume","<  "+std::to_string(settings.MusicVolume.V*100/128)+"%  >");
		Row(c,4,"Back");
		break;
	case Page::Controls:
		for (;i<actionCount;++i)
		{
			const auto& inputs = settings.Key[i].Inputs;
			Row(c,i,actions[i],waiting && i==index ? "Press key or button" :
				inputs[0].GetShortInputDescription()+"   /   "+inputs[2].GetShortInputDescription());
		}
		Row(c,i++,"Restore defaults");
		Row(c,i,"Back");
		break;
	case Page::Quit:
		Row(c,0,"Keep playing");
		Row(c,1,"Quit to desktop");
		break;
	}
	c.Text(55,508,18,white,"Arrows / D-pad    Navigate       Enter / A    Select       Esc / B    Back");
}

bool FrontEnd::Event(const SDL_Event& event)
{
	bool key = event.type == SDL_KEYDOWN;
	bool button = event.type == SDL_CONTROLLERBUTTONDOWN;
	int code = key ? event.key.keysym.sym : -1;
	int pad = button ? event.cbutton.button : -1;
	bool menu = code == SDLK_ESCAPE || pad == SDL_CONTROLLER_BUTTON_BACK;
	if (!visible)
	{
		if (menu && !options::WaitingForInput() && !ImGui::GetIO().WantCaptureKeyboard && !(key && event.key.repeat))
		{
			Open(false);
			return true;
		}
		return false;
	}
	if (event.type == SDL_KEYUP || event.type == SDL_CONTROLLERBUTTONUP || event.type == SDL_MOUSEBUTTONUP)
		return true;
	if (key && event.key.repeat && code != SDLK_UP && code != SDLK_DOWN && code != SDLK_LEFT && code != SDLK_RIGHT)
		return true;
	if (waiting && (key || button))
	{
		if (menu)
			waiting = false;
		else
			Bind(key ? GameInput{InputTypes::Keyboard,code} : GameInput{InputTypes::GameController,pad});
		return true;
	}
	if (event.type == SDL_CONTROLLERDEVICEREMOVED)
		axis[0] = axis[1] = 0;
	if (event.type == SDL_MOUSEMOTION || event.type == SDL_MOUSEBUTTONDOWN)
	{
		if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_RIGHT)
		{
			Back();
			return true;
		}
		if (waiting)
			return true;
		Canvas c;
		if (c.scale <= 0) return true;
		auto p = c.At(493,108);
		float x = ((event.type == SDL_MOUSEMOTION ? event.motion.x : event.button.x) - p.x)/c.scale;
		float y = ((event.type == SDL_MOUSEMOTION ? event.motion.y : event.button.y) - p.y)/c.scale;
		int row = static_cast<int>(y/(page == Page::Controls ? 36 : 49));
		if (x >= 0 && x < 412 && y >= 0 && row < Count())
		{
			index = row;
			if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT)
			{
				if (x > 190 && x < 345 && ((page == Page::Audio && (row == 1 || row == 3)) ||
					(page == Page::Home && (row - !initial == 1 || row - !initial == 2))))
					Adjust(-1);
				else Select();
			}
		}
		return true;
	}
	if (event.type == SDL_CONTROLLERAXISMOTION && event.caxis.axis <= SDL_CONTROLLER_AXIS_LEFTY)
	{
		auto a = event.caxis.axis;
		int value = event.caxis.value;
		if (std::abs(value) < 9000)
			axis[a] = 0;
		if (waiting || std::abs(value) < 18000 || axis[a] == (value > 0 ? 1 : -1))
			return true;
		axis[a] = value > 0 ? 1 : -1;
		code = a ? (value > 0 ? SDLK_DOWN : SDLK_UP) : (value > 0 ? SDLK_RIGHT : SDLK_LEFT);
	}
	else if (!key && !button)
		return false;
	if (page == Page::Home && !initial && Arcade::CanFinishEndless() &&
	    (code == SDLK_f || pad == SDL_CONTROLLER_BUTTON_X))
	{
		Arcade::FinishEndless();
		Close();
	}
	else if (menu || pad == SDL_CONTROLLER_BUTTON_B)
		Back();
	else if (code == SDLK_UP || pad == SDL_CONTROLLER_BUTTON_DPAD_UP)
		index = (index + Count() - 1) % Count();
	else if (code == SDLK_DOWN || pad == SDL_CONTROLLER_BUTTON_DPAD_DOWN)
		index = (index + 1) % Count();
	else if (code == SDLK_LEFT || pad == SDL_CONTROLLER_BUTTON_DPAD_LEFT)
		Adjust(-1);
	else if (code == SDLK_RIGHT || pad == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)
		Adjust(1);
	else if (code == SDLK_RETURN || code == SDLK_KP_ENTER || code == SDLK_SPACE || pad == SDL_CONTROLLER_BUTTON_A)
		Select();
	else if (code == SDLK_F2 || pad == SDL_CONTROLLER_BUTTON_START)
	{
		if (page == Page::Home)
		{
			if (initial || code == SDLK_F2) Start();
			else Close();
		}
	}
	return true;
}

void FrontEnd::Scoreboard()
{
	if (settings.TableThemeId.V != "neon" || pb::FullTiltMode)
		return;
	auto table = pb::MainTable;
	auto s = table->CurScoreStruct;
	if (!s || s->Score < 0) return;
	auto rect = render::DestinationRect;
	auto draw = ImGui::GetBackgroundDrawList();
	float sx = float(rect.w)/render::vscreen->Width, sy = float(rect.h)/render::vscreen->Height;
	auto at = [&](float x, float y) {
		return ImVec2(rect.x + (s->OffsetX+x)*sx, rect.y + (s->OffsetY+y)*sy);
	};
	draw->AddRectFilled(at(-3,-3),at(s->Width+3.f,s->Height+3.f),IM_COL32(5,8,27,255));
	draw->AddRect(at(-3,-3),at(s->Width+3.f,s->Height+3.f),pink,3*sy,0,1.2f*sy);
	constexpr int digits[] = {63,6,91,79,102,109,125,7,127,111};
	constexpr float lines[][4] = {{1,0,8,0},{9,1,9,7},{9,9,9,15},{1,16,8,16},
		{0,9,0,15},{0,1,0,7},{1,8,8,8}};
	auto value = std::to_string(s->Score);
	for (int i=0;i<10;++i)
	{
		int pos = int(value.size())-10+i;
		int mask = pos < 0 ? 0 : digits[value[pos]-'0'];
		float x = 4 + i*13.f;
		for (int j=0;j<7;++j)
		{
			auto l = lines[j];
			auto a = at(x+l[0],3+l[1]), b = at(x+l[2],3+l[3]);
			bool on = (mask & (1<<j)) != 0;
			if (on) draw->AddLine(a,b,IM_COL32(0,193,255,55),4*sy);
			draw->AddLine(a,b,on ? cyan : IM_COL32(16,35,55,255),std::max(1.f,1.7f*sy));
		}
	}
}
