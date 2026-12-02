#include "SkinPreset.hpp"
#include "I18n/I18n.hpp"
#include "Ini/ConfigIni.hpp"
#include <cstdio>
#ifdef _WIN32
#include <Siv3D/Windows/Windows.hpp>
#endif

namespace SkinPreset
{
	namespace
	{
		Settings g_currentSettings;
		HashTable<String, FilePath> g_resolvedImagePaths;
		HashTable<String, FilePath> g_resolvedMaskPaths;
		Array<String> g_registeredTextureNames;
		template <class T>
		T Read(const JSON& json, StringView key, const T& fallback)
		{
			return json.isObject() && json.hasElement(key) ? json[key].getOr<T>(fallback) : fallback;
		}
		FilePath GetBaseImageDirectory()
		{
			return FsUtils::GetResourcePath(U"imgs/");
		}
		FilePath GetUserSkinDirectory()
		{
			return FsUtils::GetResourcePath(U"skins/");
		}
		FilePath GetSettingsFilePath()
		{
			return FileSystem::PathAppend(FsUtils::AppDataDirectoryPath(), U"skin_preset.json");
		}
		Optional<std::string> ReadBytes(FilePathView path)
		{
			BinaryReader reader{ path };
			if (!reader || reader.size() < 0)
				return none;
			std::string bytes(static_cast<size_t>(reader.size()), '\0');
			if (!bytes.empty() && reader.read(bytes.data(), bytes.size()) != static_cast<int64>(bytes.size()))
				return none;
			return bytes;
		}
		bool WriteVerifiedBytes(FilePathView path, const std::string& bytes)
		{
			BinaryWriter writer{ path };
			if (!writer)
				return false;
			if (!bytes.empty())
				writer.write(bytes.data(), bytes.size());
			writer.close();
			const auto verified = ReadBytes(path);
			return verified && *verified == bytes;
		}
		bool ReplaceFile(FilePathView source, FilePathView destination)
		{
#ifdef _WIN32
			return MoveFileExW(String{ source }.toWstr().c_str(), String{ destination }.toWstr().c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
			return std::rename(String{ source }.toUTF8().c_str(), String{ destination }.toUTF8().c_str()) == 0;
#endif
		}
		template <class Write>
		bool WriteSettingsSafely(Write&& write)
		{
			try
			{
				return write();
			}
			catch (const Error& error)
			{
				Logger << U"[skin preset] Settings write failed: " << error.what();
			}
			catch (const std::exception& error)
			{
				Logger << U"[skin preset] Settings write failed: " << Unicode::FromUTF8(error.what());
			}
			return false;
		}
		bool IsImage(FilePathView path)
		{
			const auto ext = FileSystem::Extension(path).lowercased();
			return ext == U"png" || ext == U"gif" || ext == U"jpg" || ext == U"jpeg" || ext == U"bmp" || ext == U"webp";
		}
		String GetLogicalImagePath(FilePathView input)
		{
			String path{ input };
			path.replace(U'\\', U'/');
			if (path.starts_with(U"imgs/"))
				return path.substr(5);
			const auto root = GetBaseImageDirectory();
			if (path.starts_with(root))
				return path.substr(root.size());
			return path;
		}
		FilePath CreateMissingImagePlaceholder(FilePathView name, FilePathView base)
		{
			// Keep sprite-sheet geometry; a zero-sized Texture would divide tiles by zero.
			const auto info = ImageDecoder::GetImageInfo(base);
			const Size size = info ? info->size : Size{ 32, 32 };
			const auto dir = FileSystem::PathAppend(FsUtils::AppDataDirectoryPath(), U"cache/skin-errors/");
			FileSystem::CreateDirectories(dir);
			const auto path = FileSystem::PathAppend(dir, Format(size.x, U"x", size.y, U".png"));
			if (!FileSystem::IsFile(path) && !Image{ size, Palette::Yellow }.save(path))
				throw Error{ U"Cannot create missing-image placeholder: " + String{ name } };
			return path;
		}
	}

