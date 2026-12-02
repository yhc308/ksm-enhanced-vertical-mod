#pragma once
#include "Common/FsUtils.hpp"
#include "Diagnostics/DiagnosticArguments.hpp"
#include "Diagnostics/SkinPresetFixture.hpp"
#include "MusicGame/GameMain.hpp"
#include "MusicGame/HispeedUtils.hpp"
#include "Scenes/Title/SkinOverlay.hpp"
#include "Scenes/Title/TitleScene.hpp"
#include "ksmaudio/ksmaudio.hpp"
#ifdef _WIN32
#include <Siv3D/Windows/Windows.hpp>
#endif

// Authored KSH -> real GameMain/CamSystem -> native renderer. Autoplay only;
// this fixture makes no physical input/audio latency or GPU performance claim.
namespace Migration230RenderFixture
{
	inline void Run()
	{
#ifdef _WIN32
		using namespace MusicGame;
		if (!FileSystem::IsFile(FsUtils::GetResourcePath(U"migration230-fixture")))
			throw Error{ U"Migration230 requires an owned synthetic runtime" };
		const auto module = ::GetModuleHandleW(L"bassasio.dll");
		const auto silent = reinterpret_cast<BOOL(WINAPI*)()>(::GetProcAddress(module, "FakeAsioSilentOnly"));
		const auto render = reinterpret_cast<DWORD(WINAPI*)(DWORD, float*)>(::GetProcAddress(module, "FakeAsioRender"));
		if (!silent || !silent() || !render || !ksmaudio::IsASIOActive())
			throw Error{ U"Migration230 refuses physical audio: discard-only mock required" };
		struct Restore
		{
			SkinPreset::Settings settings = SkinPreset::Current();
			~Restore()
			{
				SkinPreset::Activate(settings);
				GaugePresentation::FixtureStep().reset();
				GaugePresentation::FixtureChartTime().reset();
				SkinFixture::Migration230PreviewChart().reset();
				SkinFixture::Migration230PreviewGlobalOffsetMs().reset();
			}
		} restore;
		auto captureSettings = SkinPreset::Current();
		captureSettings.movieLayout = SkinPreset::MovieLayout::FillScreen;
		captureSettings.previewMovieEnabled = true;
		SkinPreset::Activate(captureSettings); // Preserve the original migration capture baseline.
		GaugePresentation::FixtureStep() = 1.0 / 60.0;
		TextWriter report{ FsUtils::GetResourcePath(U"migration230-render.txt") };
		const auto check = [&](bool ok, const String& label)
		{
			report.writeln((ok ? U"PASS " : U"FAIL ") + label);
			if (!ok) throw Error{ label };
		};
		const JSON manifest = JSON::Load(FsUtils::GetResourcePath(U"migration230-cases.json"));
		check(!manifest.isEmpty(), U"authored manifest loads");
		const Size size = Scene::Size();
		const FilePath output = FsUtils::GetResourcePath(U"migration230-captures/");
		FileSystem::CreateDirectories(output);
		RenderTexture target{ size, HasDepth::No };
		std::vector<float> pcm(1470);
		JSON metadata;
		metadata[U"renderer"] = U"WARP";
		metadata[U"source"] = U"real mod GameMain / authored KSH / synthetic autoplay";
		metadata[U"audioSink"] = U"discard-only mock";
		metadata[U"inputLatencyMeasurement"] = false;
		metadata[U"width"] = size.x;
		metadata[U"height"] = size.y;
		metadata[U"vertical"] = GameRender::VerticalEnabled();
		metadata[U"bgBrightness"] = ConfigIni::GetInt(ConfigIni::Key::kBGBrightness, 100);
		metadata[U"movieLayout"] = U"FillScreen";
		int count = 0;
		for (const auto& item : manifest[U"cases"].arrayView())
		{
			const String name = item[U"name"].getString();
			const FilePath chart = FsUtils::GetResourcePath(item[U"chart"].getString());
			const double capture = item[U"captureSeconds"].get<double>();
			const auto args = ModDiagnostics::Arguments();
			bool selected = true;
			for (size_t i = 0; i + 1 < args.size(); ++i)
				if (args[i] == U"--migration-230-case") selected = args[i + 1] == name;
			if (!selected) continue;
			GameCreateInfo info;
			info.chartFilePath = chart;
			info.playOption.diagnosticSession = true;
			info.playOption.isAutoPlay = IsAutoPlayYN::Yes;
			info.playOption.movieEnabled = true;
			info.playOption.showLayer = true;
			info.playOption.globalOffsetMs = item[U"globalOffsetMs"].get<int32>();
			info.playOption.bgBrightness = Clamp(ConfigIni::GetInt(ConfigIni::Key::kBGBrightness, 100), 0, 100) / 100.0;
			info.playOption.hispeedSetting = HispeedUtils::FromConfigStringValue(U"450");
			GaugePresentation::FixtureChartTime() = -0.1;
			GameMain game{ info };
			check(game.chartData().error == kson::ErrorType::None, name + U" parses without chart error");
			check(!info.playOption.shouldSaveScore(), name + U" cannot persist score");
			game.start();
			const bool movie = item[U"movie"].get<bool>();
			const auto checkMovieStart = [&](const Optional<double>& actual, const String& stage)
			{
				if (!movie) return;
				const double expected = item[U"expectedMovieStartSec"].get<double>();
				check(actual && Abs(*actual - expected) < 0.000001, name + U" movie start survives " + stage);
				metadata[U"cases"][name][U"movieStartTimeSec"][stage] = *actual;
			};
			checkMovieStart(game.movieStartTimeSecForDiagnostics(), U"normalStart");
			for (int frame = -6; frame <= static_cast<int>(capture * 60); ++frame)
			{
				check(System::Update(), U"private fixture remains open");
				GaugePresentation::FixtureChartTime() = frame / 60.0;
				check(render(735, pcm.data()) == 735 * 8, U"silent PCM callback advances");
				game.update();
			}
			const auto& cam = game.previewView().camStatus;
			const std::array<std::pair<String, double>, 5> fields = {{
				{ U"rotationDeg", cam.rotationDeg }, { U"rotationDegHighway", cam.rotationDegHighway },
				{ U"rotationDegJdgline", cam.rotationDegJdgline }, { U"rotationDegLayer", cam.rotationDegLayer },
				{ U"highwayWipe", cam.highwayWipe } }};
			for (const auto& [field, actual] : fields)
			{
				const double expected = item[U"expected"][field].getOr<double>(0.0);
				check(Abs(actual - expected) < 0.00001, U"{} {} authored={} actual={}"_fmt(name, field, expected, actual));
				metadata[U"cases"][name][field] = actual;
			}
			const auto captureFrame = [&](const String& suffix, const auto& draw)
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
				check(image.size() == size && image.save(output + name + suffix + U".png"), name + suffix + U" captures native dimensions");
			};
			// Async movie decoding gets repeated real updates at the SAME authored
			// time. No delay is inserted into production game code.
			for (int settle = 0; settle < 24; ++settle)
			{
				check(System::Update(), U"movie decoder settles on private desktop");
				game.update();
				System::Sleep(5);
			}
			captureFrame(U"-ingame", [&] { game.draw(); });
			metadata[U"cases"][name][U"captureSeconds"] = game.previewTime();
			metadata[U"cases"][name][U"chart"] = item[U"chart"].getString();
			metadata[U"cases"][name][U"chartSha256"] = item[U"sha256"].getString();
			metadata[U"cases"][name][U"judgedCritical"] = game.playResult().comboStats.critical;
			game.terminate();
			SkinFixture::Migration230PreviewChart() = chart;
			SkinFixture::Migration230PreviewGlobalOffsetMs() = info.playOption.globalOffsetMs;
			{
				TitleScene backdrop{ TitleMenuItem::kCustom };
				backdrop.update();
				SkinOverlay overlay;
				checkMovieStart(overlay.movieStartTimeSecForDiagnostics(), U"previewStart");
				if (movie)
				{
					overlay.reloadPreviewForDiagnostics();
					checkMovieStart(overlay.movieStartTimeSecForDiagnostics(), U"previewReload");
					overlay.resetPreviewForDiagnostics(0.0);
					checkMovieStart(overlay.movieStartTimeSecForDiagnostics(), U"previewReset");
				}
				for (int settle = 0; settle < 24; ++settle)
				{
					check(System::Update(), U"real viewport remains open");
					overlay.update();
					System::Sleep(5);
				}
				captureFrame(U"-viewport", [&] { backdrop.draw(); overlay.draw(); });
			}
			SkinFixture::Migration230PreviewChart().reset();
			SkinFixture::Migration230PreviewGlobalOffsetMs().reset();
			++count;
			metadata.save(FsUtils::GetResourcePath(U"migration230-render.json"));
		}
		check(count > 0, U"nonempty authored capture set");
		metadata[U"status"] = U"PASS";
		metadata[U"caseCount"] = count;
		check(metadata.save(FsUtils::GetResourcePath(U"migration230-render.json")), U"capture metadata saved");
		report.writeln(U"TOTAL migration230 authored rendering passed cases={}"_fmt(count));
#endif
	}
}
