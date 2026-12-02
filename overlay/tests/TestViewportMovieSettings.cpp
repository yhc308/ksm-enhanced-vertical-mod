#include <catch2/catch.hpp>
#include <filesystem>
#include <fstream>
#include <optional>
#include <utility>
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
		bool m_createdImages = false;

	public:
		MovieSettingsFixture()
		{
			// The unit executable owns this fixture directory. Preserve an existing
			// preset byte-for-byte and refuse to overwrite an unfinished save.
			REQUIRE_FALSE(std::filesystem::exists(m_path.wstring() + L".tmp"));
			if (std::filesystem::exists(m_path)) m_previousBytes = read();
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
	REQUIRE_FALSE(defaults.previewMovieEnabled);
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
	changed.previewMovieEnabled = true;
	REQUIRE_FALSE(static_cast<bool>(changed == defaults));
}

TEST_CASE("Legacy and malformed video fields load safely without changing the saved preset or native movie switch", "[Skin][Movie][Persistence]")
{
	using namespace SkinPreset;
	MovieSettingsFixture fixture;
	const std::string legacy = R"({"folder":"default","background1Brightness":37,"keyBeamMode":0})";
	for (const auto& bytes : { legacy,
		std::string{ R"({"folder":"default","movieLayout":123,"previewMovieEnabled":"hide","movieOpacityPercent":"dark"})" },
		std::string{ R"({"folder":"default","movieLayout":"unknown","previewMovieEnabled":null,"movieOpacityPercent":null})" } })
	{
		fixture.write(bytes);
		for (const int nativeMovie : { 0, 1 })
		{
			ConfigIni::SetInt(ConfigIni::Key::kBGMovie, nativeMovie);
			Initialize();
			REQUIRE(Current().movieLayout == MovieLayout::LaneReference);
			REQUIRE_FALSE(Current().previewMovieEnabled);
			REQUIRE(Current().movieOpacityPercent == 100);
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

TEST_CASE("Video preset save and reload preserve both choices independently of native background options", "[Skin][Movie][Persistence]")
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
					REQUIRE(static_cast<bool>(Current() == value));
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

TEST_CASE("BGA opacity sanitizes bounds without enabling preview or changing legacy values", "[Skin][Movie][Settings]")
{
	using namespace SkinPreset;
	MovieSettingsFixture fixture;
	for (const auto [input, expected] : { std::pair{ -1000, 0 }, { -1, 0 }, { 0, 0 }, { 37, 40 }, { 94, 90 }, { 95, 100 }, { 100, 100 }, { 101, 100 }, { 1000, 100 } })
	{
		Settings value;
		value.movieOpacityPercent = input;
		value.sanitize();
		REQUIRE(value.movieOpacityPercent == expected);
		REQUIRE_FALSE(value.previewMovieEnabled);
		fixture.write(std::string{ R"({"folder":"default","movieOpacityPercent":)" } + std::to_string(input) + "}");
		Initialize();
		REQUIRE(Current().movieOpacityPercent == expected);
		REQUIRE_FALSE(Current().previewMovieEnabled);
	}
	Settings changed;
	changed.movieOpacityPercent = 50;
	REQUIRE_FALSE(static_cast<bool>(changed == Settings{}));
}
