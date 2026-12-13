#include "pch.h"
#include "TexturePacks.h"

#include "GroupData.h"
#include "loader.h"
#include "options.h"
#include "pb.h"
#include "render.h"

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
	};

	using Chunk = std::unique_ptr<Mix_Chunk, decltype(&Mix_FreeChunk)>;
	using Sounds = std::map<int, Chunk>;
	Sounds activeSounds;
	using Pixels = std::vector<ColorRgba>;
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

	Pixels ReadTexture(const Bytes& bytes, const gdrv_bitmap8& target)
	{
		int width, height, channels;
		const auto size = static_cast<int>(bytes.size());
		if (!stbi_info_from_memory(bytes.data(), size, &width, &height, &channels))
			throw std::runtime_error("Expected a PNG or BMP image");
		if (width != target.Width || height != target.Height)
			throw std::runtime_error("Expected " + std::to_string(target.Width) + "x" + std::to_string(target.Height));

		using Image = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;
		Image image(stbi_load_from_memory(bytes.data(), size, &width, &height, &channels, STBI_rgb_alpha),
		            stbi_image_free);
		if (!image || width != target.Width || height != target.Height)
			throw std::runtime_error("Cannot decode image");
		Pixels pixels(target.Stride * target.Height);
		auto rgba = image.get();
		for (int y = 0; y < height; ++y)
		{
			for (int x = 0; x < width; ++x, rgba += 4)
				pixels[y * target.Stride + x] = ColorRgba{rgba[0], rgba[1], rgba[2], rgba[3]};
		}
		return pixels;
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

	Replacements PrepareTextures(const Pack& pack, MediaReader& reader)
	{
		Replacements result;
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
				if (!target || !table.GetZMap(index + static_cast<int>(i)) || result.count(target))
					throw std::runtime_error("Expected a unique depth-mapped sprite for " + group);
				auto file = frames[i].get<std::string>();
				try
				{
					result.emplace(target, ReadTexture(reader.Read(file), *target));
				}
				catch (const std::exception& error)
				{
					throw std::runtime_error(file + ": " + error.what());
				}
			}
		}
		if (result.empty() && pack.Sounds.empty())
			throw std::runtime_error("Specify at least one texture or sound");
		return result;
	}

	void SetPixels(gdrv_bitmap8& target, const Pixels& pixels)
	{
		std::copy(pixels.begin(), pixels.end(), target.BmpBufPtr1);
		if (target.Texture)
			SDL_UpdateTexture(target.Texture, nullptr, target.BmpBufPtr1, target.Stride * sizeof(ColorRgba));
		render::invalidate_bitmap(&target);
	}

	void Select(const std::string& id)
	{
		lastError.clear();
		Replacements pending;
		Sounds sounds;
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
			}
			catch (const std::exception& error)
			{
				lastError = id + ": " + error.what();
				return;
			}
		}

		// Validate the complete pack before changing any live sprites.
		for (const auto& entry : originals)
			SetPixels(*entry.first, entry.second);
		originals.clear();
		for (auto& entry : pending)
		{
			auto& bitmap = *entry.first;
			auto source = bitmap.BmpBufPtr1;
			originals.emplace(&bitmap, Pixels(source, source + entry.second.size()));
			for (size_t i = 0; i < entry.second.size(); ++i)
			{
				auto& pixel = entry.second[i];
				int alpha = pixel.GetAlpha();
				auto blend = [alpha](int front, int back) {
					return static_cast<uint8_t>((alpha * front + (255 - alpha) * back + 127) / 255);
				};
				const auto original = source[i];
				if (!original.Color || alpha == 0)
					pixel = original;
				else
					pixel = ColorRgba{blend(pixel.GetRed(), original.GetRed()),
					                  blend(pixel.GetGreen(), original.GetGreen()),
					                  blend(pixel.GetBlue(), original.GetBlue()), original.GetAlpha()};
			}
			SetPixels(bitmap, entry.second);
		}
		activeSounds.swap(sounds);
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
		if (data.at("version") != 1 || !textures.is_object() || !sounds.is_object() || !data.at("dataSets").is_array())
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
		packs.emplace(directory.filename().u8string(), Pack{data.at("name"), directory, std::move(textures), std::move(sounds)});
	}
}

Mix_Chunk* TexturePacks::SoundForGroup(int groupIndex, Mix_Chunk* original)
{
	auto sound = activeSounds.find(groupIndex);
	return sound == activeSounds.end() ? original : sound->second.get();
}

void TexturePacks::Clear()
{
	activeSounds.clear();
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

void TexturePacks::Menu()
{
	if (!ImGui::BeginMenu("Textures and Sounds"))
		return;
	const auto& selected = options::Options.TexturePackId.V;
	if (ImGui::MenuItem("Original", nullptr, selected.empty()))
		Select("");
	for (const auto& pack : packs)
	{
		ImGui::PushID(pack.first.c_str());
		if (ImGui::MenuItem(pack.second.Name.c_str(), nullptr, selected == pack.first))
			Select(pack.first);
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
