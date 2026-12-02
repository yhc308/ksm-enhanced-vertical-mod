#include <catch2/catch.hpp>
#include "MusicGame/Graphics/Highway/HighwayRenderTexture.hpp"
#include "MusicGame/Graphics/Highway/KeyBeamGraphics.hpp"
#include "MusicGame/Graphics/ViewportGeometry.hpp"
#include "Common/SkinPreset.hpp"
#include "Common/FsUtils.hpp"
#include <filesystem>
#include <limits>

using namespace MusicGame::Graphics;

TEST_CASE("Native wipe partitions the texture without changing the sign convention", "[Migration230][Highway][Wipe]")
{
	const auto zero = CalcHighwayWipeRegion(0);
	REQUIRE(zero.baseY == 0);
	REQUIRE(zero.baseHeight == 1024);
	REQUIRE(zero.wipeHeight == 0);
	const auto front = CalcHighwayWipeRegion(50);
	REQUIRE(front.baseY == 0);
	REQUIRE(front.baseHeight == 512);
	REQUIRE(front.wipeY == 512);
	REQUIRE(front.wipeHeight == 512);
	const auto back = CalcHighwayWipeRegion(-50);
	REQUIRE(back.baseY == 512);
	REQUIRE(back.baseHeight == 512);
	REQUIRE(back.wipeY == 0);
	REQUIRE(back.wipeHeight == 512);
	for (double value : { -200.0, -100.0, 100.0, 200.0 })
	{
		const auto full = CalcHighwayWipeRegion(value);
		REQUIRE(full.baseHeight == 0);
		REQUIRE(full.wipeY == 0);
		REQUIRE(full.wipeHeight == 1024);
	}
}

TEST_CASE("Wipe clipping uses the scaled beam span and preserves its animated foot", "[Migration230][Highway][KeyBeam]")
{
	// A real 300-pixel beam ending at1024 crosses a wipe boundary at900.
	// These independently specified intersections catch applying the old Y
	// transformer after clipping, which incorrectly shifts that boundary.
	const HighwayWipeRegion wipe{ 0, 900, 900, 124 };
	const std::array<double, 4> scales{ .25, .5, .75, 1.0 };
	const std::array<double, 4> tops{ 949, 874, 799, 724 };
	const std::array<double, 4> clippedTops{ 949, 900, 900, 900 };
	const std::array<double, 4> clippedHeights{ 75, 124, 124, 124 };
	for (size_t i = 0; i < scales.size(); ++i)
	{
		const auto span = ScaleKeyBeamSpan(724, 300, scales[i]);
		REQUIRE(span.y == tops[i]);
		REQUIRE(span.y + span.height == 1024);
		const auto slice = CalcHighwayWipeSlice(span.y, span.height, wipe);
		REQUIRE(slice.has_value());
		REQUIRE(slice->y == clippedTops[i]);
		REQUIRE(slice->height == clippedHeights[i]);
		REQUIRE(slice->sourceTopRate >= 0);
		REQUIRE(slice->sourceBottomRate == Approx(1));
	}
	// FX's pre-existing animation moves its foot while width grows; keep it.
	for (double originalTop : { 724.0, 799.0, 874.0 })
		for (double scale : scales)
		{
			const auto span = ScaleKeyBeamSpan(originalTop, 300, scale);
			REQUIRE(span.y + span.height == Approx(originalTop + 300));
		}
}

