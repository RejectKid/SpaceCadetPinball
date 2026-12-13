#include "pch.h"
#include "TexturePacks.h"

#include "GroupData.h"
#include "loader.h"
#include "midi.h"
#include "options.h"
#include "pb.h"
#include "render.h"
#include "TableTheme.h"
#include "fullscrn.h"
#include "winmain.h"

#include <cerrno>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>

#define STBI_ONLY_BMP
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

namespace
{
	namespace fs = std::filesystem;
	using Json = nlohmann::json;

	struct Pack
	{
		std::string Name;
		fs::path Directory;
		Json Textures;
		Json Sounds;
		Json BallSkins;
		std::string Music;
	};

	using Chunk = std::unique_ptr<Mix_Chunk, decltype(&Mix_FreeChunk)>;
	using Sounds = std::map<int, Chunk>;
	Sounds activeSounds;
	using Pixels = std::vector<ColorRgba>;
	using Texture = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;

	struct Artwork
	{
		int Width, Height;
		Pixels Colors;
		Texture Overlay{nullptr, SDL_DestroyTexture};
		Texture Preview{nullptr, SDL_DestroyTexture};
	};
	using Frames = std::map<gdrv_bitmap8*, Artwork>;
	using Skins = std::map<std::string, Artwork>;
	Frames highResolution;
	Skins ballSkins;
	Artwork contrastBall{64, 64, {}};
	using Replacements = std::map<gdrv_bitmap8*, Pixels>;
	std::map<std::string, Pack> packs;
	std::vector<std::string> errors;
	std::string lastError;
	fs::path root;
	Replacements originals;

	fs::path LocalFile(const fs::path& directory, const std::string& name)
	{
		if (name.empty() || name.size() > 128 || name.find_first_of("/\\:") != std::string::npos ||
		    name.find('\0') != std::string::npos || name == "." || name == "..")
			throw std::runtime_error("Expected a filename in the pack folder");

		auto file = fs::canonical(directory / fs::u8path(name));
		if (file.parent_path() != directory || !fs::is_regular_file(file))
			throw std::runtime_error("File outside pack folder");
		return file;
	}

	using Bytes = std::vector<uint8_t>;

	// A pack may include a build-time copy of its media. Prefer loose files so
	// artists can edit and reload them without rebuilding the game.
	struct MediaReader
	{
		const fs::path& Directory;
		Json Cache;

		Bytes Read(const std::string& name)
		{
			auto path = LocalFile(Directory, name);
			auto size = fs::file_size(path);
			if (!size || size > 8 * 1024 * 1024)
				throw std::runtime_error("Invalid file size: " + name);
			Bytes bytes(static_cast<size_t>(size));
			std::ifstream input(path, std::ios::binary);
			if (input)
			{
				if (!input.read(reinterpret_cast<char*>(bytes.data()), bytes.size()))
					throw std::runtime_error("Incomplete file: " + name);
				return bytes;
			}
			if (errno != EACCES || !fs::exists(Directory / "media.json"))
				throw std::runtime_error("Cannot open " + name);
			if (Cache.is_null())
			{
				auto cachePath = LocalFile(Directory, "media.json");
				if (fs::file_size(cachePath) > 32 * 1024 * 1024)
					throw std::runtime_error("Media cache exceeds 32 MiB");
				std::ifstream stream(cachePath);
				Cache = Json::parse(stream, [](int depth, Json::parse_event_t, Json&) {
					if (depth > 1)
						throw std::runtime_error("Invalid media cache");
					return true;
				});
			}
			const auto& hex = Cache.at(name).get_ref<const std::string&>();
			if (hex.size() != bytes.size() * 2 ||
			    fs::last_write_time(path) > fs::last_write_time(Directory / "media.json"))
				throw std::runtime_error("Rebuild the media cache for " + name);
			auto cursor = hex.data();
			for (auto& byte : bytes)
			{
				auto result = std::from_chars(cursor, cursor + 2, byte, 16);
				if (result.ec != std::errc{} || result.ptr != cursor + 2)
					throw std::runtime_error("Invalid media cache for " + name);
				cursor += 2;
			}
			return bytes;
		}
	};