	Array<Entry> Discover()
	{
		Array<Entry> result;
		const auto addEntry = [&](const String& name, FilePathView path)
		{
			Entry entry{ name, U"", U"" };
			const auto metaPath = FileSystem::PathAppend(path, U"skin.json");
			if (FileSystem::IsFile(metaPath))
			{
				const auto meta = JSON::Load(metaPath);
				if (meta && meta.isObject())
				{
					entry.author = Read<String>(meta, U"author", U"");
					entry.description = Read<String>(meta, U"description", U"");
				}
				else
					entry.description = I18n::Get(I18n::Mod::SkinReadError);
			}
			result.push_back(std::move(entry));
		};
		addEntry(U"default", GetBaseImageDirectory());
		if (FileSystem::IsDirectory(GetUserSkinDirectory()))
			for (const auto& path : FileSystem::DirectoryContents(GetUserSkinDirectory(), Recursive::No))
			{
				if (!FileSystem::IsDirectory(path))
					continue;
				const String name = FsUtils::DirectoryNameByDirectoryPath(path);
				if (name.lowercased() != U"default")
					addEntry(name, path);
			}
		result.sort_by([](const Entry& a, const Entry& b)
					   {
						   if (a.folder == U"default" || b.folder == U"default")
							   return a.folder == U"default" && b.folder != U"default";
						   const auto al = a.folder.lowercased(), bl = b.folder.lowercased();
						   return al == bl ? a.folder < b.folder : al < bl;
					   });
		return result;
	}

	const Settings& Current()
	{
		return g_currentSettings;
	}

	void Settings::setMovieOpacityPercent(int32 percent)
	{
		movieOpacityPercent = (Clamp(percent, 0, 100) + 5) / 10 * 10;
		lastMovieOpacityPercent = InRange(lastMovieOpacityPercent, 10, 100) ? (lastMovieOpacityPercent + 5) / 10 * 10 : 100;
		if (movieOpacityPercent > 0)
			lastMovieOpacityPercent = movieOpacityPercent;
	}
	void Settings::setMovieEnabled(bool enabled)
	{
		setMovieOpacityPercent(movieOpacityPercent);
		if (!enabled)
			movieOpacityPercent = 0;
		else if (movieOpacityPercent == 0)
			movieOpacityPercent = lastMovieOpacityPercent;
	}

	void Settings::sanitize()
	{
		background1Brightness = Clamp(background1Brightness, 0, 100);
		background2Opacity = Clamp(background2Opacity, 0, 100);
		laserWidthPercent = std::isfinite(laserWidthPercent) ? Clamp(laserWidthPercent, 50.0, 200.0) : 100.0;
		noteHeightPercent = Clamp(noteHeightPercent, 50, 200);
		slamThicknessPercent = (Clamp(slamThicknessPercent, 50, 200) + 2) / 5 * 5;
		keyBeamLengthPercent = (Clamp(keyBeamLengthPercent, 25, 100) + 12) / 25 * 25;
		keyBeamOpacityPercent = (Clamp(keyBeamOpacityPercent, 0, 100) + 5) / 10 * 10;
		setMovieOpacityPercent(movieOpacityPercent);
		keyBeamMode = static_cast<KeyBeamMode>(Clamp(static_cast<int32>(keyBeamMode), 0, 5));
		if (keyBeamMode == KeyBeamMode::Off)
		{
			keyBeamMode = KeyBeamMode::Normal;
			keyBeamOpacityPercent = 0;
		}
		indicatorPortrait = static_cast<IndicatorPortrait>(Clamp(static_cast<int32>(indicatorPortrait), 0, 2));
		if (movieLayout != MovieLayout::LaneReference && movieLayout != MovieLayout::FillScreen)
			movieLayout = MovieLayout::LaneReference;
		keyBeamMode = static_cast<KeyBeamMode>(Clamp(static_cast<int32>(keyBeamMode), 0, 5));
	}

	double StepLaserPercent(double value, int32 direction)
	{
		if (direction == 0)
			return value;
		if (Abs(value - kVerticalLaserPercent) < 0.00001)
			return direction > 0 ? 75.0 : 70.0;
		if (direction > 0)
		{
			if (value < kVerticalLaserPercent && value + 5.0 > kVerticalLaserPercent)
				return kVerticalLaserPercent;
			return Min(200.0, value + 5.0);
		}
		if (value > kVerticalLaserPercent && value - 5.0 < kVerticalLaserPercent)
			return kVerticalLaserPercent;
		return Max(50.0, value - 5.0);
	}

