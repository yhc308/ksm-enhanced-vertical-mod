#pragma once
#include <Siv3D.hpp>
#include "MusicGame/Judgment/JudgmentDefines.hpp"

namespace SkinPreset
{
	enum class MissingMode
	{
		Default,
		Error
	};
	enum class IndicatorPortrait
	{
		Off,
		Bottom,
		Both
	};
	// Vertical movie presentation only; native movie visibility remains separate.
	enum class MovieLayout
	{
		LaneReference = 0,
		FillScreen = 1
	};
	enum class KeyBeamMode
	{
		Off,
		Normal,
		AllCrit,
		AllPerfect,
		OnlyCrit,
		OnlyPerfect
	};
	// Presentation policy only: never changes the recorded judgment or score.
	inline Optional<MusicGame::Judgment::KeyBeamType> DisplayBeam(MusicGame::Judgment::KeyBeamType source, KeyBeamMode mode)
	{
		using B = MusicGame::Judgment::KeyBeamType;
		const bool successful = source == B::kNear || source == B::kNearFast || source == B::kNearSlow || source == B::kCritical || source == B::kPerfectCritical;
		switch (mode)
		{
		case KeyBeamMode::Off:
			return none;
		case KeyBeamMode::AllCrit:
			return successful ? B::kCritical : source;
		case KeyBeamMode::AllPerfect:
			return successful ? B::kPerfectCritical : source;
		case KeyBeamMode::OnlyCrit:
			return source == B::kCritical || source == B::kPerfectCritical ? Optional<B>{ B::kCritical } : none;
		case KeyBeamMode::OnlyPerfect:
			return source == B::kPerfectCritical ? Optional<B>{ B::kPerfectCritical } : none;
		default:
			return source;
		}
	}
	struct Settings
	{
		String folder = U"default";
		MissingMode missing = MissingMode::Default;
		int32 background1Brightness = 100;
		int32 background2Opacity = 100;
		double laserWidthPercent = 100.0;
		int32 noteHeightPercent = 100;
		int32 slamThicknessPercent = 100;
		int32 keyBeamLengthPercent = 100;
		int32 keyBeamOpacityPercent = 100;
		IndicatorPortrait indicatorPortrait = IndicatorPortrait::Bottom;
		bool indicatorLandscape = true;
		KeyBeamMode keyBeamMode = KeyBeamMode::Normal;
		MovieLayout movieLayout = MovieLayout::LaneReference;
		int32 movieOpacityPercent = 100;
		int32 lastMovieOpacityPercent = 100;
		// Local to the viewport preview; never changes config.ini backgroundmovie.
		bool previewMovieEnabled = true;
		void setMovieOpacityPercent(int32 percent);
		void setMovieEnabled(bool enabled);
		void sanitize();
		bool operator==(const Settings&) const = default;
	};
	struct Entry
	{
		String folder, author, description;
	};
	void Initialize();
	Array<Entry> Discover();
	const Settings& Current();
	void Activate(const Settings& settings);
	bool Save(const Settings& settings);
	// Commit native MOVIE and its effective opacity only after the INI save succeeds.
	bool SetMovieEnabled(bool enabled);
	// Rolls the JSON back if the checked INI save fails. Native MOVIE is the
	// authority at startup; this is not a power-loss-atomic two-file transaction.
	bool SaveWithConfig(const Settings& settings, const Array<std::pair<String, int32>>& values, bool persistConfig = true);
	FilePath Resolve(FilePathView logicalPath);
	// Blend-control masks cannot use a solid Yellow diagnostic image. Prefer a
	// valid selected mask, otherwise the original; absent/invalid originals give
	// an empty path, preserving the upstream optional-mask behavior.
	FilePath ResolveMask(FilePathView logicalPath, Size minimumSize);
	Texture LoadTexture(FilePathView logicalPath, TextureDesc desc = TextureDesc::Unmipped);
	void RegisterTextures();
	inline constexpr double kVerticalLaserPercent = 100.0 * 8.0 / 11.0;
	double StepLaserPercent(double value, int32 direction);
}
