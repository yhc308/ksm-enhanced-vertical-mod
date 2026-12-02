#include <catch2/catch.hpp>
#include <filesystem>
#include "Common/FsUtils.hpp"
#include "Ini/ConfigIni.hpp"
#include "NocoUI/Init.hpp"
#include "Scenes/Select/SelectMenu.hpp"
#include "Scenes/Select/MenuItem/ISelectMenuItem.hpp"
#include "Scenes/Select/SelectMenuCacheDb.hpp"

CATCH_TRANSLATE_EXCEPTION(const Error& error)
{
	return error.what().toUTF8();
}

namespace
{
	class SelectFixture
	{
	private:
		Array<std::pair<String, String>> m_config;
		Array<FilePath> m_files;
		Array<FilePath> m_directories;

	public:
		const String token = U"migration230_" + Format(Time::GetMicrosec());
		const String folderName = token + U"_日本語 中文 한국어 🎵";
		const FilePath folder = FileSystem::PathAppend(FsUtils::SongsDirectoryPath(), folderName);
		const FilePath song = FileSystem::PathAppend(folder, U"譜面");
		const FilePath chart = FileSystem::PathAppend(song, U"chart.ksh");
		int exits = 0;
		Array<String> errors;

		SelectFixture()
		{
			for (const StringView key : { ConfigIni::Key::kSelectDirectory, ConfigIni::Key::kSelectSongIndex,
				ConfigIni::Key::kSelectDifficulty, ConfigIni::Key::kSelectSortType,
				ConfigIni::Key::kAlwaysShowOtherFolders, ConfigIni::Key::kHideAllFolder })
			{
				m_config.emplace_back(String{ key }, String{ ConfigIni::GetString(key) });
			}
			ConfigIni::SetString(ConfigIni::Key::kSelectDirectory, U"");
			ConfigIni::SetString(ConfigIni::Key::kSelectSortType, U"name");
			ConfigIni::SetInt(ConfigIni::Key::kSelectSongIndex, 0);
			ConfigIni::SetInt(ConfigIni::Key::kSelectDifficulty, 0);
			ConfigIni::SetBool(ConfigIni::Key::kAlwaysShowOtherFolders, false);
			ConfigIni::SetBool(ConfigIni::Key::kHideAllFolder, false);
			REQUIRE_FALSE(FileSystem::Exists(folder));
			REQUIRE(FileSystem::CreateDirectories(song));
			m_directories = { song, folder };
			m_files.push_back(chart);
			TextWriter writer{ chart };
			REQUIRE(writer.isOpen());
			writer.write(U"title=SearchNeedle\nartist=fixture\ndifficulty=light\nlevel=1\nt=120\nver=171\n--\n1000|00|--\n0000|00|--\n--\n");
		}

		~SelectFixture()
		{
			SelectMenuCacheDb::Invalidate(folder);
			std::error_code error;
			for (const auto& path : m_files)
			{
				std::filesystem::remove(std::filesystem::path{ path.toWstr() }, error);
			}
			for (const auto& path : m_directories)
			{
				// Only our known empty directories; never a recursive deletion.
				std::filesystem::remove(std::filesystem::path{ path.toWstr() }, error);
			}
			for (const auto& [key, value] : m_config) ConfigIni::SetString(key, value);
		}

		String addFavorite()
		{
			const String name = token + U"_お気に入り";
			const FilePath path = FileSystem::PathAppend(FsUtils::SongsDirectoryPath(), name + U".fav");
			REQUIRE_FALSE(FileSystem::Exists(path));
			m_files.push_back(path);
			TextWriter writer{ path, TextEncoding::UTF8_WITH_BOM };
			REQUIRE(writer.isOpen());
			// Native legacy favorite paths may use backslashes. The Unicode
			// chart and its EX maximum must survive this path through the menu.
			writer.writeln(folderName + U"\\譜面");
			return name;
		}

		std::unique_ptr<SelectMenu> makeMenu()
		{
			// Empty Canvas avoids image/font/UI dependencies. No audio backend
			// is initialized and the fixture contains no media or sound assets.
			if (!noco::IsInitialized())
			{
				noco::Init(noco::AddNocoUILicenseYN::No, noco::AddMagicEnumLicenseYN::No);
			}
			return std::make_unique<SelectMenu>(noco::Canvas::Create(),
				[](FilePathView, MusicGame::IsAutoPlayYN, const Optional<CoursePlayState>&) {},
				[this](StringView error) { errors.push_back(String{ error }); },
				[this] { ++exits; }, [] {});
		}
	};