	void Initialize()
	{
		if (!FileSystem::IsDirectory(GetBaseImageDirectory()))
			throw Error{ I18n::Get(I18n::Mod::DefaultSkinMissing, U"imgs") };
		const auto json = JSON::Load(GetSettingsFilePath());
		Settings settings;
		if (json)
		{
			settings.slamThicknessPercent = Read<int32>(json, U"slamThicknessPercent", 100);
			settings.keyBeamLengthPercent = Read<int32>(json, U"keyBeamLengthPercent", 100);
			settings.keyBeamOpacityPercent = Read<int32>(json, U"keyBeamOpacityPercent", 100);
			settings.folder = Read<String>(json, U"folder", U"default");
			settings.missing = Read<String>(json, U"missing", U"default") == U"error" ? MissingMode::Error : MissingMode::Default;
			settings.background1Brightness = Read<int32>(json, U"background1Brightness", 100);
			settings.background2Opacity = Read<int32>(json, U"background2Opacity", 100);
			settings.laserWidthPercent = Read<double>(json, U"laserWidthPercent", 100.0);
			settings.noteHeightPercent = Read<int32>(json, U"noteHeightPercent", 100);
			settings.indicatorPortrait = static_cast<IndicatorPortrait>(Read<int32>(json, U"indicatorPortrait", 1));
			settings.indicatorLandscape = Read<bool>(json, U"indicatorLandscape", true);
			settings.keyBeamMode = static_cast<KeyBeamMode>(Read<int32>(json, U"keyBeamMode", 1));
			settings.movieLayout = Read<String>(json, U"movieLayout", U"lane-reference") == U"fill-screen" ? MovieLayout::FillScreen : MovieLayout::LaneReference;
			settings.movieOpacityPercent = Read<int32>(json, U"movieOpacityPercent", 100);
			settings.lastMovieOpacityPercent = Read<int32>(json, U"lastMovieOpacityPercent", settings.movieOpacityPercent > 0 ? settings.movieOpacityPercent : 100);
			settings.previewMovieEnabled = Read<bool>(json, U"previewMovieEnabled", true);
		}
		settings.sanitize();
		// The original game may have changed MOVIE without touching the mod JSON.
		// Reconcile in memory only; loading never rewrites either settings file.
		settings.setMovieEnabled(ConfigIni::GetInt(ConfigIni::Key::kBGMovie, 1) == 1);
		const auto entries = Discover();
		if (!entries.any([&](const Entry& e)
						 {
							 return e.folder == settings.folder;
						 }))
			settings.folder = U"default";
		g_currentSettings = settings;
		g_resolvedImagePaths.clear();
		g_resolvedMaskPaths.clear();
		noco::Asset::SetTextureLoader([](FilePathView path, noco::MipmapEnabledYN mip)
									  {
										  String normalized{ path };
										  normalized.replace(U'\\', U'/');
										  if (normalized.starts_with(U"imgs/"))
											  return LoadTexture(path, mip ? TextureDesc::Mipped : TextureDesc::Unmipped);
										  return Texture{ noco::Asset::GetFullPath(path), mip ? TextureDesc::Mipped : TextureDesc::Unmipped };
									  },
									  [](FilePathView path)
									  {
										  return String{ path }.replaced(U'\\', U'/').starts_with(U"imgs/");
									  });
	}

	FilePath Resolve(FilePathView logicalPath)
	{
		const String name = GetLogicalImagePath(logicalPath);
		if (const auto it = g_resolvedImagePaths.find(name); it != g_resolvedImagePaths.end())
			return it->second;
		const auto base = FileSystem::PathAppend(GetBaseImageDirectory(), name);
		const auto selected = g_currentSettings.folder == U"default" ? base : FileSystem::PathAppend(GetUserSkinDirectory(), g_currentSettings.folder + U"/" + name);
		// Unknown legacy background/icon names retain the original caller's fallback.
		if (!FileSystem::IsFile(base) && !FileSystem::IsFile(selected))
			return selected;
		FilePath path;
		// Decode validation also treats corrupt images as missing, once per selection.
		if (FileSystem::IsFile(selected) && !Image{ selected }.isEmpty())
			path = selected;
		else if (g_currentSettings.missing == MissingMode::Default || g_currentSettings.folder == U"default")
		{
			if (!FileSystem::IsFile(base) || Image{ base }.isEmpty())
				throw Error{ I18n::Get(I18n::Mod::SkinImageUnreadable, name) };
			path = base;
		}
		else
			path = CreateMissingImagePlaceholder(name, base);
		g_resolvedImagePaths[name] = path;
		return path;
	}

