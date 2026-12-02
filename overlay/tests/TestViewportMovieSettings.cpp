#include <catch2/catch.hpp>
#include <filesystem>
#include <fstream>
#include <optional>
#include <utility>
#ifdef _WIN32
#include <Siv3D/Windows/Windows.hpp>
#endif
#include "Common/FsUtils.hpp"
#include "Common/SkinPreset.hpp"
#include "Ini/ConfigIni.hpp"

namespace
{
	class MovieSettingsFixture
	{
	private:
		const SkinPreset::Settings m_previousSettings = SkinPreset::Current();
		const String m_previousMovie{ ConfigIni::GetString(ConfigIni::Key::kBGMovie) };
		const String m_previousBackground{ ConfigIni::GetString(ConfigIni::Key::kBGDisplayMode) };
		const std::filesystem::path m_path{ FsUtils::GetResourcePath(U"skin_preset.json").toWstr() };
		const std::filesystem::path m_images{ FsUtils::GetResourcePath(U"imgs").toWstr() };
		std::optional<std::string> m_previousBytes;
		const std::filesystem::path m_configPath{ FileSystem::PathAppend(FsUtils::AppDataDirectoryPath(), U"config.ini").toWstr() };
		std::optional<std::string> m_previousConfigBytes;
		bool m_createdImages = false;