	Artwork ReadTexture(const Bytes& bytes, const gdrv_bitmap8* target)
	{
		int width, height, channels;
		const auto size = static_cast<int>(bytes.size());
		if (!stbi_info_from_memory(bytes.data(), size, &width, &height, &channels))
			throw std::runtime_error("Expected a PNG or BMP image");
		if (target)
		{
			const int scale = target->Width ? width / target->Width : 0;
			if (scale < 1 || scale > 4 || width != scale * target->Width || height != scale * target->Height)
				throw std::runtime_error("Expected 1x to 4x " + std::to_string(target->Width) + "x" +
				                         std::to_string(target->Height));
		}
		else if (width != height || width < 8 || width > 256)
			throw std::runtime_error("Ball skins must be square, 8 to 256 pixels");
		if (width > 4096 || height > 4096)
			throw std::runtime_error("Image exceeds 4096 pixels per side");

		using Image = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;
		Image image(stbi_load_from_memory(bytes.data(), size, &width, &height, &channels, STBI_rgb_alpha),
		            stbi_image_free);
		if (!image)
			throw std::runtime_error("Cannot decode image");
		Pixels pixels(width * height);
		auto rgba = image.get();
		for (int y = 0; y < height; ++y)
		{
			for (int x = 0; x < width; ++x, rgba += 4)
				pixels[y * width + x] = ColorRgba{rgba[0], rgba[1], rgba[2], rgba[3]};
		}
		return {width, height, std::move(pixels)};
	}

	Sounds PrepareSounds(const Pack& pack, MediaReader& reader)
	{
		Sounds result;
		for (const auto& item : pack.Sounds.items())
		{
			auto group = loader::find_sound_group(item.key());
			if (group < 0 || item.key().find('\0') != std::string::npos || result.count(group))
				throw std::runtime_error("Invalid or duplicate sound: " + item.key());
			auto name = item.value().get<std::string>();
			auto bytes = reader.Read(name);
			if (bytes.size() < 44 || memcmp(bytes.data(), "RIFF", 4) || memcmp(bytes.data() + 8, "WAVE", 4))
				throw std::runtime_error("Expected a WAV file: " + name);
			if (!Mix_QuerySpec(nullptr, nullptr, nullptr))
				continue;
			auto stream = SDL_RWFromConstMem(bytes.data(), static_cast<int>(bytes.size()));
			if (!stream)
				throw std::runtime_error(SDL_GetError());
			Chunk wave(Mix_LoadWAV_RW(stream, 1), Mix_FreeChunk);
			if (!wave)
				throw std::runtime_error(name + ": " + Mix_GetError());
			result.emplace(group, std::move(wave));
		}
		return result;
	}

	Frames PrepareTextures(const Pack& pack, MediaReader& reader)
	{
		Frames result;
		size_t totalPixels = 0;
		auto& table = *pb::record_table;
		for (const auto& item : pack.Textures.items())
		{
			const auto& group = item.key();
			auto index = table.record_labeled(group.c_str());
			const auto& frames = item.value();
			if (group.empty() || group.find('\0') != std::string::npos || index < 0 ||
			    !frames.is_array() || frames.empty() || frames.size() > loader::query_visual_states(index) ||
			    index + frames.size() > table.Groups.size())
				throw std::runtime_error("Invalid sprite or frame count for " + group);

			for (size_t i = 0; i < frames.size(); ++i)
			{
				if (frames[i].is_null())
					continue;
				auto target = table.GetBitmap(index + static_cast<int>(i));
				const bool ball = group == "ball" || group == "ball0" || group == "ball1" || group == "ball2";
				if (!target || (!ball && !table.GetZMap(index + static_cast<int>(i))) || result.count(target))
					throw std::runtime_error("Invalid or duplicate sprite for " + group);
				auto file = frames[i].get<std::string>();
				try
				{
					auto frame = ReadTexture(reader.Read(file), target);
					totalPixels += frame.Colors.size();
					if (totalPixels > 32 * 1024 * 1024)
						throw std::runtime_error("Decoded sprite data exceeds 128 MiB");
					result.emplace(target, std::move(frame));
				}
				catch (const std::exception& error)
				{
					throw std::runtime_error(file + ": " + error.what());
				}
			}
		}
		if (result.empty() && pack.Sounds.empty() && pack.BallSkins.empty() && pack.Music.empty())
			throw std::runtime_error("Specify at least one texture, ball skin or sound");
		return result;
	}

