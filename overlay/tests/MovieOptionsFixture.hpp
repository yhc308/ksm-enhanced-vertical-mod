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
		initial.setMovieOpacityPercent(100);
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
			const auto drawFrame = [&]
			{
				const ScopedRenderTarget3D target3D{ target.clear(Palette::Black) };
				const ScopedRenderTarget2D target2D{ target };
				draw();
				Graphics3D::Flush();
				Graphics2D::Flush();
			};
			// A newly re-registered language font can create glyphs during draw.
			// Let the engine upload that atlas on a real frame boundary before
			// reading pixels. No chart, decoder or option-timer update occurs.
			drawFrame();
			check(System::Update(), U"font atlas warm-up frame remains open");
			drawFrame();
			Image image;
			target.readAsImage(image);
			check(image.size() == size && image.save(output + name + U".png"), name + U" captured");
			images.push_back(name + U".png");
		};
		const bool uiOnly = ModDiagnostics::Arguments().contains(U"--movie-options-ui-only");
		const bool shippedOnly = ModDiagnostics::Arguments().contains(U"--movie-options-shipped-preview-only");
		const auto finish = [&]
		{
			result[U"status"] = U"PASS";
			result[U"mode"] = shippedOnly ? U"shipped-preview-only" : uiOnly ? U"localized-ui-only" : U"full-options";
			result[U"fontAtlasWarmupBeforeReadback"] = true;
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
		if (!shippedOnly)
		{
			{
				GaugePresentation::FixtureChartTime() = -0.1;
				TitleScene backdrop{ TitleMenuItem::kCustom };
				backdrop.update();
				SkinOverlay overlay;
				overlay.setPreviewBgaTimeForDiagnostics(100.0);
				check(!overlay.dirtyForDiagnostics(), U"new viewport draft is unchanged");
				check(overlay.optionVisibleForDiagnostics(15) == vertical, U"portrait layout option is visible only in portrait");
				check(!overlay.optionVisibleForDiagnostics(16), U"preview checkbox is not a regular settings row");
				check(overlay.optionVisibleForDiagnostics(17), U"BGA opacity is visible in both orientations");
				const RectF checkbox = overlay.previewBgaRectForDiagnostics();
				check(checkbox.w > 0 && checkbox.h > 0, U"preview corner checkbox always has an interactive rectangle");
				result[U"portraitVideoOptionVisible"] = overlay.optionVisibleForDiagnostics(15);
				result[U"previewBgaOptionVisible"] = false;
				result[U"previewBgaCheckboxVisible"] = true;
				result[U"movieOpacityOptionVisible"] = true;
				result[U"previewDefaultEnabled"] = true;
				const RectF previewFrame = overlay.previewFrameRectForDiagnostics();
				result[U"previewFrameRect"] = Array<double>{ previewFrame.x, previewFrame.y, previewFrame.w, previewFrame.h };
				result[U"previewCheckboxRect"] = Array<double>{ checkbox.x, checkbox.y, checkbox.w, checkbox.h };
				check(!checkbox.intersects(previewFrame), U"header checkbox never covers the rendered preview");
				check(checkbox.x >= 0 && checkbox.y >= 0 && checkbox.rightX() <= size.x && checkbox.bottomY() <= size.y, U"header checkbox stays within the scene");
				check(checkbox.bottomY() < previewFrame.y, U"header checkbox is above the preview");
				advance([&] { overlay.update(); });
				settle([&] { overlay.update(); });
				check(overlay.previewBgaCheckedForDiagnostics() && !overlay.previewBgaTemporaryForDiagnostics(), U"preview defaults checked without temporary activation");
				checkStart(overlay.movieStartTimeSecForDiagnostics(), true, U"default checked preview owns the actual movie decoder");
				capture(U"preview-default-on", [&] { backdrop.draw(); overlay.draw(); });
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
				const auto continuity = [&](bool decoder, const String& label)
				{
					check(Abs(overlay.previewTimeForDiagnostics() - before) < 1e-8, label + U": chart clock unchanged");
					check(overlay.layerEpochForDiagnostics() == layerEpoch, label + U": layer epoch unchanged");
					check(Abs(overlay.moviePreStartOffsetForDiagnostics() + layerEpoch) < 1e-8, label + U": progress origin unchanged");
					checkStart(overlay.movieStartTimeSecForDiagnostics(), decoder, label + U": actual decoder and authored offset");
				};
				check(before > 1.0, U"preview progressed before control interaction");
				overlay.togglePreviewBgaForDiagnostics();
				check(!SkinPreset::Current().previewMovieEnabled, U"explicit saved OFF remains available despite new default ON");
				continuity(false, U"explicit preview OFF before temporary cases");
				overlay.adjustValueForDiagnostics(17, -1);
				check(SkinPreset::Current().movieOpacityPercent == 90, U"opacity adjustment is ten percent");
				check(overlay.previewBgaCheckedForDiagnostics() && overlay.previewBgaTemporaryForDiagnostics() && overlay.previewBgaBlinkingForDiagnostics(), U"opacity input temporarily checks and highlights checkbox");
				check(!SkinPreset::Current().previewMovieEnabled, U"temporary activation does not mutate persisted preview flag");
				continuity(true, U"auto activation");
				overlay.setPreviewBgaTimeForDiagnostics(101.5);
				check(!overlay.previewBgaBlinkingForDiagnostics() && overlay.previewBgaTemporaryForDiagnostics(), U"highlight ends independently from temporary preview");
				overlay.setPreviewBgaTimeForDiagnostics(104.999);
				check(overlay.previewBgaCheckedForDiagnostics(), U"temporary preview remains active at 4.999 seconds");
				overlay.setPreviewBgaTimeForDiagnostics(105.0);
				check(!overlay.previewBgaCheckedForDiagnostics() && !overlay.previewBgaTemporaryForDiagnostics(), U"temporary preview expires at exactly five seconds");
				continuity(false, U"auto expiry");
				overlay.setPreviewBgaTimeForDiagnostics(110.0);
				overlay.adjustValueForDiagnostics(17, -1);
				overlay.setPreviewBgaTimeForDiagnostics(114.0);
				overlay.adjustValueForDiagnostics(17, 1);
				overlay.setPreviewBgaTimeForDiagnostics(118.999);
				check(overlay.previewBgaCheckedForDiagnostics(), U"last opacity interaction restarts five-second timer");
				overlay.setPreviewBgaTimeForDiagnostics(119.0);
				check(!overlay.previewBgaCheckedForDiagnostics(), U"restarted timer expires after last input");
				overlay.setPreviewBgaTimeForDiagnostics(120.0);
				overlay.adjustValueForDiagnostics(17, 1);
				check(SkinPreset::Current().movieOpacityPercent == 100, U"opacity reaches upper bound");
				overlay.setPreviewBgaTimeForDiagnostics(124.0);
				overlay.adjustValueForDiagnostics(17, 1);
				check(SkinPreset::Current().movieOpacityPercent == 100, U"opacity clamps at upper bound");
				overlay.setPreviewBgaTimeForDiagnostics(128.999);
				check(overlay.previewBgaCheckedForDiagnostics(), U"clamped endpoint interaction still restarts timer");
				overlay.setPreviewBgaTimeForDiagnostics(129.0);
				check(!overlay.previewBgaCheckedForDiagnostics(), U"endpoint timer expires");
				overlay.setPreviewBgaTimeForDiagnostics(130.0);
				for (int i = 0; i < 5; ++i) overlay.adjustValueForDiagnostics(17, -1);
				check(SkinPreset::Current().movieOpacityPercent == 50, U"opacity fifty percent selected through real adjustment handler");
				settle([&] { overlay.update(); });
				capture(U"preview-opacity50", [&] { backdrop.draw(); overlay.draw(); });
				for (int i = 0; i < 5; ++i) overlay.adjustValueForDiagnostics(17, -1);
				check(SkinPreset::Current().movieOpacityPercent == 0, U"opacity zero selected");
				continuity(false, U"opacity zero disables draft native movie without resetting timing");
				check(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 1, U"opacity zero draft does not mutate native persisted option before save");
				capture(U"preview-opacity0", [&] { backdrop.draw(); overlay.draw(); });
				for (int i = 0; i < 10; ++i) overlay.adjustValueForDiagnostics(17, 1);
				settle([&] { overlay.update(); });
				continuity(true, U"positive opacity restores draft decoder with authored offset");
				capture(U"preview-opacity100", [&] { backdrop.draw(); overlay.draw(); });
				overlay.setPreviewBgaTimeForDiagnostics(135.0);
				check(!overlay.previewBgaCheckedForDiagnostics(), U"opacity preview expires before layout-only activation");
				overlay.setPreviewBgaTimeForDiagnostics(140.0);
				overlay.adjustValueForDiagnostics(15, 1);
				check(SkinPreset::Current().movieLayout == (vertical ? SkinPreset::MovieLayout::FillScreen : SkinPreset::MovieLayout::LaneReference), U"portrait layout handler ignores hidden landscape field");
				check(overlay.previewBgaCheckedForDiagnostics() == vertical, U"only visible portrait layout interaction activates preview");
				check(!SkinPreset::Current().previewMovieEnabled, U"layout temporary activation does not persist preview flag");
				continuity(vertical, U"portrait layout interaction");
				settle([&] { overlay.update(); });
				capture(vertical ? U"preview-fill-screen" : U"preview-layout-option-hidden", [&] { backdrop.draw(); overlay.draw(); });
				overlay.setPreviewBgaTimeForDiagnostics(145.0);
				continuity(false, U"layout temporary expiry");
				capture(U"preview-temporary-expired", [&] { backdrop.draw(); overlay.draw(); });
				overlay.togglePreviewBgaForDiagnostics();
				check(SkinPreset::Current().previewMovieEnabled && overlay.previewBgaCheckedForDiagnostics() && !overlay.previewBgaTemporaryForDiagnostics(), U"manual ON stores permanent preference");
				overlay.adjustValueForDiagnostics(17, -1);
				overlay.setPreviewBgaTimeForDiagnostics(200.0);
				check(overlay.previewBgaCheckedForDiagnostics() && !overlay.previewBgaTemporaryForDiagnostics(), U"manual ON survives later opacity input and timer expiry");
				continuity(true, U"manual ON");
				settle([&] { overlay.update(); });
				capture(U"preview-manual-on", [&] { backdrop.draw(); overlay.draw(); });
				overlay.togglePreviewBgaForDiagnostics();
				continuity(false, U"manual OFF");
				overlay.adjustValueForDiagnostics(17, 1);
				check(overlay.previewBgaTemporaryForDiagnostics(), U"temporary preview can start after manual OFF");
				overlay.togglePreviewBgaForDiagnostics();
				check(!overlay.previewBgaCheckedForDiagnostics() && !overlay.previewBgaTemporaryForDiagnostics() && !SkinPreset::Current().previewMovieEnabled, U"manual OFF cancels active temporary preview immediately");
				overlay.setPreviewBgaTimeForDiagnostics(210.0);
				continuity(false, U"cancelled temporary preview remains off");
				overlay.togglePreviewBgaForDiagnostics();
				overlay.resetPreviewForDiagnostics(0.0);
				check(overlay.layerEpochForDiagnostics() == layerEpoch, U"explicit chart reset preserves background layer phase");
				check(Abs(overlay.moviePreStartOffsetForDiagnostics() + layerEpoch) < 1e-8, U"explicit reset preserves progress origin");
				checkStart(overlay.movieStartTimeSecForDiagnostics(), true, U"explicit reset preserves authored movie offset");
				overlay.closeForDiagnostics(false);
				check(overlay.finished() && SkinPreset::Current() == initial, U"cancel restores opacity layout and permanent preview preference");
			}
			SkinPreset::Initialize();
			check(SkinPreset::Current() == initial, U"cancel leaves persisted settings unchanged");
			{
				GaugePresentation::FixtureChartTime() = -0.1;
				SkinOverlay overlay;
				overlay.setPreviewBgaTimeForDiagnostics(300.0);
				overlay.togglePreviewBgaForDiagnostics();
				overlay.adjustValueForDiagnostics(15, 1);
				overlay.adjustValueForDiagnostics(17, -1);
				check(overlay.previewBgaTemporaryForDiagnostics() && !SkinPreset::Current().previewMovieEnabled, U"save begins during temporary preview only");
				overlay.closeForDiagnostics(true);
				check(overlay.finished(), U"save closes viewport");
			}
			SkinPreset::Initialize();
			check(SkinPreset::Current().movieLayout == (vertical ? SkinPreset::MovieLayout::FillScreen : SkinPreset::MovieLayout::LaneReference) && !SkinPreset::Current().previewMovieEnabled && SkinPreset::Current().movieOpacityPercent == 90, U"save persists options but never temporary activation");
			check(ConfigIni::GetInt(ConfigIni::Key::kBGMovie, -1) == static_cast<int32>(MovieMode::kOn), U"preview preference never changes global MOVIE");
			{
				SkinOverlay overlay;
				check(!overlay.previewBgaCheckedForDiagnostics(), U"reopened saved temporary preview is unchecked");
				checkStart(overlay.movieStartTimeSecForDiagnostics(), false, U"reopened default preview has no decoder");
				overlay.togglePreviewBgaForDiagnostics();
				overlay.closeForDiagnostics(true);
			}
			SkinPreset::Initialize();
			check(SkinPreset::Current().previewMovieEnabled, U"manual ON survives save and reload");
			{
				SkinOverlay overlay;
				overlay.setPreviewBgaTimeForDiagnostics(1000.0);
				check(overlay.previewBgaCheckedForDiagnostics(), U"reopened manual ON does not expire");
				overlay.togglePreviewBgaForDiagnostics();
				overlay.closeForDiagnostics(true);
			}
			SkinPreset::Initialize();
			check(!SkinPreset::Current().previewMovieEnabled, U"manual OFF survives save and reload");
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
				check(SkinPreset::Current().movieLayout == SkinPreset::MovieLayout::FillScreen, U"landscape save preserves portrait preference");
			}
		}
		// Exercise the shipped preview chart without the synthetic chart override.
		{
			auto settings = SkinPreset::Current();
			settings.previewMovieEnabled = true;
			settings.setMovieOpacityPercent(100);
			SkinPreset::Activate(settings);
			SkinFixture::Migration230PreviewChart().reset();
			SkinFixture::Migration230PreviewGlobalOffsetMs().reset();
			GaugePresentation::FixtureChartTime() = -0.1;
			TitleScene backdrop{ TitleMenuItem::kCustom };
			backdrop.update();
			SkinOverlay overlay;
			overlay.setPreviewBgaTimeForDiagnostics(0.0);
			check(overlay.previewBgaCheckedForDiagnostics(), U"shipped piano preview defaults checked");
			check(overlay.movieStartTimeSecForDiagnostics().has_value(), U"shipped piano preview creates actual project-owned BGA decoder");
			advance([&] { overlay.update(); });
			settle([&] { overlay.update(); });
			capture(U"preview-shipped-piano-bga", [&] { backdrop.draw(); overlay.draw(); });
			result[U"shippedPreviewChartTested"] = true;
			overlay.closeForDiagnostics(false);
			SkinFixture::Migration230PreviewChart() = chart;
			SkinFixture::Migration230PreviewGlobalOffsetMs() = 125;
		}
		if (shippedOnly)
		{
			finish();
			return;
		}
		// Ordinary play must ignore the preview-only flag. Both layout choices
		// are captured at the same authored time; horizontal output stays native.
		for (const auto layout : { SkinPreset::MovieLayout::LaneReference, SkinPreset::MovieLayout::FillScreen })
		{
			auto settings = SkinPreset::Current();
			settings.movieLayout = layout;
			settings.previewMovieEnabled = false;
			settings.movieOpacityPercent = 100;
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
			if (layout == SkinPreset::MovieLayout::FillScreen)
			{
				// The same decoded frame, chart state and HUD draw are used for all
				// three alpha captures. No update or decoder reload occurs here.
				for (const int32 opacity : { 0, 50, 100 })
				{
					settings.movieOpacityPercent = opacity;
					SkinPreset::Activate(settings);
					capture(U"ordinary-opacity" + Format(opacity), [&] { game.draw(); });
					checkStart(game.movieStartTimeSecForDiagnostics(), true, U"ordinary opacity never changes decoder ownership");
				}
			}
			game.terminate();
		}
		// Native option changes use the same checked helper as the real BT option.
		{
			auto settings = SkinPreset::Current();
			settings.setMovieOpacityPercent(50);
			settings.previewMovieEnabled = true;
			SkinPreset::Activate(settings);
			check(SkinPreset::Save(settings), U"native synchronization fixture saved");
			check(SkinPreset::SetMovieEnabled(false), U"native option OFF commits through production helper");
			check(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 0 && SkinPreset::Current().movieOpacityPercent == 0 && SkinPreset::Current().lastMovieOpacityPercent == 50, U"native OFF remembers last positive opacity");
			check(SkinPreset::SetMovieEnabled(true), U"native ON commits after direct OFF at fifty percent");
			check(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 1 && SkinPreset::Current().movieOpacityPercent == 50, U"direct native OFF to ON restores fifty percent");
			check(SkinPreset::SetMovieEnabled(false), U"native OFF restored before draft synchronization checks");
			GaugePresentation::FixtureChartTime() = -0.1;
			TitleScene backdrop{ TitleMenuItem::kCustom };
			backdrop.update();
			{
				SkinOverlay overlay;
				advance([&] { overlay.update(); });
				checkStart(overlay.movieStartTimeSecForDiagnostics(), false, U"native OFF opens with decoder disabled despite preview checkbox ON");
				capture(U"preview-global-off", [&] { backdrop.draw(); overlay.draw(); });
				const double time = overlay.previewTimeForDiagnostics(), epoch = overlay.layerEpochForDiagnostics();
				overlay.adjustValueForDiagnostics(17, 1);
				check(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 0 && SkinPreset::Current().movieOpacityPercent == 10, U"positive viewport draft enables preview without committing native option");
				checkStart(overlay.movieStartTimeSecForDiagnostics(), true, U"positive draft can enable decoder created under native OFF");
				check(overlay.previewTimeForDiagnostics() == time && overlay.layerEpochForDiagnostics() == epoch && Abs(overlay.moviePreStartOffsetForDiagnostics() + epoch) < 1e-8, U"native OFF to draft ON preserves clock layer and progress origin");
				settle([&] { overlay.update(); });
				capture(U"preview-native-off-draft-on", [&] { backdrop.draw(); overlay.draw(); });
				overlay.closeForDiagnostics(false);
				check(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 0 && SkinPreset::Current().movieOpacityPercent == 0 && SkinPreset::Current().lastMovieOpacityPercent == 50, U"cancel restores native OFF and remembered opacity");
			}
			{
				SkinOverlay overlay;
				for (int i = 0; i < 5; ++i) overlay.adjustValueForDiagnostics(17, 1);
				overlay.closeForDiagnostics(true);
				check(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 1 && SkinPreset::Current().movieOpacityPercent == 50, U"confirmed positive viewport opacity commits native ON");
			}
			SkinPreset::Initialize();
			check(SkinPreset::Current().movieOpacityPercent == 50 && SkinPreset::Current().lastMovieOpacityPercent == 50, U"saved positive opacity survives native reconciliation");
			{
				SkinOverlay overlay;
				advance([&] { overlay.update(); });
				settle([&] { overlay.update(); });
				checkStart(overlay.movieStartTimeSecForDiagnostics(), true, U"reopened native ON decodes at authored offset");
				capture(U"preview-native-on-saved", [&] { backdrop.draw(); overlay.draw(); });
				for (int i = 0; i < 5; ++i) overlay.adjustValueForDiagnostics(17, -1);
				checkStart(overlay.movieStartTimeSecForDiagnostics(), false, U"zero draft disables actual decoder");
				overlay.closeForDiagnostics(true);
				check(ConfigIni::GetInt(ConfigIni::Key::kBGMovie) == 0 && SkinPreset::Current().movieOpacityPercent == 0 && SkinPreset::Current().lastMovieOpacityPercent == 10, U"five decrement inputs remember last positive ten percent before zero");
			}
			check(SkinPreset::SetMovieEnabled(true), U"native ON restores remembered opacity through production helper");
			check(SkinPreset::Current().movieOpacityPercent == 10, U"native ON restores last positive ten percent after decrement sequence");
			check(SkinPreset::SetMovieEnabled(false), U"native OFF restored before ordinary OFF capture");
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