	public:
		MovieSettingsFixture()
		{
			// The unit executable owns this fixture directory. Preserve an existing
			// preset byte-for-byte and refuse to overwrite an unfinished save.
			REQUIRE_FALSE(std::filesystem::exists(m_path.wstring() + L".tmp"));
			REQUIRE_FALSE(std::filesystem::exists(m_path.wstring() + L".viewport-rollback"));
			if (std::filesystem::exists(m_path)) m_previousBytes = read();
			REQUIRE_FALSE(std::filesystem::exists(m_configPath.wstring() + L".judge-setting.tmp"));
			if (std::filesystem::exists(m_configPath))
			{
				std::ifstream stream(m_configPath, std::ios::binary);
				m_previousConfigBytes = std::string{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
			}
			if (!std::filesystem::exists(m_images))
			{
				REQUIRE(std::filesystem::create_directory(m_images));
				m_createdImages = true;
			}
		}

		~MovieSettingsFixture()
		{
			std::error_code error;
			if (m_previousBytes)
			{
				std::ofstream stream(m_path, std::ios::binary | std::ios::trunc);
				stream.write(m_previousBytes->data(), static_cast<std::streamsize>(m_previousBytes->size()));
			}
			else
			{
				std::filesystem::remove(m_path, error);
			}
			std::filesystem::remove(m_path.wstring() + L".tmp", error);
			std::filesystem::remove(m_path.wstring() + L".viewport-rollback", error);
			if (m_previousConfigBytes)
			{
				std::ofstream stream(m_configPath, std::ios::binary | std::ios::trunc);
				stream.write(m_previousConfigBytes->data(), static_cast<std::streamsize>(m_previousConfigBytes->size()));
			}
			else std::filesystem::remove(m_configPath, error);
			std::filesystem::remove(m_configPath.wstring() + L".judge-setting.tmp", error);
			SkinPreset::Activate(m_previousSettings);
			ConfigIni::SetString(ConfigIni::Key::kBGMovie, m_previousMovie);
			ConfigIni::SetString(ConfigIni::Key::kBGDisplayMode, m_previousBackground);
			if (m_createdImages) std::filesystem::remove(m_images, error);
		}

		std::string read() const
		{
			std::ifstream stream(m_path, std::ios::binary);
			REQUIRE(stream.is_open());
			return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
		}

		void write(std::string_view bytes)
		{
			std::ofstream stream(m_path, std::ios::binary | std::ios::trunc);
			REQUIRE(stream.is_open());
			stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
			stream.close();
			REQUIRE(stream.good());
		}

		const std::filesystem::path& configPath() const { return m_configPath; }
		bool presetExists() const { return std::filesystem::exists(m_path); }
		void removePreset() { REQUIRE(std::filesystem::remove(m_path)); }

		JSON json() const
		{
			return JSON::Load(Unicode::FromWstring(m_path.wstring()));
		}
	};
}

TEST_CASE("Video display settings default to lane alignment and sanitize unknown layout values", "[Skin][Movie][Settings]")
{
	using namespace SkinPreset;
	const Settings defaults;
	REQUIRE(defaults.movieLayout == MovieLayout::LaneReference);
	REQUIRE(defaults.previewMovieEnabled);
	REQUIRE(defaults.lastMovieOpacityPercent == 100);
	REQUIRE(defaults.movieOpacityPercent == 100);
	for (const int invalid : { -1, 2, 1000 })
	{
		Settings value;
		value.movieLayout = static_cast<MovieLayout>(invalid);
		value.previewMovieEnabled = false;
		value.sanitize();
		REQUIRE(value.movieLayout == MovieLayout::LaneReference);
		REQUIRE_FALSE(value.previewMovieEnabled);
	}
	Settings changed = defaults;
	changed.movieLayout = MovieLayout::FillScreen;
	changed.sanitize();
	REQUIRE(changed.movieLayout == MovieLayout::FillScreen);
	REQUIRE_FALSE(static_cast<bool>(changed == defaults));
	changed = defaults;
	changed.previewMovieEnabled = false;
	REQUIRE_FALSE(static_cast<bool>(changed == defaults));
}

TEST_CASE("Legacy and malformed video fields load safely without changing the saved preset or native movie switch", "[Skin][Movie][Persistence]")
{
	using namespace SkinPreset;
	MovieSettingsFixture fixture;
	const std::string legacy = R"({"folder":"default","background1Brightness":37,"keyBeamMode":0})";
	for (const auto& bytes : { legacy,
		std::string{ R"({"folder":"default","movieLayout":123,"previewMovieEnabled":"hide","movieOpacityPercent":"dark","lastMovieOpacityPercent":"unknown"})" },
		std::string{ R"({"folder":"default","movieLayout":"unknown","previewMovieEnabled":null,"movieOpacityPercent":null,"lastMovieOpacityPercent":null})" } })
	{
		fixture.write(bytes);
		for (const int nativeMovie : { 0, 1 })
		{
			ConfigIni::SetInt(ConfigIni::Key::kBGMovie, nativeMovie);
			Initialize();
			REQUIRE(Current().movieLayout == MovieLayout::LaneReference);
			REQUIRE(Current().previewMovieEnabled);
			REQUIRE(Current().movieOpacityPercent == (nativeMovie ? 100 : 0));
			REQUIRE(Current().lastMovieOpacityPercent == 100);
			REQUIRE(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == nativeMovie);
			REQUIRE(fixture.read() == bytes); // Loading does not migrate the file in place.
			if (bytes == legacy)
			{
				REQUIRE(Current().background1Brightness == 37);
				REQUIRE(Current().keyBeamMode == KeyBeamMode::Normal);
				REQUIRE(Current().keyBeamOpacityPercent == 0);
			}
		}
	}
}

TEST_CASE("Video preset save and reload preserve choices while reconciling native movie visibility", "[Skin][Movie][Persistence]")
{
	using namespace SkinPreset;
	MovieSettingsFixture fixture;
	for (const int nativeMovie : { 0, 1 })
		for (const int nativeBackground : { 0, 1, 2 })
			for (const auto layout : { MovieLayout::LaneReference, MovieLayout::FillScreen })
				for (const bool showPreview : { false, true })
					for (const int opacity : { 0, 50, 100 })
					{
						ConfigIni::SetInt(ConfigIni::Key::kBGMovie, nativeMovie);
						ConfigIni::SetInt(ConfigIni::Key::kBGDisplayMode, nativeBackground);
						Settings value;
						value.movieLayout = layout;
						value.previewMovieEnabled = showPreview;
						value.movieOpacityPercent = opacity;
						value.background1Brightness = 35;
						value.background2Opacity = 65;
						value.laserWidthPercent = kVerticalLaserPercent;
						value.keyBeamLengthPercent = 50;
						REQUIRE(Save(value));
						const auto serialized = fixture.json();
						REQUIRE(serialized[U"movieLayout"].getString() == (layout == MovieLayout::FillScreen ? U"fill-screen" : U"lane-reference"));
						REQUIRE(serialized[U"previewMovieEnabled"].get<bool>() == showPreview);
						REQUIRE(serialized[U"movieOpacityPercent"].get<int32>() == opacity);
						Initialize();
						auto expected = value;
						expected.setMovieEnabled(nativeMovie != 0);
						REQUIRE(static_cast<bool>(Current() == expected));
						REQUIRE(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == nativeMovie);
						REQUIRE(ConfigIni::GetInt(ConfigIni::Key::kBGDisplayMode) == nativeBackground);
					}
	Settings invalid;
	invalid.movieLayout = static_cast<MovieLayout>(-1);
	REQUIRE(Save(invalid));
	REQUIRE(fixture.json()[U"movieLayout"].getString() == U"lane-reference");
	Initialize();
	REQUIRE(Current().movieLayout == MovieLayout::LaneReference);
}

TEST_CASE("BGA opacity sanitizes bounds and legacy zero follows native visibility", "[Skin][Movie][Settings]")
{
	using namespace SkinPreset;
	MovieSettingsFixture fixture;
	for (const auto [input, expected] : { std::pair{ -1000, 0 }, { -1, 0 }, { 0, 0 }, { 37, 40 }, { 94, 90 }, { 95, 100 }, { 100, 100 }, { 101, 100 }, { 1000, 100 } })
	{
		Settings value;
		value.movieOpacityPercent = input;
		value.sanitize();
		REQUIRE(value.movieOpacityPercent == expected);
		REQUIRE(value.previewMovieEnabled);
		ConfigIni::SetInt(ConfigIni::Key::kBGMovie, 1);
		fixture.write(std::string{ R"({"folder":"default","movieOpacityPercent":)" } + std::to_string(input) + "}");
		Initialize();
		REQUIRE(Current().movieOpacityPercent == (expected > 0 ? expected : 100));
		REQUIRE(Current().previewMovieEnabled);
	}
	Settings changed;
	changed.movieOpacityPercent = 50;
	REQUIRE_FALSE(static_cast<bool>(changed == Settings{}));
}

TEST_CASE("Native MOVIE and viewport opacity preserve the last nonzero value", "[Skin][Movie][Settings]")
{
	using namespace SkinPreset;
	for (const int opacity : { 10, 50, 100 })
	{
		Settings value;
		value.previewMovieEnabled = false;
		value.setMovieOpacityPercent(opacity);
		REQUIRE(value.movieOpacityPercent == opacity);
		REQUIRE(value.lastMovieOpacityPercent == opacity);
		value.setMovieEnabled(false);
		value.setMovieEnabled(false);
		REQUIRE(value.movieOpacityPercent == 0);
		REQUIRE(value.lastMovieOpacityPercent == opacity);
		value.setMovieEnabled(true);
		REQUIRE(value.movieOpacityPercent == opacity);
		value.setMovieOpacityPercent(0);
		REQUIRE(value.movieOpacityPercent == 0);
		REQUIRE(value.lastMovieOpacityPercent == opacity);
		value.setMovieOpacityPercent(30);
		REQUIRE(value.lastMovieOpacityPercent == 30);
		REQUIRE_FALSE(value.previewMovieEnabled);
	}
	for (const int invalid : { -100, 0, 9, 101, 1000 })
	{
		Settings value;
		value.movieOpacityPercent = 0;
		value.lastMovieOpacityPercent = invalid;
		value.sanitize();
		REQUIRE(value.lastMovieOpacityPercent == 100);
		value.setMovieEnabled(true);
		REQUIRE(value.movieOpacityPercent == value.lastMovieOpacityPercent);
	}
	Settings rounded;
	rounded.movieOpacityPercent = 0;
	rounded.lastMovieOpacityPercent = 37;
	rounded.sanitize();
	REQUIRE(rounded.lastMovieOpacityPercent == 40);
	rounded.setMovieEnabled(true);
	REQUIRE(rounded.movieOpacityPercent == 40);
}

TEST_CASE("Legacy native visibility reconciles without rewriting JSON or an explicit preview choice", "[Skin][Movie][Persistence]")
{
	using namespace SkinPreset;
	MovieSettingsFixture fixture;
	for (const bool preview : { false, true })
		for (const int nativeMovie : { 0, 1 })
			for (const int opacity : { 0, 50 })
			{
				const std::string bytes = std::string{ R"({"folder":"default","movieOpacityPercent":)" } + std::to_string(opacity)
					+ R"(,"lastMovieOpacityPercent":70,"previewMovieEnabled":)" + (preview ? "true}" : "false}");
				fixture.write(bytes);
				ConfigIni::SetInt(ConfigIni::Key::kBGMovie, nativeMovie);
				Initialize();
				REQUIRE(Current().previewMovieEnabled == preview);
				REQUIRE(Current().movieOpacityPercent == (nativeMovie ? (opacity > 0 ? opacity : 70) : 0));
				REQUIRE(Current().lastMovieOpacityPercent == (opacity > 0 ? opacity : 70));
				REQUIRE(fixture.read() == bytes);
			}
}

TEST_CASE("Native MOVIE commits only INI while viewport SaveWithConfig rolls back JSON on INI failure", "[Skin][Movie][Persistence]")
{
	using namespace SkinPreset;
	MovieSettingsFixture fixture;
	Settings initial;
	initial.setMovieOpacityPercent(50);
	Activate(initial);
	REQUIRE(Save(initial));
	const auto initialBytes = fixture.read();
	REQUIRE(SetMovieEnabled(false));
	REQUIRE(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 0);
	REQUIRE(Current().movieOpacityPercent == 0);
	REQUIRE(Current().lastMovieOpacityPercent == 50);
	REQUIRE(fixture.read() == initialBytes);
	Initialize();
	REQUIRE(Current().movieOpacityPercent == 0);
	REQUIRE(Current().lastMovieOpacityPercent == 50);
	REQUIRE(SetMovieEnabled(true));
	REQUIRE(Current().movieOpacityPercent == 50);
	Initialize();
	REQUIRE(Current().movieOpacityPercent == 50);
	REQUIRE(fixture.read() == initialBytes);
	Settings changed = Current();
	changed.setMovieOpacityPercent(70);
	changed.previewMovieEnabled = false;
	REQUIRE(SaveWithConfig(changed, { { String{ ConfigIni::Key::kBGMovie }, 1 } }));
	REQUIRE(fixture.json()[U"movieOpacityPercent"].get<int32>() == 70);
	REQUIRE(fixture.json()[U"lastMovieOpacityPercent"].get<int32>() == 70);
	REQUIRE(Current().movieOpacityPercent == 50); // Caller activates only after commit.
#ifdef _WIN32
	const auto beforeFailure = fixture.read();
	const Settings beforeSettings = Current();
	struct LockedConfig
	{
		HANDLE handle;
		~LockedConfig() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
	} locked{ CreateFileW(fixture.configPath().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr) };
	REQUIRE(locked.handle != INVALID_HANDLE_VALUE);
	changed.setMovieOpacityPercent(0);
	REQUIRE_FALSE(SaveWithConfig(changed, { { String{ ConfigIni::Key::kBGMovie }, 0 } }));
	REQUIRE(fixture.read() == beforeFailure);
	REQUIRE(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 1);
	REQUIRE(Current() == beforeSettings);
	REQUIRE_FALSE(SetMovieEnabled(false));
	REQUIRE(Current() == beforeSettings);
	REQUIRE(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 1);
	fixture.removePreset();
	REQUIRE_FALSE(SaveWithConfig(changed, { { String{ ConfigIni::Key::kBGMovie }, 0 } }));
	REQUIRE_FALSE(fixture.presetExists());
	REQUIRE(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 1);
	REQUIRE(Current() == beforeSettings);
#endif
}