	void SetPixels(gdrv_bitmap8& target, const Pixels& pixels)
	{
		std::copy(pixels.begin(), pixels.end(), target.BmpBufPtr1);
		if (target.Texture)
			SDL_UpdateTexture(target.Texture, nullptr, target.BmpBufPtr1, target.Stride * sizeof(ColorRgba));
		render::invalidate_bitmap(&target);
	}

	// Keep a box-filtered copy in the original buffer for native rendering,
	// previews and fallback. The detailed samples survive for scaled output.
	Pixels Composite(Artwork& frame, const gdrv_bitmap8& bitmap, const Pixels& original)
	{
		const int scale = frame.Width / bitmap.Width;
		const int samples = scale * scale;
		Pixels native = original;
		for (int y = 0; y < bitmap.Height; ++y)
		{
			for (int x = 0; x < bitmap.Width; ++x)
			{
				const auto index = y * bitmap.Stride + x;
				auto base = original[index];
				int red = 0, green = 0, blue = 0;
				for (int dy = 0; dy < scale; ++dy)
				{
					for (int dx = 0; dx < scale; ++dx)
					{
						auto& pixel = frame.Colors[(y * scale + dy) * frame.Width + x * scale + dx];
						int alpha = pixel.GetAlpha();
						auto blend = [alpha](int front, int back) {
							return static_cast<uint8_t>((alpha * front + (255 - alpha) * back + 127) / 255);
						};
						if (!base.Color)
							pixel = base;
						else
							pixel = ColorRgba{blend(pixel.GetRed(), base.GetRed()), blend(pixel.GetGreen(), base.GetGreen()),
							                  blend(pixel.GetBlue(), base.GetBlue()), 255};
						red += pixel.GetRed();
						green += pixel.GetGreen();
						blue += pixel.GetBlue();
					}
				}
				native[index] = ColorRgba{static_cast<uint8_t>(red / samples), static_cast<uint8_t>(green / samples),
				                          static_cast<uint8_t>(blue / samples), base.GetAlpha()};
			}
		}
		return native;
	}

	struct MusicStream
	{
		Bytes data;
		std::unique_ptr<Mix_Music, decltype(&Mix_FreeMusic)> track{nullptr, Mix_FreeMusic};
	};
	MusicStream activeMusic;

	void Select(const std::string& id)
	{
		lastError.clear();
		Frames pending;
		Skins skins;
		Sounds sounds;
		MusicStream music;
		if (!id.empty())
		{
			try
			{
				auto pack = packs.find(id);
				if (pack == packs.end())
					throw std::runtime_error("Pack unavailable");
				MediaReader reader{pack->second.Directory, {}};
				pending = PrepareTextures(pack->second, reader);
				sounds = PrepareSounds(pack->second, reader);
				if (!pack->second.Music.empty())
				{
					music.data = reader.Read(pack->second.Music);
					auto bytes = music.data.data();
					if (music.data.size() < 44 || memcmp(bytes, "RIFF", 4) || memcmp(bytes + 8, "WAVE", 4))
						throw std::runtime_error("Expected WAV music");
					if (Mix_QuerySpec(nullptr, nullptr, nullptr))
					{
						auto stream = SDL_RWFromConstMem(bytes, static_cast<int>(music.data.size()));
						if (!stream)
							throw std::runtime_error(SDL_GetError());
						music.track.reset(Mix_LoadMUSType_RW(stream, MUS_WAV, 1));
						if (!music.track)
							throw std::runtime_error(Mix_GetError());
					}
				}
				for (const auto& skin : pack->second.BallSkins.items())
				{
					const auto& name = skin.key();
					if (name.empty() || name.size() > 64 || name.find_first_of("#\r\n") != std::string::npos ||
					    name.find('\0') != std::string::npos || skins.size() >= 32)
						throw std::runtime_error("Invalid ball skin name or more than 32 skins");
					skins.emplace(name, ReadTexture(reader.Read(skin.value().get<std::string>()), nullptr));
				}
			}
			catch (const std::exception& error)
			{
				lastError = id + ": " + error.what();
				fprintf(stderr, "Texture pack %s\n", lastError.c_str());
				return;
			}
		}

		// Stage both representations before touching the active pack.
		Replacements native, backups;
		for (auto& entry : pending)
		{
			auto bitmap = entry.first;
			auto previous = originals.find(bitmap);
			auto source = bitmap->BmpBufPtr1;
			auto& base = backups[bitmap];
			if (previous == originals.end())
				base.assign(source, source + bitmap->Stride * bitmap->Height);
			else
				base = previous->second;
			native.emplace(bitmap, Composite(entry.second, *bitmap, base));
		}
		for (const auto& entry : originals)
			if (!native.count(entry.first))
				SetPixels(*entry.first, entry.second);
		for (const auto& entry : native)
			SetPixels(*entry.first, entry.second);
		for (auto it = pending.begin(); it != pending.end();)
		{
			if (it->first->Width == it->second.Width)
				it = pending.erase(it);
			else
				++it;
		}
		originals.swap(backups);
		highResolution.swap(pending);
		ballSkins.swap(skins);
		activeSounds.swap(sounds);
		midi::SetThemeMusic(music.track.get());
		activeMusic.track.swap(music.track);
		activeMusic.data.swap(music.data);
		options::Options.TexturePackId.V = id;
	}