TEST_CASE("Wipe clipping keeps exact edges and scaled chip texture coordinates", "[Migration230][Highway][Wipe]")
{
	const HighwayWipeRegion wipe{ 0, 512, 512, 512 };
	REQUIRE_FALSE(CalcHighwayWipeSlice(500, 12, wipe).has_value());
	REQUIRE_FALSE(CalcHighwayWipeSlice(1024, 20, wipe).has_value());
	REQUIRE_FALSE(CalcHighwayWipeSlice(512, 0, wipe).has_value());
	REQUIRE_FALSE(CalcHighwayWipeSlice(512, -20, wipe).has_value());
	REQUIRE_FALSE(CalcHighwayWipeSlice(std::numeric_limits<double>::infinity(), 20, wipe).has_value());
	const auto partial = CalcHighwayWipeSlice(500, 24, wipe);
	REQUIRE(partial.has_value());
	REQUIRE(partial->y == 512);
	REQUIRE(partial->height == 12);
	REQUIRE(partial->sourceTopRate == Approx(.5));
	REQUIRE(partial->sourceBottomRate == Approx(1));
	const auto bothEdges = CalcHighwayWipeSlice(400, 800, wipe);
	REQUIRE(bothEdges.has_value());
	REQUIRE(bothEdges->y == 512);
	REQUIRE(bothEdges->height == 512);
	REQUIRE(bothEdges->sourceTopRate == Approx(.14));
	REQUIRE(bothEdges->sourceBottomRate == Approx(.78));
	// Displayed chip thickness changes neither its reference point nor where
	// the final pixels are intersected with the native wipe interval.
	const auto saved = SkinPreset::Current();
	struct Restore
	{
		SkinPreset::Settings value;
		~Restore() { SkinPreset::Activate(value); }
	} restore{ saved };
	for (bool portrait : { false, true })
	{
		const GameRender::Scope render{ { portrait ? Size{ 720, 1280 } : Size{ 1280, 720 }, portrait } };
		for (int percent : { 50, 100, 200 })
		{
			auto settings = saved;
			settings.noteHeightPercent = percent;
			SkinPreset::Activate(settings);
			const double top = ViewportGeometry::NoteTop(505, 14);
			const double height = 14 * ViewportGeometry::NoteScale();
			REQUIRE(top + height * .8 == Approx(516.2));
			const auto clip = CalcHighwayWipeSlice(top, height, wipe);
			REQUIRE(clip.has_value());
			REQUIRE(clip->y == Approx(512));
			REQUIRE(clip->y + clip->height == Approx(top + height));
		}
	}
}

TEST_CASE("Functional skin masks validate dimensions and never use Yellow as stencil data", "[Migration230][Skin][Wipe]")
{
	const auto root = std::filesystem::path{ FsUtils::ResourceDirectoryPath().toWstr() };
	const String name = U"migration230_mask_" + Format(Time::GetMicrosec());
	const auto imageDir = root / L"imgs" / name.toWstr();
	const auto skinRoot = root / L"skins" / name.toWstr();
	const auto skinDir = skinRoot / name.toWstr();
	REQUIRE_FALSE(std::filesystem::exists(imageDir));
	REQUIRE_FALSE(std::filesystem::exists(skinRoot));
	std::filesystem::create_directories(imageDir);
	std::filesystem::create_directories(skinDir);
	const auto base = imageDir / L"mask.png";
	const auto custom = skinDir / L"mask.png";
	const auto asPath = [](const std::filesystem::path& path) { return Unicode::FromWstring(path.wstring()); };
	struct Cleanup
	{
		SkinPreset::Settings previous;
		std::array<std::filesystem::path, 5> entries;
		~Cleanup()
		{
			SkinPreset::Activate(previous);
			std::error_code error;
			for (const auto& path : entries) std::filesystem::remove(path, error);
		}
	} cleanup{ SkinPreset::Current(), { base, custom, skinDir, skinRoot, imageDir } };
	const Image valid{ Size{ 40, 300 }, Palette::White };
	const Image undersized{ Size{ 39, 300 }, Palette::White };
	REQUIRE(valid.save(asPath(base)));
	const FilePath logical = name + U"/mask.png";
	for (auto mode : { SkinPreset::MissingMode::Default, SkinPreset::MissingMode::Error })
	{
		auto settings = cleanup.previous;
		settings.folder = name;
		settings.missing = mode;
		SkinPreset::Activate(settings);
		std::filesystem::remove(custom);
		SkinPreset::RegisterTextures();
		REQUIRE(FileSystem::FullPath(SkinPreset::ResolveMask(logical, { 40, 300 })) == FileSystem::FullPath(asPath(base)));
		REQUIRE(valid.save(asPath(custom)));
		// Creating a new file does not cause per-frame filesystem rescans.
		REQUIRE(FileSystem::FullPath(SkinPreset::ResolveMask(logical, { 40, 300 })) == FileSystem::FullPath(asPath(base)));
		SkinPreset::RegisterTextures();
		REQUIRE(FileSystem::FullPath(SkinPreset::ResolveMask(logical, { 40, 300 })) == FileSystem::FullPath(asPath(custom)));
		REQUIRE(undersized.save(asPath(custom)));
		SkinPreset::RegisterTextures();
		REQUIRE(FileSystem::FullPath(SkinPreset::ResolveMask(logical, { 40, 300 })) == FileSystem::FullPath(asPath(base)));
		{
			TextWriter broken{ asPath(custom) };
			broken.write(U"Not an image");
		}
		SkinPreset::RegisterTextures();
		REQUIRE(FileSystem::FullPath(SkinPreset::ResolveMask(logical, { 40, 300 })) == FileSystem::FullPath(asPath(base)));
	}
	std::filesystem::remove(base);
	SkinPreset::RegisterTextures();
	REQUIRE(SkinPreset::ResolveMask(logical, { 40, 300 }).isEmpty());
}
