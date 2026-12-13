#include "pch.h"
#include "TexturePacks.h"

#include "GroupData.h"
#include "loader.h"
#include "options.h"
#include "pb.h"
#include "render.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>

namespace
{
	namespace fs = std::filesystem;
	using Json = nlohmann::json;

	struct Pack
	{
		std::string Name;
		fs::path Directory;
		Json Textures;
	};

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

	Pixels ReadTexture(const fs::path& path, const gdrv_bitmap8& target)
	{
		// Check the dimensions before SDL allocates a surface.
		using Stream = std::unique_ptr<SDL_RWops, decltype(&SDL_RWclose)>;
		Stream file(SDL_RWFromFile(path.u8string().c_str(), "rb"), SDL_RWclose);
		if (!file)
			throw std::runtime_error(SDL_GetError());
		if (SDL_ReadLE16(file.get()) != 0x4d42 || SDL_RWseek(file.get(), 14, RW_SEEK_SET) != 14 ||
		    SDL_ReadLE32(file.get()) != 40)
			throw std::runtime_error("Expected a Windows BMP");
		const auto width = SDL_ReadLE32(file.get());
		const auto height = SDL_ReadLE32(file.get());
		if (width != static_cast<unsigned>(target.Width) || height != static_cast<unsigned>(target.Height))
			throw std::runtime_error("Expected " + std::to_string(target.Width) + "x" + std::to_string(target.Height));
		if (SDL_ReadLE16(file.get()) != 1 || SDL_ReadLE16(file.get()) != 24 || SDL_ReadLE32(file.get()) != 0)
			throw std::runtime_error("Expected uncompressed 24-bit color");
		if (SDL_RWseek(file.get(), 0, RW_SEEK_SET) != 0)
			throw std::runtime_error(SDL_GetError());

		using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)>;
		Surface image(SDL_LoadBMP_RW(file.get(), 0), SDL_FreeSurface);
		if (!image)
			throw std::runtime_error(SDL_GetError());
		Pixels pixels(target.Stride * target.Height);
		if (SDL_ConvertPixels(target.Width, target.Height, image->format->format, image->pixels, image->pitch,
		                      SDL_PIXELFORMAT_ARGB8888, pixels.data(), target.Stride * sizeof(ColorRgba)) != 0)
			throw std::runtime_error(SDL_GetError());
		return pixels;
	}

	Replacements Prepare(const Pack& pack)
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
					result.emplace(target, ReadTexture(LocalFile(pack.Directory, file), *target));
				}
				catch (const std::exception& error)
				{
					throw std::runtime_error(file + ": " + error.what());
				}
			}
		}
		if (result.empty())
			throw std::runtime_error("No texture frames specified");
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
		if (!id.empty())
		{
			try
			{
				auto pack = packs.find(id);
				if (pack == packs.end())
					throw std::runtime_error("Pack unavailable");
				pending = Prepare(pack->second);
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
				if (!source[i].Color)
					entry.second[i] = source[i];
				else
					entry.second[i].SetAlpha(source[i].GetAlpha());
			}
			SetPixels(bitmap, entry.second);
		}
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
		if (data.at("version") != 1 || !data.at("textures").is_object() || !data.at("dataSets").is_array())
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
		packs.emplace(directory.filename().u8string(), Pack{data.at("name"), directory, data.at("textures")});
	}
}

void TexturePacks::Clear()
{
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
	Select("");
	Clear();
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
	if (!ImGui::BeginMenu("Textures"))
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