	void Discover(const fs::path& directory)
	{
		auto path = LocalFile(directory, "theme.json");
		if (fs::file_size(path) > 65536)
			throw std::runtime_error("Manifest exceeds 64 KiB");
		std::ifstream stream(path);
		auto data = Json::parse(stream, [](int depth, Json::parse_event_t, Json&) {
			if (depth > 8)
				throw std::runtime_error("Manifest too deeply nested");
			return true;
		});
		auto textures = data.value("textures", Json::object());
		auto sounds = data.value("sounds", Json::object());
		auto skins = data.value("ballSkins", Json::object());
		if (data.at("version") != 1 || !textures.is_object() || !sounds.is_object() ||
		    !skins.is_object() || !data.at("dataSets").is_array())
			throw std::runtime_error("Invalid version 1 manifest");
		for (auto key : {"name", "author", "license"})
		{
			auto text = data.at(key).get<std::string>();
			if (text.empty() || text.size() > 100 || text.find_first_of("\r\n#") != std::string::npos ||
			    text.find('\0') != std::string::npos)
				throw std::runtime_error(std::string("Invalid ") + key);
		}
		auto file = pb::DatFileName;
		std::transform(file.begin(), file.end(), file.begin(), [](unsigned char c) { return std::toupper(c); });
		const auto& sets = data.at("dataSets");
		if (std::find(sets.begin(), sets.end(), file) == sets.end())
			throw std::runtime_error("Incompatible with " + file);
		Pack pack{data.at("name"), directory, std::move(textures), std::move(sounds), std::move(skins),
		          data.value("music", std::string{})};
		packs.emplace(directory.filename().u8string(), std::move(pack));
	}

	SDL_Texture* CreateTexture(const Artwork& art, int access)
	{
		UsingSdlHint filtering{SDL_HINT_RENDER_SCALE_QUALITY, "linear"};
		auto texture = SDL_CreateTexture(winmain::Renderer, SDL_PIXELFORMAT_ARGB8888, access, art.Width, art.Height);
		if (texture)
			SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
		return texture;
	}