	FilePath ResolveMask(FilePathView logicalPath, Size minimumSize)
	{
		const String name = GetLogicalImagePath(logicalPath);
		const String key = name + U":" + Format(minimumSize.x, U"x", minimumSize.y);
		if (const auto it = g_resolvedMaskPaths.find(key); it != g_resolvedMaskPaths.end())
			return it->second;
		const auto base = FileSystem::PathAppend(GetBaseImageDirectory(), name);
		const auto selected = g_currentSettings.folder == U"default" ? base : FileSystem::PathAppend(GetUserSkinDirectory(), g_currentSettings.folder + U"/" + name);
		const auto usable = [minimumSize](FilePathView path)
		{
			if (!FileSystem::IsFile(path))
				return false;
			const Image image{ path };
			return !image.isEmpty() && image.width() >= minimumSize.x && image.height() >= minimumSize.y;
		};
		FilePath path;
		if (usable(selected))
			path = selected;
		else if (selected != base && usable(base))
			path = base;
		g_resolvedMaskPaths[key] = path;
		return path;
	}

	Texture LoadTexture(FilePathView logicalPath, TextureDesc desc)
	{
		return Texture{ Resolve(logicalPath), desc };
	}

	void RegisterTextures()
	{
		g_resolvedMaskPaths.clear();
		for (const auto& key : g_registeredTextureNames)
			TextureAsset::Unregister(key);
		g_registeredTextureNames.clear();
		HashSet<String> names;
		for (const auto& root : { GetBaseImageDirectory(), g_currentSettings.folder == U"default" ? GetBaseImageDirectory() : FileSystem::PathAppend(GetUserSkinDirectory(), g_currentSettings.folder + U"/") })
		{
			if (!FileSystem::IsDirectory(root))
				continue;
			for (const auto& path : FileSystem::DirectoryContents(root, Recursive::Yes))
				if (FileSystem::IsFile(path) && IsImage(path))
				{
					const auto name = FileSystem::RelativePath(path, root);
					if (name != U"preview.png")
						names.insert(name);
				}
		}
		for (const auto& name : names)
		{
			auto data = std::make_unique<TextureAssetData>();
			data->onLoad = [name](TextureAssetData& asset, const String&)
			{
				asset.texture = LoadTexture(name);
				return !asset.texture.isEmpty();
			};
			TextureAsset::Register(name, std::move(data));
			g_registeredTextureNames.push_back(name);
		}
	}

	void Activate(const Settings& settings)
	{
		const bool imagesChanged = g_currentSettings.folder != settings.folder || g_currentSettings.missing != settings.missing;
		g_currentSettings = settings;
		g_currentSettings.sanitize();
		if (!imagesChanged)
			return; // Numeric edits never re-register textures or disturb playback.
		g_resolvedImagePaths.clear();
		g_resolvedMaskPaths.clear();
		noco::Asset::UnloadAllTextures();
		RegisterTextures();
	}