	void Search(SelectMenu& menu, StringView query)
	{
		menu.enterSearchMode();
		menu.setSearchQuery(query);
		REQUIRE(menu.isSearchActive());
		REQUIRE_FALSE(menu.empty());
	}
}

TEST_CASE("Native folder search works before entry and leaves the filter when opening a folder", "[Migration230][Select][Search]")
{
	SelectFixture fixture;
	auto menu = fixture.makeMenu();
	REQUIRE_FALSE(menu->isFolderOpen());
	Search(*menu, fixture.folderName);
	REQUIRE(menu->cursorMenuItem().isFolder());
	REQUIRE(menu->cursorMenuItem().fullPath() == FileSystem::FullPath(fixture.folder));
	menu->decide();
	REQUIRE_FALSE(menu->isLoadingFolder());
	REQUIRE_FALSE(menu->isSearchActive());
	REQUIRE(menu->searchQuery().isEmpty());
	REQUIRE(menu->folderState().folderType == SelectFolderState::kDirectory);
	REQUIRE(fixture.exits == 1);

	// A current folder cannot appear as its own search-result destination.
	Search(*menu, fixture.folderName);
	REQUIRE(menu->cursorMenuItem().fullPath().isEmpty());
	menu->exitSearchMode();
	menu->closeFolder(PlaySeYN::No);

	// Built-in All/Courses destinations are excluded from candidate search.
	Search(*menu, U"All");
	REQUIRE(menu->cursorMenuItem().fullPath().isEmpty());
	menu->setSearchQuery(U"Courses");
	REQUIRE(menu->cursorMenuItem().fullPath().isEmpty());
	REQUIRE(fixture.errors.isEmpty());
}

TEST_CASE("Search reload discovers a new Unicode favorite and preserves native chart metadata and EX", "[Migration230][Select][Search][EX]")
{
	SelectFixture fixture;
	for (const StringView sort : { U"name", U"level" })
	{
		ConfigIni::SetString(ConfigIni::Key::kSelectDirectory, fixture.folderName);
		ConfigIni::SetString(ConfigIni::Key::kSelectSortType, sort);
		auto menu = fixture.makeMenu();
		REQUIRE_FALSE(menu->isLoadingFolder());
		Search(*menu, U"searchneedle");
		const auto* info = menu->cursorMenuItem().chartInfoPtr(0);
		REQUIRE(info != nullptr);
		REQUIRE(info->exMaximum() == 5);
		REQUIRE(info->title() == U"SearchNeedle");
		const FilePath selectedChart{ info->chartFilePath() };
		menu->setSearchQuery(U"searchneedlex");
		REQUIRE(menu->cursorMenuItem().fullPath().isEmpty());
		menu->setSearchQuery(U"SEARCHNEEDLE");
		REQUIRE(menu->currentChartFilePath().has_value());
		REQUIRE(*menu->currentChartFilePath() == selectedChart);
		menu->exitSearchMode();
		menu->closeFolder(PlaySeYN::No);
	}

	ConfigIni::SetString(ConfigIni::Key::kSelectDirectory, U"");
	ConfigIni::SetString(ConfigIni::Key::kSelectSortType, U"name");
	auto menu = fixture.makeMenu();
	Search(*menu, fixture.token);
	const String favoriteName = fixture.addFavorite();
	// The same reload path used after creating a favorite must refresh folder
	// candidates even when "always show other folders" is disabled.
	menu->reloadCurrentDirectory(RefreshSongPreviewYN::No, ReloadFromDiskYN::Yes, CheckFileChangesYN::No);
	menu->setSearchQuery(favoriteName);
	REQUIRE(menu->cursorMenuItem().fullPath() == U"?" + favoriteName);
	menu->decide();
	REQUIRE_FALSE(menu->isSearchActive());
	REQUIRE(menu->folderState().folderType == SelectFolderState::kFavorite);
	Search(*menu, U"searchneedle");
	const auto* favoriteInfo = menu->cursorMenuItem().chartInfoPtr(0);
	REQUIRE(favoriteInfo != nullptr);
	REQUIRE(favoriteInfo->exMaximum() == 5);
	REQUIRE(favoriteInfo->title() == U"SearchNeedle");
	REQUIRE(fixture.errors.isEmpty());
}