	void DrawArtwork(Artwork& art, const render_sprite& sprite, int offsetX, int offsetY)
	{
		const auto& rect = sprite.BmpRect;
		const auto& screen = *render::vscreen;
		if (rect.Width <= 0 || rect.Height <= 0)
			return;
		if (!art.Overlay)
			art.Overlay.reset(CreateTexture(art, SDL_TEXTUREACCESS_STREAMING));
		void* buffer;
		int pitch;
		if (!art.Overlay || SDL_LockTexture(art.Overlay.get(), nullptr, &buffer, &pitch) != 0)
			return;

		const auto& theme = FindTableTheme(options::Options.TableThemeId.V);
		// Preserve the selected ball's distinct color across table presets.
		const bool tint = sprite.VisualType != VisualTypes::Ball && &theme != &TableThemes[0];
		for (int y = 0; y < art.Height; ++y)
		{
			const int sy = rect.YPosition + y * rect.Height / art.Height;
			auto row = reinterpret_cast<ColorRgba*>(static_cast<uint8_t*>(buffer) + pitch * y);
			for (int x = 0; x < art.Width; ++x)
			{
				const int sx = rect.XPosition + x * rect.Width / art.Width;
				// Use the same winner as the software renderer, including ball
				// overlap, ramps and the transparent areas outside flippers.
				if (sx < 0 || sx >= screen.Width || sy < 0 || sy >= screen.Height ||
				    screen.Owners[sy * screen.Stride + sx] != &sprite)
				{
					row[x] = ColorRgba{0};
					continue;
				}
				auto color = art.Colors[y * art.Width + x];
				row[x] = tint ? theme.Tint(color) : color;
			}
		}
		SDL_UnlockTexture(art.Overlay.get());

		const auto& dest = render::DestinationRect;
		const float scaleX = static_cast<float>(dest.w) / screen.Width;
		const float scaleY = static_cast<float>(dest.h) / screen.Height;
		const float left = dest.x + scaleX * rect.XPosition + offsetX * fullscrn::ScaleX;
		const float top = dest.y + scaleY * rect.YPosition + offsetY * fullscrn::ScaleY;
#if SDL_VERSION_ATLEAST(2, 0, 10)
		SDL_FRect target{left, top, rect.Width * scaleX, rect.Height * scaleY};
		SDL_RenderCopyF(winmain::Renderer, art.Overlay.get(), nullptr, &target);
#else
		SDL_Rect target{static_cast<int>(round(left)), static_cast<int>(round(top)),
		                static_cast<int>(round(rect.Width * scaleX)), static_cast<int>(round(rect.Height * scaleY))};
		SDL_RenderCopy(winmain::Renderer, art.Overlay.get(), nullptr, &target);
#endif
	}

	void BallMenu()
	{
		if (ballSkins.empty() || !ImGui::BeginMenu("Ball Skin"))
			return;
		auto& selected = options::Options.TexturePackId.V == "Neon" ? options::Options.NeonSkin.V : options::Options.BallSkin.V;
		if (ImGui::MenuItem("Table default", nullptr, !ballSkins.count(selected)))
			selected.clear();
		for (auto& entry : ballSkins)
		{
			auto& art = entry.second;
			if (!art.Preview)
			{
				art.Preview.reset(CreateTexture(art, SDL_TEXTUREACCESS_STATIC));
				if (art.Preview)
					SDL_UpdateTexture(art.Preview.get(), nullptr, art.Colors.data(), art.Width * sizeof(ColorRgba));
			}
			if (art.Preview)
			{
				float size = ImGui::GetTextLineHeight() * 1.6f;
				ImGui::Image(art.Preview.get(), ImVec2(size, size));
				ImGui::SameLine();
			}
			if (ImGui::MenuItem(entry.first.c_str(), nullptr, entry.first == selected))
				selected = entry.first;
		}
		ImGui::EndMenu();
	}

}

Mix_Chunk* TexturePacks::SoundForGroup(int groupIndex, Mix_Chunk* original)
{
	auto sound = activeSounds.find(groupIndex);
	return sound == activeSounds.end() ? original : sound->second.get();
}

void TexturePacks::Clear()
{
	contrastBall.Overlay.reset();
	activeSounds.clear();
	midi::SetThemeMusic(nullptr);
	activeMusic.track.reset();
	activeMusic.data.clear();
	highResolution.clear();
	ballSkins.clear();
	originals.clear();
	packs.clear();
	errors.clear();
	lastError.clear();
}