	bool Save(const Settings& settings)
	{
		auto clean = settings;
		clean.sanitize();
		JSON json;
		json[U"slamThicknessPercent"] = clean.slamThicknessPercent;
		json[U"keyBeamLengthPercent"] = clean.keyBeamLengthPercent;
		json[U"keyBeamOpacityPercent"] = clean.keyBeamOpacityPercent;
		json[U"folder"] = settings.folder;
		json[U"missing"] = settings.missing == MissingMode::Error ? U"error" : U"default";
		json[U"background1Brightness"] = clean.background1Brightness;
		json[U"background2Opacity"] = clean.background2Opacity;
		json[U"laserWidthPercent"] = clean.laserWidthPercent;
		json[U"noteHeightPercent"] = clean.noteHeightPercent;
		json[U"indicatorPortrait"] = static_cast<int32>(clean.indicatorPortrait);
		json[U"indicatorLandscape"] = clean.indicatorLandscape;
		json[U"keyBeamMode"] = static_cast<int32>(clean.keyBeamMode);
		json[U"movieLayout"] = clean.movieLayout == MovieLayout::FillScreen ? U"fill-screen" : U"lane-reference";
		json[U"movieOpacityPercent"] = clean.movieOpacityPercent;
		json[U"lastMovieOpacityPercent"] = clean.lastMovieOpacityPercent;
		json[U"previewMovieEnabled"] = clean.previewMovieEnabled;
		const auto path = GetSettingsFilePath(), temp = path + U".tmp";
		if (!json.save(temp))
			return false;
		// Same-directory atomic replacement; preserve the previous settings on failure.
		return ReplaceFile(temp, path);
	}
	bool SetMovieEnabled(bool enabled)
	{
		auto settings = Current();
		settings.setMovieEnabled(enabled);
		const int32 value = enabled ? 1 : 0;
		if (ConfigIni::GetInt(ConfigIni::Key::kBGMovie, 1) != value &&
			!WriteSettingsSafely([&]
								 {
									 return ConfigIni::SaveSelectedIntegers({ { String{ ConfigIni::Key::kBGMovie }, value } });
								 }))
		{
			Logger << U"[skin preset] Could not save native MOVIE selection; previous state retained";
			return false;
		}
		Activate(settings);
		return true;
	}

	bool SaveWithConfig(const Settings& settings, const Array<std::pair<String, int32>>& values, bool persistConfig)
	{
		auto clean = settings;
		clean.sanitize();
		auto configValues = values;
		const int32 movieEnabled = clean.movieOpacityPercent > 0 ? 1 : 0;
		bool hasMovie = false;
		for (const auto& [key, value] : configValues)
			if (key == ConfigIni::Key::kBGMovie)
			{
				if (value != movieEnabled)
				{
					Logger << U"[skin preset] Refusing inconsistent MOVIE and opacity settings";
					return false;
				}
				hasMovie = true;
			}
		if (!hasMovie)
			configValues.emplace_back(String{ ConfigIni::Key::kBGMovie }, movieEnabled);

		const FilePath path = GetSettingsFilePath(), backup = path + U".viewport-rollback";
		if (FileSystem::Exists(backup))
		{
			Logger << U"[skin preset] Existing recovery file must be preserved: " << backup;
			return false;
		}
		const bool existed = FileSystem::Exists(path);
		Optional<std::string> previous;
		if (existed)
		{
			if (!WriteSettingsSafely([&]
									 {
										 previous = ReadBytes(path);
										 return previous && WriteVerifiedBytes(backup, *previous);
									 }))
			{
				// A failed write must not leave our incomplete backup blocking retries.
				// Pre-existing recovery files were rejected before this write attempt.
				if (previous && FileSystem::IsFile(backup) && !FileSystem::Remove(backup))
					Logger << U"[skin preset] Could not remove incomplete settings backup: " << backup;
				Logger << U"[skin preset] Cannot prepare byte-verified settings backup: " << backup;
				return false;
			}
		}
		if (!WriteSettingsSafely([&]
								 {
									 return Save(clean);
								 }))
		{
			if (existed)
				FileSystem::Remove(backup);
			return false;
		}

		const bool configSaved = !persistConfig || WriteSettingsSafely([&]
																	   {
																		   return ConfigIni::SaveSelectedIntegers(configValues);
																	   });
		if (!configSaved)
		{
			const bool restored = WriteSettingsSafely([&]
													  {
														  return existed ? ReplaceFile(backup, path) : !FileSystem::Exists(path) || FileSystem::Remove(path);
													  });
			if (!restored)
				Logger << U"[skin preset] Settings rollback failed; preserve recovery file: " << backup;
			else
				Logger << U"[skin preset] INI save failed; original skin settings restored";
			return false;
		}
		if (!persistConfig)
			for (const auto& [key, value] : configValues)
				ConfigIni::SetInt(key, value);
		if (existed && !FileSystem::Remove(backup))
			Logger << U"[skin preset] Settings saved; could not remove completed backup: " << backup;
		return true;
	}

}
