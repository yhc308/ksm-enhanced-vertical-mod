#pragma once
#include "Common/CommonDefines.hpp"
#include "Common/FsUtils.hpp"
#include "Common/SkinPreset.hpp"
#include "Diagnostics/SkinPresetFixture.hpp"
#include "I18n/I18n.hpp"
#include "MusicGame/GameMain.hpp"
#include "MusicGame/HispeedUtils.hpp"
#include "Scenes/Title/SkinOverlay.hpp"
#include "Scenes/Title/TitleScene.hpp"
#include "ksmaudio/ksmaudio.hpp"
#ifdef _WIN32
#include <Siv3D/Windows/Windows.hpp>
#endif

// Uses an authored movie KSH and the real viewport option handlers. This is a
// silent rendering/settings integration test, not physical-input or timing QA.
namespace MovieOptionsFixture
{
	inline void Run()
	{
#ifdef _WIN32
		using namespace MusicGame;
		if (!FileSystem::IsFile(FsUtils::GetResourcePath(U"migration230-fixture")))
			throw Error{ U"Movie options require an owned synthetic runtime" };
		const auto module = ::GetModuleHandleW(L"bassasio.dll");
		const auto silent = reinterpret_cast<BOOL(WINAPI*)()>(::GetProcAddress(module, "FakeAsioSilentOnly"));
		const auto render = reinterpret_cast<DWORD(WINAPI*)(DWORD, float*)>(::GetProcAddress(module, "FakeAsioRender"));
		if (!silent || !silent() || !render || !ksmaudio::IsASIOActive())
			throw Error{ U"Movie options refuse physical audio" };
		const SkinPreset::Settings original = SkinPreset::Current();
		const int32 originalMovie = ConfigIni::GetInt(ConfigIni::Key::kBGMovie, 1);
		struct Restore
		{
			SkinPreset::Settings settings;
			int32 movie;
			String language = String{ ConfigIni::GetString(ConfigIni::Key::kLanguage) };
			~Restore()
			{
				SkinPreset::Activate(settings);
				(void)SkinPreset::Save(settings);
				ConfigIni::SetInt(ConfigIni::Key::kBGMovie, movie);
				I18n::LoadLanguage(language);
				GaugePresentation::FixtureStep().reset();
				GaugePresentation::FixtureChartTime().reset();
				SkinFixture::Migration230PreviewChart().reset();
				SkinFixture::Migration230PreviewGlobalOffsetMs().reset();
			}
		} restore{ original, originalMovie };
		TextWriter log{ FsUtils::GetResourcePath(U"movie-options.txt") };
		JSON result;
		int32 checks = 0;
		Array<String> images;
		const auto check = [&](bool ok, const String& label)
		{
			log.writeln((ok ? U"PASS " : U"FAIL ") + label);
			if (!ok) throw Error{ label };
			++checks;
		};
		const auto checkStart = [&](const Optional<double>& actual, bool enabled, const String& label)
		{
			check(enabled ? actual && Abs(*actual - 1.125) < 0.000001 : !actual, label);
		};
		const FilePath chart = FsUtils::GetResourcePath(U"migration230/movie_offset_fullscreen/chart.ksh");
		check(FileSystem::IsFile(chart), U"authored nonzero-offset movie chart exists");
		SkinFixture::Migration230PreviewChart() = chart;
		SkinFixture::Migration230PreviewGlobalOffsetMs() = 125;
		GaugePresentation::FixtureStep() = 1.0 / 60.0;
		ConfigIni::SetInt(ConfigIni::Key::kBGMovie, static_cast<int32>(MovieMode::kOn));
		SkinPreset::Settings initial = original;
		initial.movieLayout = SkinPreset::MovieLayout::LaneReference;
		initial.previewMovieEnabled = true;
		SkinPreset::Activate(initial);
		check(SkinPreset::Save(initial), U"initial fixture preferences saved inside isolated runtime");
		const FilePath output = FsUtils::GetResourcePath(U"movie-options-captures/");
		FileSystem::CreateDirectories(output);
		const Size size = Scene::Size();
		const bool vertical = GameRender::VerticalEnabled();
		RenderTexture target{ size, HasDepth::No };
		std::vector<float> pcm(1470);
		const auto tick = [&](const auto& update)
		{
			check(System::Update(), U"private fixture remains open");
			check(render(735, pcm.data()) == 735 * 8, U"discard-only audio callback advances");
			update();
		};
		const auto advance = [&](const auto& update)
		{
			for (int frame = -6; frame <= 180; ++frame)
			{
				GaugePresentation::FixtureChartTime() = frame / 60.0;
				tick(update);
			}
		};
		const auto settle = [&](const auto& update)
		{
			for (int frame = 0; frame < 24; ++frame)
			{
				tick(update);
				System::Sleep(5);
			}
		};
		const auto capture = [&](const String& name, const auto& draw)
		{
			{
				const ScopedRenderTarget3D target3D{ target.clear(Palette::Black) };
				const ScopedRenderTarget2D target2D{ target };
				draw();
				Graphics3D::Flush();
				Graphics2D::Flush();
			}
			Image image;
			target.readAsImage(image);
			check(image.size() == size && image.save(output + name + U".png"), name + U" captured");
			images.push_back(name + U".png");
		};
		const bool uiOnly = ModDiagnostics::Arguments().contains(U"--movie-options-ui-only");
		const auto finish = [&]
		{
			result[U"status"] = U"PASS";
			result[U"mode"] = uiOnly ? U"localized-ui-only" : U"full-options";
			result[U"checkCount"] = checks;
			result[U"imageNames"] = images;
			result[U"width"] = size.x;
			result[U"height"] = size.y;
			result[U"vertical"] = GameRender::VerticalEnabled();
			result[U"source"] = U"Actual GameMain and SkinOverlay option handlers; authored KSH; synthetic autoplay";
			result[U"audio"] = U"discard-only mock";
			result[U"renderer"] = U"WARP";
			result[U"physicalTimingOrPerformanceClaim"] = false;
			check(result.save(FsUtils::GetResourcePath(U"movie-options.json")), U"movie options report saved");
		};
		{
			GaugePresentation::FixtureChartTime() = -0.1;
			TitleScene backdrop{ TitleMenuItem::kCustom };
			backdrop.update();
			SkinOverlay overlay;
			check(!overlay.dirtyForDiagnostics(), U"new viewport draft is unchanged");
			check(overlay.optionVisibleForDiagnostics(15) == vertical, U"portrait layout option is visible only in portrait");
			check(overlay.optionVisibleForDiagnostics(16), U"preview BGA option is visible in both orientations");
			result[U"portraitVideoOptionVisible"] = overlay.optionVisibleForDiagnostics(15);
			result[U"previewBgaOptionVisible"] = overlay.optionVisibleForDiagnostics(16);
			advance([&] { overlay.update(); });
			settle([&] { overlay.update(); });
			checkStart(overlay.movieStartTimeSecForDiagnostics(), true, U"shown preview decodes at authored offset");
			capture(U"preview-lane-reference", [&] { backdrop.draw(); overlay.draw(); });
			const std::array<std::pair<StringView, StringView>, 5> languages = {{{ U"English", U"en" }, { U"Japanese", U"ja" }, { U"Korean", U"ko" }, { U"Simplified Chinese", U"sc" }, { U"Traditional Chinese", U"tc" }}};
			const std::array<StringView, 5> labels{ U"Preview BGA", U"プレビューBGA", U"프리뷰 BGA", U"预览BGA", U"預覽BGA" };
			size_t languageIndex = 0;
			for (const auto& [language, suffix] : languages)
			{
				I18n::LoadLanguage(language);
				check(I18n::Get(I18n::Mod::PreviewMovieLabel) == labels[languageIndex++], U"localized preview BGA label matches requested terminology");
				result[U"localizedPreviewLabels"][String{ suffix }] = I18n::Get(I18n::Mod::PreviewMovieLabel);
				capture(U"preview-language-" + String{ suffix }, [&] { backdrop.draw(); overlay.draw(); });
			}
			I18n::LoadLanguage(restore.language);
			if (uiOnly)
			{
				overlay.closeForDiagnostics(false);
				finish();
				return;
			}
			const double before = overlay.previewTimeForDiagnostics();
			const double layerEpoch = overlay.layerEpochForDiagnostics();
			result[U"previewLayerEpochSec"] = layerEpoch;
			check(Abs(overlay.moviePreStartOffsetForDiagnostics() + layerEpoch) < 1e-8, U"preview progress marker uses its initial timeline origin");
			check(before > 1.0, U"preview progressed before settings changes");
			overlay.adjustValueForDiagnostics(15, 1);
			check(SkinPreset::Current().movieLayout == (vertical ? SkinPreset::MovieLayout::FillScreen : SkinPreset::MovieLayout::LaneReference), U"layout handler changes portrait preference and ignores hidden landscape field");
			check(overlay.dirtyForDiagnostics() == vertical, U"hidden layout adjustment cannot dirty the landscape draft");
			check(Abs(overlay.previewTimeForDiagnostics() - before) < 1e-8, U"layout change does not reset preview clock");
			check(overlay.layerEpochForDiagnostics() == layerEpoch, U"layout change preserves background layer phase origin");
			check(Abs(overlay.moviePreStartOffsetForDiagnostics() + layerEpoch) < 1e-8, U"layout change preserves progress marker timeline");
			checkStart(overlay.movieStartTimeSecForDiagnostics(), true, U"layout change preserves authored movie offset");
			settle([&] { overlay.update(); });
			capture(vertical ? U"preview-fill-screen" : U"preview-layout-option-hidden", [&] { backdrop.draw(); overlay.draw(); });
			const double beforeHide = overlay.previewTimeForDiagnostics();
			overlay.adjustValueForDiagnostics(16, -1);
			check(!SkinPreset::Current().previewMovieEnabled && overlay.dirtyForDiagnostics(), U"preview Hide participates in draft changes");
			check(Abs(overlay.previewTimeForDiagnostics() - beforeHide) < 1e-8, U"preview Hide does not restart chart clock");
			check(overlay.layerEpochForDiagnostics() == layerEpoch, U"preview Hide preserves background layer phase origin");
			check(Abs(overlay.moviePreStartOffsetForDiagnostics() + layerEpoch) < 1e-8, U"preview Hide preserves progress marker timeline");
			checkStart(overlay.movieStartTimeSecForDiagnostics(), false, U"preview Hide disables actual movie decoder");
			check(ConfigIni::GetInt(ConfigIni::Key::kBGMovie, -1) == static_cast<int32>(MovieMode::kOn), U"preview Hide leaves global MOVIE unchanged");
			settle([&] { overlay.update(); });
			capture(U"preview-hidden", [&] { backdrop.draw(); overlay.draw(); });
			overlay.adjustValueForDiagnostics(16, 1);
			check(Abs(overlay.previewTimeForDiagnostics() - beforeHide) < 1e-8, U"preview Show does not restart chart clock");
			check(overlay.layerEpochForDiagnostics() == layerEpoch, U"preview Show preserves background layer phase origin");
			check(Abs(overlay.moviePreStartOffsetForDiagnostics() + layerEpoch) < 1e-8, U"preview Show preserves progress marker timeline");
			checkStart(overlay.movieStartTimeSecForDiagnostics(), true, U"preview Show restores decoder with authored offset");
			settle([&] { overlay.update(); });
			capture(U"preview-shown-again", [&] { backdrop.draw(); overlay.draw(); });
			overlay.resetPreviewForDiagnostics(0.0);
			check(overlay.layerEpochForDiagnostics() == layerEpoch, U"explicit chart loop reset preserves background layer phase origin");
			check(Abs(overlay.moviePreStartOffsetForDiagnostics() + layerEpoch) < 1e-8, U"explicit chart loop reset preserves progress marker timeline");
			checkStart(overlay.movieStartTimeSecForDiagnostics(), true, U"explicit chart loop reset preserves movie offset");
			overlay.adjustValueForDiagnostics(16, -1);
			overlay.closeForDiagnostics(false);
			check(overlay.finished() && SkinPreset::Current() == initial, U"cancel restores both options");
		}
		SkinPreset::Initialize();
		check(SkinPreset::Current() == initial, U"cancel leaves persisted settings unchanged");
		{
			GaugePresentation::FixtureChartTime() = -0.1;
			SkinOverlay overlay;
			overlay.adjustValueForDiagnostics(15, 1);
			overlay.adjustValueForDiagnostics(16, -1);
			overlay.closeForDiagnostics(true);
			check(overlay.finished(), U"save closes viewport");
		}
		SkinPreset::Initialize();
		check(SkinPreset::Current().movieLayout == (vertical ? SkinPreset::MovieLayout::FillScreen : SkinPreset::MovieLayout::LaneReference) && !SkinPreset::Current().previewMovieEnabled, U"saved layout and preview flag survive reload");
		check(ConfigIni::GetInt(ConfigIni::Key::kBGMovie, -1) == static_cast<int32>(MovieMode::kOn), U"saving preview preference leaves global MOVIE unchanged");
		if (!vertical)
		{
			auto retained = SkinPreset::Current();
			retained.movieLayout = SkinPreset::MovieLayout::FillScreen;
			SkinPreset::Activate(retained);
			check(SkinPreset::Save(retained), U"non-default portrait preference stored before landscape check");
			SkinOverlay overlay;
			overlay.adjustValueForDiagnostics(15, -1);
			check(SkinPreset::Current().movieLayout == SkinPreset::MovieLayout::FillScreen && !overlay.dirtyForDiagnostics(), U"hidden landscape adjustment preserves non-default portrait preference");
			overlay.closeForDiagnostics(true);
			SkinPreset::Initialize();
			check(SkinPreset::Current().movieLayout == SkinPreset::MovieLayout::FillScreen, U"landscape save preserves stored portrait preference");
		}
		{
			GaugePresentation::FixtureChartTime() = -0.1;
			SkinOverlay overlay;
			checkStart(overlay.movieStartTimeSecForDiagnostics(), false, U"reopened hidden preview keeps decoder disabled");
			overlay.closeForDiagnostics(false);
		}
		// Ordinary play must ignore the preview-only flag. Both layout choices
		// are captured at the same authored time; horizontal output stays native.
		for (const auto layout : { SkinPreset::MovieLayout::LaneReference, SkinPreset::MovieLayout::FillScreen })
		{
			auto settings = SkinPreset::Current();
			settings.movieLayout = layout;
			settings.previewMovieEnabled = false;
			SkinPreset::Activate(settings);
			GameCreateInfo info;
			info.chartFilePath = chart;
			info.playOption.diagnosticSession = true;
			info.playOption.isAutoPlay = IsAutoPlayYN::Yes;
			info.playOption.movieEnabled = true;
			info.playOption.showLayer = true;
			info.playOption.globalOffsetMs = 125;
			info.playOption.hispeedSetting = HispeedUtils::FromConfigStringValue(U"450");
			GaugePresentation::FixtureChartTime() = -0.1;
			GameMain game{ info };
			game.start();
			check(!info.playOption.shouldSaveScore(), U"ordinary fixture cannot save player score");
			checkStart(game.movieStartTimeSecForDiagnostics(), true, U"ordinary play ignores preview Hide");
			check(Abs(game.moviePreStartOffsetForDiagnostics() - 4.4) < 1e-8, U"ordinary movie lead-in ignores preview Hide");
			advance([&] { game.update(); });
			settle([&] { game.update(); });
			capture(layout == SkinPreset::MovieLayout::LaneReference ? U"ordinary-lane-reference" : U"ordinary-fill-screen", [&] { game.draw(); });
			game.terminate();
		}
		ConfigIni::SetInt(ConfigIni::Key::kBGMovie, static_cast<int32>(MovieMode::kOff));
		{
			auto settings = SkinPreset::Current();
			settings.previewMovieEnabled = true;
			SkinPreset::Activate(settings);
			GaugePresentation::FixtureChartTime() = -0.1;
			TitleScene backdrop{ TitleMenuItem::kCustom };
			backdrop.update();
			SkinOverlay overlay;
			checkStart(overlay.movieStartTimeSecForDiagnostics(), false, U"global MOVIE OFF overrides preview Show");
			overlay.adjustValueForDiagnostics(16, -1);
			overlay.adjustValueForDiagnostics(16, 1);
			checkStart(overlay.movieStartTimeSecForDiagnostics(), false, U"preview toggle cannot bypass global MOVIE OFF");
			advance([&] { overlay.update(); });
			capture(U"preview-global-off", [&] { backdrop.draw(); overlay.draw(); });
			overlay.closeForDiagnostics(false);
		}
		{
			GameCreateInfo info;
			info.chartFilePath = chart;
			info.playOption.diagnosticSession = true;
			info.playOption.isAutoPlay = IsAutoPlayYN::Yes;
			info.playOption.movieEnabled = ConfigIni::GetInt(ConfigIni::Key::kBGMovie, 1) == static_cast<int32>(MovieMode::kOn);
			info.playOption.globalOffsetMs = 125;
			info.playOption.hispeedSetting = HispeedUtils::FromConfigStringValue(U"450");
			GaugePresentation::FixtureChartTime() = -0.1;
			GameMain game{ info };
			game.start();
			checkStart(game.movieStartTimeSecForDiagnostics(), false, U"ordinary global MOVIE OFF disables decoder");
			check(Abs(game.moviePreStartOffsetForDiagnostics() - 3.4) < 1e-8, U"ordinary MOVIE OFF keeps native lead-in");
			advance([&] { game.update(); });
			capture(U"ordinary-global-off", [&] { game.draw(); });
			game.terminate();
		}
		finish();
#endif
	}
}