void TexturePacks::Load(const char* basePath)
{
	if (basePath)
		root = fs::u8path(basePath) / "Themes";
	auto saved = options::Options.TexturePackId.V;
	// A failed live reload keeps the current pixels and mixer chunks.
	packs.clear();
	errors.clear();
	lastError.clear();
	if (basePath)
		options::Options.TexturePackId.V.clear();
	try
	{
		if (fs::exists(root))
		{
			auto folder = fs::canonical(root);
			for (const auto& entry : fs::directory_iterator(folder))
			{
				auto id = entry.path().filename().u8string();
				try
				{
					if (!entry.is_directory() || id.find_first_of("\r\n") != std::string::npos)
						continue;
					auto directory = fs::canonical(entry.path());
					if (directory.parent_path() != folder || directory != entry.path())
						throw std::runtime_error("Expected a local pack folder");
					Discover(directory);
				}
				catch (const std::exception& error)
				{
					errors.push_back(id + ": " + error.what());
				}
			}
		}
	}
	catch (const std::exception& error)
	{
		errors.push_back(error.what());
	}
	if (!saved.empty())
		Select(saved);
}

void TexturePacks::DrawSprites(const std::vector<render_sprite*>& sprites, const std::vector<render_sprite*>& balls,
                               int offsetX, int offsetY)
{
	auto skin = ballSkins.find(options::Options.TexturePackId.V == "Neon" ?
	                            options::Options.NeonSkin.V : options::Options.BallSkin.V);
	if (options::Options.HighContrastBall && contrastBall.Colors.empty())
	{
		for (int y = 0; y < 64; ++y)
		{
			for (int x = 0; x < 64; ++x)
			{
				float dx = x - 31.5f, dy = y - 31.5f;
				float radius = std::sqrt(dx * dx + dy * dy);
				contrastBall.Colors.push_back(radius < 23 ? ColorRgba{255, 250, 42, 255} :
				                              radius < 30 ? ColorRgba::Black() : ColorRgba::White());
			}
		}
	}
	const bool enlarged = render::DestinationRect.w > render::vscreen->Width ||
	                      render::DestinationRect.h > render::vscreen->Height;
	auto drawFrame = [&](const render_sprite* sprite) {
		auto frame = highResolution.find(sprite->Bmp);
		if (frame != highResolution.end())
			DrawArtwork(frame->second, *sprite, offsetX, offsetY);
	};

	if (enlarged && !highResolution.empty())
		for (auto sprite : sprites)
			drawFrame(sprite);
	for (auto ball : balls)
	{
		if (!ball->Bmp)
			continue;
		if (options::Options.HighContrastBall)
			DrawArtwork(contrastBall, *ball, offsetX, offsetY);
		else if (skin != ballSkins.end())
			DrawArtwork(skin->second, *ball, offsetX, offsetY);
		else if (enlarged)
			drawFrame(ball);
	}
}

bool TexturePacks::Theme(const std::string& id)
{
	auto& settings = options::Options;
	if (id == "neon" && !pb::FullTiltMode)
	{
		auto previous = settings.TexturePackId.V;
		Select("Neon");
		if (!lastError.empty())
			return false;
		if (previous != "Neon")
			settings.BeforeNeon.V = previous;
	}
	else if (settings.TexturePackId.V == "Neon")
	{
		Select(settings.BeforeNeon.V);
		if (!lastError.empty())
			Select("");
		settings.BeforeNeon.V.clear();
	}
	settings.TableThemeId.V = id;
	return true;
}

void TexturePacks::Menu()
{
	BallMenu();
	if (!ImGui::BeginMenu("Textures and Sounds"))
		return;
	const auto& selected = options::Options.TexturePackId.V;
	if (ImGui::MenuItem("Original", nullptr, selected.empty()))
		Select("");
	for (const auto& pack : packs)
	{
		ImGui::PushID(pack.first.c_str());
		if (ImGui::MenuItem(pack.second.Name.c_str(), nullptr, selected == pack.first))
		{
			if (pack.first == "Neon") Theme("neon");
			else Select(pack.first);
		}
		ImGui::PopID();
	}
	ImGui::Separator();
	if (ImGui::MenuItem("Reload packs"))
		Load(nullptr);
	if (!lastError.empty())
		ImGui::TextWrapped("%s", lastError.c_str());
	for (const auto& error : errors)
		ImGui::TextWrapped("%s", error.c_str());
	ImGui::EndMenu();
}
