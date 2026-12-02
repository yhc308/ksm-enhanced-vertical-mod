#include "Diagnostics/DiagnosticArguments.hpp"
#include "SkinOverlay.hpp"
#include "RuntimeConfig.hpp"
#include "Input/InputUtils.hpp"
#include "Vertical/MenuContentLayout.hpp"
#include "Diagnostics/SkinPresetFixture.hpp"
#include "UI/ModMenuStyle.hpp"
#include "MusicGame/HispeedUtils.hpp"
#include "MusicGame/Graphics/HUD/TimingOverlay.hpp"
#include "Vertical/DiagnosticInputReplay.hpp"
#include <span>
#include <cmath>

namespace
{
	bool Portrait()
	{
		return Scene::Height() > Scene::Width();
	}
	double PortraitScale()
	{
		return Scene::Width() / 720.0;
	}
	double Unit()
	{
		return Min(Scene::Height() / 720.0, Scene::Width() / 960.0);
	}
	double ContentOffset()
	{
		return Portrait() ? Vertical::MenuContent::Rect().y - 10 * PortraitScale() : 0;
	}
	RectF PresetPanel()
	{
		const double u = Unit(), left = Scene::Width() * 2.0 / 3.0;
		return Portrait() ? RectF{ left + 12 * u, 93 * PortraitScale() + ContentOffset(), Scene::Width() - left - 24 * u, 850 * PortraitScale() } : RectF{ left + 12 * u, 104 * u, Scene::Width() - left - 24 * u, Scene::Height() - 204 * u };
	}
	RectF PresetList()
	{
		const auto panel = PresetPanel();
		return Portrait() ? RectF{ panel.x, 129 * PortraitScale() + ContentOffset(), panel.w, 806 * PortraitScale() } : RectF{ panel.x, 154 * Unit(), panel.w, Scene::Height() - 254 * Unit() };
	}
	double ListCenterY()
	{
		return Portrait() ? 500 * PortraitScale() + ContentOffset() : Scene::Height() / 2.0;
	}
	RectF PresetRow(double offset = 0)
	{
		const double u = Unit(), left = Scene::Width() * 2.0 / 3.0;
		return { left + 20 * u, ListCenterY() + offset * 52 * u - 24 * u, Scene::Width() - left - 44 * u, 48 * u };
	}
	RectF PaletteRect()
	{
		const double u = Unit();
		return { Scene::Width() - 76 * u, 20 * u, 56 * u, 56 * u };
	}
	RectF CloseRect()
	{
		return ModMenuStyle::CloseRect();
	}
	RectF SettingRect(int32 field)
	{
		if (field == 16 || (field == 15 && !Portrait()))
			return RectF{ 0, 0, 0, 0 };
		const double u = Unit(), width = (Scene::Width() * 2.0 / 3.0 - 64 * u) / 2;
		int row = 0, col = 0;
		switch (field)
		{
		case 7:
		case 9:
			row = 1;
			break;
		case 2:
			row = 2;
			break;
		case 3:
			row = 3;
			break;
		case 6:
			row = Portrait() ? 6 : 5;
			break;
		case 15:
			row = 5;
			break;
		case 17:
			row = 4;
			break;
		case 4:
			col = 1;
			break;
		case 11:
			row = 1;
			col = 1;
			break;
		case 5:
			row = 2;
			col = 1;
			break;
		case 8:
			row = 3;
			col = 1;
			break;
		case 12:
			row = 4;
			col = 1;
			break;
		case 13:
			row = 5;
			col = 1;
			break;
		}
		return { 24 * u + col * (width + 16 * u), (Portrait() ? 84 * PortraitScale() : 76 * u) + row * (Portrait() ? 28 : 22) * u + ContentOffset(), width, (Portrait() ? 26 : 20) * u };
	}
	double PreviewTop()
	{
		const double original = Portrait() ? 174 * PortraitScale() + ContentOffset() + 56 * Unit() : 216 * Unit();
		return Max(original, SettingRect(6).bottomY() + 10 * Unit());
	}
	RectF PreviewRect(Size size)
	{
		const double u = Unit(), leftWidth = Scene::Width() * 2.0 / 3.0;
		const double contentBottom = Portrait() ? Vertical::MenuContent::Rect().bottomY() : Scene::Height();
		const double availableHeight = Max(1.0, contentBottom - PreviewTop() - 132 * u);
		const double scale = 0.95 * Min((leftWidth - 48 * u) / size.x, availableHeight / size.y);
		const Vec2 previewSize = Vec2{ size } * scale;
		return { Vec2{ (leftWidth - previewSize.x) / 2.0, PreviewTop() }, previewSize };
	}
	RectF PreviewBgaControlRect()
	{
		const double u = Unit();
		const auto panel = PresetPanel();
		return { panel.x + 12 * u, SettingRect(1).y - 36 * u, Min(170 * u, panel.w - 24 * u), 28 * u };
	}
	RectF PolicyRect()
	{
		return SettingRect(1);
	}
	RectF DepthPlusRect()
	{
		const auto r = SettingRect(7);
		return { r.br().x - 85 * Unit(), r.y, 25 * Unit(), r.h };
	}
	RectF OptionsRect()
	{
		const auto a = SettingRect(1), b = SettingRect(13), c = SettingRect(6);
		return { a.x - 4 * Unit(), a.y - 3 * Unit(), b.br().x - a.x + 8 * Unit(), Max(b.bottomY(), c.bottomY()) - a.y + 6 * Unit() };
	}
	constexpr std::array<int32, 8> NumericFields{ 2, 3, 17, 4, 11, 5, 12, 13 };
	std::span<const int32> ChoiceFields()
	{
		static constexpr std::array<int32, 5> portrait{ 1, 6, 7, 8, 15 };
		static constexpr std::array<int32, 4> landscape{ 1, 6, 7, 8 };
		return Portrait() ? std::span<const int32>{ portrait } : std::span<const int32>{ landscape };
	}
	std::span<const int32> OptionOrder()
	{
		static constexpr std::array<int32, 14> portrait{ 1, 7, 9, 2, 3, 17, 15, 6, 4, 11, 5, 8, 12, 13 };
		static constexpr std::array<int32, 13> landscape{ 1, 7, 9, 2, 3, 17, 6, 4, 11, 5, 8, 12, 13 };
		return Portrait() ? std::span<const int32>{ portrait } : std::span<const int32>{ landscape };
	}
	std::span<const int32> FocusOrder()
	{
		static constexpr std::array<int32, 18> portrait{ 0, 1, 7, 9, 2, 3, 17, 15, 6, 4, 11, 5, 8, 12, 13, 16, 14, 10 };
		static constexpr std::array<int32, 17> landscape{ 0, 1, 7, 9, 2, 3, 17, 6, 4, 11, 5, 8, 12, 13, 16, 14, 10 };
		return Portrait() ? std::span<const int32>{ portrait } : std::span<const int32>{ landscape };
	}
	bool IsOptionField(int32 field)
	{
		const auto order = OptionOrder();
		return std::find(order.begin(), order.end(), field) != order.end();
	}
	int32 StepFocus(int32 focus, int32 delta)
	{
		const auto order = FocusOrder();
		const int32 count = static_cast<int32>(order.size());
		for (int32 i = 0; i < count; ++i)
			if (order[i] == focus)
				return order[((i + delta) % count + count) % count];
		return 0;
	}
	int32 StepOptionFocus(int32 focus, int32 delta)
	{
		const auto order = OptionOrder();
		const int32 count = static_cast<int32>(order.size());
		for (int32 i = 0; i < count; ++i)
			if (order[i] == focus)
				return order[Clamp(i + delta, 0, count - 1)];
		return 1;
	}
	int32 TabFocus(int32 focus, bool reverse)
	{
		const int32 group = focus == 0 ? 0 : focus == 16 ? 2
										 : focus == 14	 ? 3
										 : focus == 10	 ? 4
														 : 1;
		const std::array<int32, 5> groups{ 0, 1, 16, 14, 10 };
		return groups[(group + (reverse ? 4 : 1)) % 5];
	}
	RectF SkinHelpRect()
	{
		const double u = Unit(), height = ModMenuStyle::TitleHeight();
		double units = 0;
		for (char32 c : U"VIEWPORT CUSTOM"_sv)
		{
			const auto [l, r] = ModMenuStyle::Trim(c);
			units += 64 - l - r + 4;
		}
		const auto position = ModMenuStyle::TitlePosition();
		const double x = position.x + Min(Scene::Width() * .48, units * height / 48) + 12 * u;
		return { x, position.y - 3 * u, Min(180 * u, Scene::Width() - x - 24 * u), height + 8 * u };
	}
	void AdjustSymbol(const RectF& rect, bool plus)
	{
		const auto center = rect.center();
		const double half = rect.h * .20, stroke = Max(1.0, 1.5 * Unit());
		Line{ center - Vec2{ half, 0 }, center + Vec2{ half, 0 } }.draw(stroke, Palette::White);
		if (plus)
			Line{ center - Vec2{ 0, half }, center + Vec2{ 0, half } }.draw(stroke, Palette::White);
	}
	RectF AdjustRect(int32 field, bool plus)
	{
		const auto r = SettingRect(field);
		const double u = Unit();
		return { r.br().x - (plus ? 25 : 55) * u, r.y, 25 * u, r.h };
	}
	String SettingText(int32 field, const SkinPreset::Settings& settings)
	{
		if (field == 2)
			return I18n::Get(I18n::Mod::Background1Brightness, settings.background1Brightness);
		if (field == 3)
			return I18n::Get(I18n::Mod::Background2Brightness, settings.background2Opacity);
		if (field == 4)
		{
			const double value = settings.laserWidthPercent;
			if (Abs(value - 100.0) < 0.0001)
				return I18n::Get(I18n::Mod::LaserWidth, 100, U" (Default)");
			if (Abs(value - SkinPreset::kVerticalLaserPercent) < 0.0001)
				return I18n::Get(I18n::Mod::LaserWidth, 72.73, U" (Vertical)");
			return I18n::Get(I18n::Mod::LaserWidth, static_cast<int32>(Round(value)), U"");
		}
		if (field == 11)
			return I18n::Get(I18n::Mod::SlamThickness, settings.slamThicknessPercent);
		if (field == 12)
			return I18n::Get(I18n::Mod::KeyBeamLength, settings.keyBeamLengthPercent);
		if (field == 13)
			return I18n::Get(I18n::Mod::KeyBeamOpacity, settings.keyBeamOpacityPercent);
		if (field == 17)
			return I18n::Get(I18n::Mod::MovieOpacity, settings.movieOpacityPercent);
		return I18n::Get(I18n::Mod::NoteHeight, settings.noteHeightPercent, settings.noteHeightPercent == 100 ? U" (Default)" : U"");
	}
	String IndicatorText(const SkinPreset::Settings& settings)
	{
		if (!Vertical::ModConfig::Load().enabled)
			return settings.indicatorLandscape ? U"On" : U"Off";
		switch (settings.indicatorPortrait)
		{
		case SkinPreset::IndicatorPortrait::Off:
			return U"Off";
		case SkinPreset::IndicatorPortrait::Both:
			return U"Both";
		default:
			return U"Bottom";
		}
	}
	String BeamText(SkinPreset::KeyBeamMode mode)
	{
		const std::array<StringView, 6> names{ U"Off", U"Normal", U"All Crit", U"All P-Crit", U"Only Crit", U"Only P-Crit" };
		return String{ names[static_cast<size_t>(mode)] };
	}
	struct ChoiceInfo
	{
		String title, value;
		int32 index, last;
	};
	ChoiceInfo Choice(int32 field, const SkinPreset::Settings& settings, bool depth)
	{
		if (field == 1)
			return { String{ I18n::Get(I18n::Mod::MissingImageLabel) }, settings.missing == SkinPreset::MissingMode::Default ? U"Default" : U"Yellow", static_cast<int32>(settings.missing), 1 };
		if (field == 6)
			return { String{ I18n::Get(I18n::Mod::IndicatorLabel) }, IndicatorText(settings), Vertical::ModConfig::Load().enabled ? static_cast<int32>(settings.indicatorPortrait) : static_cast<int32>(settings.indicatorLandscape), Vertical::ModConfig::Load().enabled ? 2 : 1 };
		if (field == 7)
		{
			if (!Portrait())
				return { String{ I18n::Get(I18n::Mod::DepthLabel) }, String{ I18n::Get(I18n::Mod::NotImplemented) }, 0, 0 };
			return { String{ I18n::Get(I18n::Mod::DepthLabel) }, depth ? U"On" : U"Off", static_cast<int32>(depth), 1 };
		}
		if (field == 15)
			return { String{ I18n::Get(I18n::Mod::MovieLayoutLabel) }, String{ I18n::Get(settings.movieLayout == SkinPreset::MovieLayout::LaneReference ? I18n::Mod::MovieLayoutLaneReference : I18n::Mod::MovieLayoutFillScreen) }, static_cast<int32>(settings.movieLayout), 1 };
		return { String{ I18n::Get(I18n::Mod::KeyBeamLabel) }, BeamText(settings.keyBeamMode), static_cast<int32>(settings.keyBeamMode) - 1, 4 };
	}
	bool ChoiceArrowEnabled(const ChoiceInfo& choice, bool right)
	{
		return right ? choice.index < choice.last : choice.index > 0;
	}
	RectF ChoiceRow(int32 field)
	{
		return SettingRect(field);
	}
	RectF ChoiceArrow(int32 field, const ChoiceInfo&, bool right)
	{
		return AdjustRect(field, right);
	}
	struct SettingRowLayout
	{
		RectF label, colon, value;
	};
	SettingRowLayout SettingLayout(const RectF& row, double controlsWidth, double extraValueReserve = 0)
	{
		const double u = Unit();
		const double start = row.x + 4 * u;
		const double end = row.rightX() - controlsWidth;
		const double colonX = (start + end) / 2;
		return { RectF{ start, row.y, Max(1.0, colonX - 8 * u - start), row.h },
				 RectF{ colonX - 4 * u, row.y, 8 * u, row.h },
				 RectF{ colonX + 8 * u, row.y, Max(1.0, end - extraValueReserve - colonX - 8 * u), row.h } };
	}
	SettingRowLayout SettingLayout(int32 field)
	{
		return SettingLayout(SettingRect(field), 61 * Unit(), field == 7 ? 30 * Unit() : 0);
	}
	std::pair<String, String> SplitSettingText(const String& text)
	{
		const size_t split = Min(text.indexOf(U':'), text.indexOf(U'：'));
		if (split == String::npos)
			return { text.trimmed(), U"" };
		return { text.substr(0, split).trimmed(), text.substr(split + 1).trimmed() };
	}
	void DrawSettingText(const SettingRowLayout& layout, StringView title, StringView value, double size)
	{
		const auto font = AssetManagement::SystemFont();
		const auto label = font(SplitSettingText(String{ title }).first);
		const double fitted = Min(size, layout.label.w / Max(1.0, label.region(1.0).w));
		label.drawAt(TextStyle::Outline(0, .12, ColorF{ 0, .9 }), fitted,
					 Vec2{ layout.label.rightX() - label.region(fitted).w / 2, layout.label.center().y }, Palette::White);
		font(U":").drawAt(TextStyle::Outline(0, .12, ColorF{ 0, .9 }), size, layout.colon.center(), Palette::White);
		ModMenuStyle::Text(value, layout.value, size);
	}
	bool Click(const RectF& rect)
	{
		return InputUtils::IsUIMouseInputEnabled() && rect.leftClicked();
	}
	void Label(StringView text, double size, const Vec2& pos, const ColorF& color = Palette::White)
	{
		const auto glyphs = AssetManagement::SystemFont()(text);
		// TextStyle::Outline takes a distance-field factor, not pixels. Draw an
		// one-pixel outer stroke with 90% opacity, shared by both orientations.
		for (const auto& delta : { Vec2{ -1, 0 }, Vec2{ 1, 0 }, Vec2{ 0, -1 }, Vec2{ 0, 1 }, Vec2{ -.707, -.707 }, Vec2{ .707, -.707 }, Vec2{ -.707, .707 }, Vec2{ .707, .707 } })
			glyphs.draw(size, pos + delta, ColorF{ 0.0, 0.9 });
		glyphs.draw(size, pos, color);
	}
	void FitLabel(StringView text, double size, const Vec2& pos, double width)
	{
		const double natural = AssetManagement::SystemFont()(text).region(1.0).w;
		Label(text, Min(size, width / Max(natural, 1.0)), pos);
	}
	MusicGame::GameCreateInfo PreviewInfo()
	{
		MusicGame::GameCreateInfo info;
		info.chartFilePath = FsUtils::GetResourcePath(U"skin_preview/Preview_Piano.kson");
#if KSM_ENABLE_DIAGNOSTICS
		if (SkinFixture::Migration230PreviewChart())
		{
			if (!FileSystem::IsFile(FsUtils::GetResourcePath(U"migration230-fixture")))
				throw Error{ U"Migration230 preview requires an isolated fixture" };
			info.chartFilePath = *SkinFixture::Migration230PreviewChart();
			info.playOption.diagnosticSession = true;
			info.playOption.globalOffsetMs = SkinFixture::Migration230PreviewGlobalOffsetMs().value_or(0);
		}
#endif
		if (!FileSystem::IsFile(info.chartFilePath))
			throw Error{ I18n::Get(I18n::Mod::PreviewChartMissing, U"skin_preview/Preview_Piano.kson") };
		info.playOption.skinPreview = true;
		info.playOption.isAutoPlay = MusicGame::IsAutoPlayYN::Yes;
		info.playOption.isAutoPlaySE = true;
		info.playOption.movieEnabled = ConfigIni::GetInt(ConfigIni::Key::kBGMovie, static_cast<int32>(MovieMode::kOn)) == static_cast<int32>(MovieMode::kOn);
		info.playOption.bgBrightness = Clamp(ConfigIni::GetInt(ConfigIni::Key::kBGBrightness, 100), 0, 100) / 100.0;
		info.playOption.autoSyncMode = AutoSyncMode::kOff;
		info.playOption.fastSlowMode = RuntimeConfig::LoadFastSlowModeFromConfigIni();
		info.playOption.timingHud = RuntimeConfig::LoadTimingHudSettingsFromConfigIni();
		info.playOption.availableHispeedTypes = ConfigIni::LoadAvailableHispeedTypes();
		info.playOption.hispeedSetting = MusicGame::HispeedUtils::FromConfigStringValue(U"450");
		return info;
	}
}

SkinOverlay::SkinOverlay()
	: m_original(SkinPreset::Current()), m_draft(m_original), m_entries(SkinPreset::Discover()), m_cursor(CursorInput::CreateInfo{ .type = CursorInput::Type::Vertical,
																																   .buttonFlags = CursorButtonFlags::kArrowOrBTAll | CursorButtonFlags::kMouseWheel }),
	  m_adjust(CursorInput::CreateInfo{ .type = CursorInput::Type::Horizontal, .buttonFlags = CursorButtonFlags::kArrow, .buttonIntervalSec = 0.05, .buttonIntervalSecFirst = 0.35 }), m_knob(CursorInput::CreateInfo{ .type = CursorInput::Type::Horizontal,
																																																					   .buttonFlags = CursorButtonFlags::kLaser | CursorButtonFlags::kLaserOpposite,
																																																					   .buttonIntervalSec = 0.05,
																																																					   .buttonIntervalSecFirst = 0.35 }),
	  m_fieldNav(CursorInput::CreateInfo{ .type = CursorInput::Type::Vertical,
										  .buttonFlags = CursorButtonFlags::kArrow,
										  .buttonIntervalSec = 0.15,
										  .buttonIntervalSecFirst = 0.35 }),
	  m_previewSize(m_previewContext.outputSize)
	  // The main scene uses painter order. A depth attachment would let the
	  // backdrop occlude the distant highway even though all projected coordinates match.
	  ,
	  m_target(m_previewSize, HasDepth::No)
{
	for (int32 i = 0; i < static_cast<int32>(m_entries.size()); ++i)
		if (m_entries[i].folder == m_draft.folder)
			m_index = i;
	m_scroll = m_index;
	Vertical::DepthPreviewDraft() = m_depthDraft;
	if (SkinFixture::Smoke())
		ScreenCapture::SetScreenshotDirectory(FsUtils::AppDataDirectoryPath());
	if (SkinFixture::Smoke())
		m_fixtureTrace = std::make_unique<TextWriter>(FsUtils::GetResourcePath(U"preview-trace.csv"));
	try
	{
		const GameRender::Scope renderScope{ m_previewContext };
		m_game = std::make_unique<MusicGame::GameMain>(PreviewInfo());
		m_game->start();
	}
	catch (const Error& error)
	{
		m_error = error.what();
	}
}

SkinOverlay::~SkinOverlay()
{
	m_game.reset(); // release preview audio before restoring the title
	Vertical::DepthPreviewDraft().reset();
	if (!m_finished)
		SkinPreset::Activate(m_original);
}

#if KSM_ENABLE_DIAGNOSTICS
namespace
{
	void RequireMigration230PreviewFixture()
	{
		if ((!SkinFixture::Migration230PreviewChart() && !ModDiagnostics::Arguments().contains(U"--movie-options-test")) || !FileSystem::IsFile(FsUtils::GetResourcePath(U"migration230-fixture")))
			throw Error{ U"Migration230 preview diagnostics require an isolated fixture" };
	}
}

Optional<double> SkinOverlay::movieStartTimeSecForDiagnostics() const
{
	RequireMigration230PreviewFixture();
	return m_game ? m_game->movieStartTimeSecForDiagnostics() : none;
}

void SkinOverlay::reloadPreviewForDiagnostics()
{
	RequireMigration230PreviewFixture();
	if (m_game)
		m_game->reloadPreviewGraphics();
}

void SkinOverlay::resetPreviewForDiagnostics(double chartTime)
{
	RequireMigration230PreviewFixture();
	if (m_game)
		m_game->resetPreview(chartTime);
}
bool SkinOverlay::optionVisibleForDiagnostics(int32 field) const
{
	RequireMigration230PreviewFixture();
	return IsOptionField(field);
}
bool SkinOverlay::previewBgaCheckedForDiagnostics() const
{
	RequireMigration230PreviewFixture();
	return previewBgaChecked();
}
bool SkinOverlay::previewBgaTemporaryForDiagnostics() const
{
	RequireMigration230PreviewFixture();
	return previewBgaTemporary();
}
bool SkinOverlay::previewBgaBlinkingForDiagnostics() const
{
	RequireMigration230PreviewFixture();
	return previewBgaBlinking();
}
RectF SkinOverlay::previewFrameRectForDiagnostics() const
{
	RequireMigration230PreviewFixture();
	return PreviewRect(m_previewSize);
}
RectF SkinOverlay::previewBgaRectForDiagnostics() const
{
	RequireMigration230PreviewFixture();
	return PreviewBgaControlRect();
}
void SkinOverlay::setPreviewBgaTimeForDiagnostics(double now)
{
	RequireMigration230PreviewFixture();
	if (!std::isfinite(now) || now < 0 || (m_previewBgaDiagnosticTime && now < *m_previewBgaDiagnosticTime))
		throw Error{ U"Preview BGA diagnostic clock must advance monotonically" };
	m_previewBgaDiagnosticTime = now;
	syncPreviewBga();
}
void SkinOverlay::togglePreviewBgaForDiagnostics()
{
	RequireMigration230PreviewFixture();
	setPreviewBga(!previewBgaChecked());
}
void SkinOverlay::adjustValueForDiagnostics(int32 field, int32 delta)
{
	RequireMigration230PreviewFixture();
	adjustValue(field, delta);
}
bool SkinOverlay::dirtyForDiagnostics() const
{
	RequireMigration230PreviewFixture();
	return dirty();
}
void SkinOverlay::closeForDiagnostics(bool save)
{
	RequireMigration230PreviewFixture();
	close(save);
}
double SkinOverlay::previewTimeForDiagnostics() const
{
	RequireMigration230PreviewFixture();
	return m_game ? m_game->previewTime() : 0.0;
}
double SkinOverlay::layerEpochForDiagnostics() const
{
	RequireMigration230PreviewFixture();
	return m_game ? m_game->layerEpochForDiagnostics() : 0.0;
}
double SkinOverlay::moviePreStartOffsetForDiagnostics() const
{
	RequireMigration230PreviewFixture();
	return m_game ? m_game->moviePreStartOffsetForDiagnostics() : 0.0;
}
#endif

void SkinOverlay::changeSelection(int32 index)
{
	index = Clamp(index, 0, static_cast<int32>(m_entries.size()) - 1);
	if (index == m_index)
		return;
	m_index = index;
	m_draft.folder = m_entries[m_index].folder;
	refreshSkin();
}

double SkinOverlay::previewBgaNow() const
{
#if KSM_ENABLE_DIAGNOSTICS
	if (m_previewBgaDiagnosticTime)
		return *m_previewBgaDiagnosticTime;
#endif
	return m_previewBgaClock.sF();
}
bool SkinOverlay::previewBgaTemporary() const
{
	return !m_draft.previewMovieEnabled && previewBgaNow() < m_previewBgaDeadline;
}
bool SkinOverlay::previewBgaChecked() const
{
	return m_draft.previewMovieEnabled || previewBgaTemporary();
}
bool SkinOverlay::previewBgaBlinking() const
{
	return previewBgaTemporary() && previewBgaNow() - m_previewBgaFeedbackStart < 1.5;
}
void SkinOverlay::requestPreviewBga()
{
	m_previewBgaFailedState.reset();
	if (m_draft.previewMovieEnabled)
		return;
	const double now = previewBgaNow();
	if (!previewBgaTemporary())
		m_previewBgaFeedbackStart = now;
	m_previewBgaDeadline = now + 5.0;
}
bool SkinOverlay::syncPreviewBga()
{
	const bool visible = previewBgaChecked();
	const bool movieEnabled = m_draft.movieOpacityPercent > 0;
	const auto state = std::pair{ visible, movieEnabled };
	if (!m_game || (m_previewBgaAppliedState && *m_previewBgaAppliedState == state))
		return true;
	if (m_previewBgaFailedState && *m_previewBgaFailedState == state)
		return false; // Retry only after an explicit user interaction, never each frame.
	try
	{
		m_game->setPreviewMovieVisible(visible, movieEnabled);
		m_previewBgaAppliedState = state;
		m_previewBgaFailedState.reset();
		return true;
	}
	catch (const Error& error)
	{
		m_previewBgaDeadline = -1.0;
		m_previewBgaFailedState = state;
		m_error = error.what();
		return false;
	}
}
void SkinOverlay::setPreviewBga(bool visible)
{
	m_previewBgaFailedState.reset();
	const bool previous = m_draft.previewMovieEnabled;
	m_previewBgaDeadline = -1.0;
	m_draft.previewMovieEnabled = visible;
	SkinPreset::Activate(m_draft);
	if (!syncPreviewBga())
	{
		m_draft.previewMovieEnabled = previous;
		SkinPreset::Activate(m_draft);
	}
}
void SkinOverlay::refreshSkin()
{
	m_previewBgaFailedState.reset();
	const auto previous = SkinPreset::Current();
	try
	{
		const GameRender::Scope renderScope{ m_previewContext };
		SkinPreset::Activate(m_draft);
		const bool visible = previewBgaChecked();
		if (m_game)
			m_game->reloadPreviewGraphics(visible, m_draft.movieOpacityPercent > 0);
		else
		{
			m_game = std::make_unique<MusicGame::GameMain>(PreviewInfo());
			m_game->start();
			m_game->setPreviewMovieVisible(visible, m_draft.movieOpacityPercent > 0);
		}
		m_previewBgaAppliedState = std::pair{ visible, m_draft.movieOpacityPercent > 0 };
		m_error.clear();
	}
	catch (const Error& error)
	{
		SkinPreset::Activate(previous);
		m_draft = previous;
		m_previewBgaDeadline = -1.0;
		m_error = error.what();
	}
}

void SkinOverlay::adjustValue(int32 field, int32 delta)
{
	if (delta == 0 || (!Portrait() && (field == 7 || field == 9 || field == 15)))
		return;
	if (field == 16)
	{
		setPreviewBga(delta > 0);
		return;
	}
	if (field == 15)
	{
		const auto previous = m_draft.movieLayout;
		m_draft.movieLayout = static_cast<SkinPreset::MovieLayout>(Clamp(static_cast<int32>(m_draft.movieLayout) + delta, 0, 1));
		requestPreviewBga(); // Even an endpoint input refreshes the preview timeout.
		if (m_draft.movieLayout != previous)
			refreshSkin();
		else
			syncPreviewBga();
		return;
	}
	if (field == 17)
	{
		m_draft.setMovieOpacityPercent(m_draft.movieOpacityPercent + delta * 10);
		requestPreviewBga();
		SkinPreset::Activate(m_draft);
		syncPreviewBga();
		return;
	}
	if (field == 1)
	{
		const auto value = delta > 0 ? SkinPreset::MissingMode::Error : SkinPreset::MissingMode::Default;
		if (value != m_draft.missing)
		{
			m_draft.missing = value;
			refreshSkin();
		}
		return;
	}
	if (field == 6)
	{
		if (Vertical::ModConfig::Load().enabled)
			m_draft.indicatorPortrait = static_cast<SkinPreset::IndicatorPortrait>(Clamp(static_cast<int32>(m_draft.indicatorPortrait) + delta, 0, 2));
		else
			m_draft.indicatorLandscape = Clamp(static_cast<int32>(m_draft.indicatorLandscape) + delta, 0, 1) != 0;
	}
	if (field == 7)
	{
		const bool enabled = Clamp(static_cast<int32>(m_depthDraft.backgroundDepthEnabled) + delta, 0, 1) != 0;
		if (enabled != m_depthDraft.backgroundDepthEnabled)
		{
			m_depthDraft.backgroundDepthEnabled = enabled;
			refreshDepth();
		}
		return;
	}
	if (field == 8)
		m_draft.keyBeamMode = static_cast<SkinPreset::KeyBeamMode>(Clamp(static_cast<int32>(m_draft.keyBeamMode) + delta, 1, 5));
	if (field == 9)
	{
		m_depthDialog = true;
		m_depthEdit = -1;
		return;
	}
	if (field == 2)
		m_draft.background1Brightness = Clamp(m_draft.background1Brightness + delta * 10, 0, 100);
	if (field == 3)
		m_draft.background2Opacity = Clamp(m_draft.background2Opacity + delta * 10, 0, 100);
	if (field == 4)
		for (int32 i = 0; i < Abs(delta); ++i)
			m_draft.laserWidthPercent = SkinPreset::StepLaserPercent(m_draft.laserWidthPercent, Sign(delta));
	if (field == 5)
		m_draft.noteHeightPercent = Clamp(m_draft.noteHeightPercent + delta * 5, 50, 200);
	if (field == 11)
		m_draft.slamThicknessPercent = Clamp(m_draft.slamThicknessPercent + delta * 5, 50, 200);
	if (field == 12)
		m_draft.keyBeamLengthPercent = Clamp(m_draft.keyBeamLengthPercent + delta * 25, 25, 100);
	if (field == 13)
		m_draft.keyBeamOpacityPercent = Clamp(m_draft.keyBeamOpacityPercent + delta * 10, 0, 100);
	SkinPreset::Activate(m_draft);
}

namespace
{
	RectF DepthPanel()
	{
		const auto a = Portrait() ? Vertical::MenuContent::Rect() : RectF{ Scene::Rect() };
		return { a.x + a.w * .05, a.y + a.h * .18, a.w * .9, Min(a.h * .65, 530 * Unit()) };
	}
	RectF DepthRow(int32 i)
	{
		const auto p = DepthPanel();
		return { p.x + 16 * Unit(), p.y + (62 + i * 43) * Unit(), p.w - 32 * Unit(), 38 * Unit() };
	}
	RectF DepthAction(int32 i, int32 action)
	{
		const auto row = DepthRow(i);
		return { row.br().x - (action == 0 ? 158 : action == 1 ? 120
															   : 82) *
								  Unit(),
				 row.y, action == 2 ? 82 * Unit() : 34 * Unit(), row.h };
	}
	RectF DepthDone()
	{
		const auto p = DepthPanel();
		return { p.br().x - 100 * Unit(), p.br().y - 46 * Unit(), 84 * Unit(), 32 * Unit() };
	}
	RectF DepthResetAll()
	{
		const auto p = DepthPanel();
		return { p.x + 16 * Unit(), p.br().y - 46 * Unit(), 200 * Unit(), 32 * Unit() };
	}
}
void SkinOverlay::refreshDepth()
{
	Vertical::DepthPreviewDraft() = m_depthDraft;
	try
	{
		const GameRender::Scope scope{ m_previewContext };
		if (m_game)
			m_game->reloadPreviewGraphics();
		m_error.clear();
	}
	catch (const Error& error)
	{
		m_error = error.what();
	}
}
void SkinOverlay::updateDepthDialog()
{
	if (m_depthEdit >= 0)
	{
		for (const char32 c : TextInput::GetRawInput())
		{
			if (c >= U'0' && c <= U'9' && m_depthDigits.size() < 3)
				m_depthDigits.push_back(c);
			else if (c == U'\b' && !m_depthDigits.isEmpty())
				m_depthDigits.pop_back();
		}
		if (KeyConfig::Down(kButtonBack) || KeyEscape.down())
		{
			m_depthEdit = -1;
			return;
		}
		if (KeyEnter.down())
		{
			const auto value = Vertical::ParseDepthPercent(m_depthDigits);
			if (value)
			{
				m_depthDraft.depthIntensities[m_depthEdit] = *value;
				m_depthEdit = -1;
				refreshDepth();
			}
		}
		return;
	}
	if (KeyConfig::Down(kButtonBack) || Click(DepthDone()))
	{
		m_depthDialog = false;
		return;
	}
	const int32 knob = m_knob.deltaCursor();
	const bool modifier = KeyConfig::Pressed(kButtonFX_L) || KeyConfig::Pressed(kButtonFX_R);
	m_depthIndex = (m_depthIndex + m_fieldNav.deltaCursor() + (modifier ? knob : 0) + 80) % 8;
	const int32 delta = m_adjust.deltaCursor() + (modifier ? 0 : knob);
	if (delta)
	{
		m_depthDraft.depthIntensities[m_depthIndex] = Clamp(m_depthDraft.depthIntensities[m_depthIndex] + delta, 0, 200);
		refreshDepth();
	}
	bool enter = KeyConfig::Down(kButtonStart);
	for (int32 i = 0; i < 8; ++i)
	{
		if (Click(DepthAction(i, 0)) || Click(DepthAction(i, 1)))
		{
			m_depthIndex = i;
			const int32 d = DepthAction(i, 0).mouseOver() ? -1 : 1;
			m_depthDraft.depthIntensities[i] = Clamp(m_depthDraft.depthIntensities[i] + d, 0, 200);
			refreshDepth();
			return;
		}
		if (Click(DepthAction(i, 2)))
		{
			m_depthDraft.ResetDepthImage(i);
			refreshDepth();
			return;
		}
		if (Click(DepthRow(i)))
		{
			m_depthIndex = i;
			enter = true;
		}
	}
	if (Click(DepthResetAll()))
	{
		m_depthDraft.ResetDepthImages();
		refreshDepth();
		return;
	}
	if (KeyDelete.down())
	{
		m_depthDraft.ResetDepthImage(m_depthIndex);
		refreshDepth();
	}
	if (enter)
	{
		m_depthEdit = m_depthIndex;
		m_depthDigits.clear();
	}
}
void SkinOverlay::drawDepthDialog() const
{
	const double u = Unit();
	Scene::Rect().draw(ColorF{ 0, .75 });
	const auto panel = DepthPanel();
	panel.draw(ColorF{ .025, .07, .04 }).drawFrame(u, ColorF{ .6 });
	FitLabel(I18n::Get(I18n::Mod::DepthTitle), 24 * u, panel.pos + Vec2{ 16 * u, 12 * u }, panel.w - 32 * u);
	FitLabel(U"{} · Enter: {} · Delete: {}"_fmt(I18n::Get(I18n::Mod::StrengthRange), I18n::Get(I18n::Mod::NumberInput), I18n::Get(I18n::Mod::Defaults)), 14 * u, panel.pos + Vec2{ 16 * u, 43 * u }, panel.w - 32 * u);
	for (int32 i = 0; i < 8; ++i)
	{
		const auto row = DepthRow(i);
		if (i == m_depthIndex)
			row.draw(ColorF{ 1.0, .15 });
		ModMenuStyle::Hover(row, m_depthEdit < 0);
		const String name = i == 7 ? String{ I18n::Get(I18n::Mod::CustomOther) } : String{ Vertical::kDepthImageNames[i] };
		DrawSettingText(SettingLayout(row, 170 * u), name, U"{}%"_fmt(m_depthDraft.depthIntensities[i]), 18 * u);
		for (int32 action = 0; action < 3; ++action)
		{
			const auto b = DepthAction(i, action);
			b.draw(ColorF{ 1.0, .1 });
			ModMenuStyle::Hover(b, m_depthEdit < 0);
			if (action < 2)
				AdjustSymbol(b, action == 1);
			else
				ModMenuStyle::Text(I18n::Get(I18n::Mod::Defaults), b.stretched(-5 * u, 0), 16 * u);
		}
	}
	DepthDone().draw(ColorF{ 1.0, .15 });
	ModMenuStyle::Hover(DepthDone(), m_depthEdit < 0);
	ModMenuStyle::Text(I18n::Get(I18n::Mod::Close), DepthDone().stretched(-8 * u, 0), 18 * u);
	DepthResetAll().draw(ColorF{ 1.0, .1 });
	ModMenuStyle::Hover(DepthResetAll(), m_depthEdit < 0);
	FitLabel(I18n::Get(I18n::Mod::ResetAll), 18 * u, DepthResetAll().pos + Vec2{ 8 * u, 4 * u }, DepthResetAll().w - 16 * u);
	if (m_depthEdit >= 0)
	{
		const auto center = panel.center();
		const RectF box{ center - Vec2{ 150 * u, 55 * u }, 300 * u, 110 * u };
		box.draw(ColorF{ .02, .04, .03 }).drawFrame(u, Palette::White);
		FitLabel(U"0–200% · Enter: {} / Esc: {}"_fmt(I18n::Get(I18n::Mod::NumberInput), I18n::Get(I18n::Mod::Cancel)), 16 * u, box.pos + Vec2{ 10 * u, 10 * u }, box.w - 20 * u);
		Label(m_depthDigits.isEmpty() ? U"_" : m_depthDigits, 30 * u, box.pos + Vec2{ 10 * u, 43 * u });
	}
}

bool SkinOverlay::dirty() const
{
	return m_draft != m_original || m_depthDraft.backgroundDepthEnabled != m_originalDepth.backgroundDepthEnabled || m_depthDraft.depthIntensities != m_originalDepth.depthIntensities;
}
void SkinOverlay::requestClose()
{
	if (!dirty())
	{
		close(false);
		return;
	}
	m_confirm = true;
	m_yes = true;
	m_mouseHeld = -1;
}

void SkinOverlay::close(bool save)
{
	if (save)
	{
		Array<std::pair<String, int32>> configValues{
			{ String{ ConfigIni::Key::kBGMovie }, static_cast<int32>(m_draft.movieOpacityPercent > 0 ? MovieMode::kOn : MovieMode::kOff) },
			{ U"vertical_background_depth_enabled", m_depthDraft.backgroundDepthEnabled ? 1 : 0 }
		};
		for (size_t i = 0; i < 8; ++i)
			configValues.emplace_back(U"vertical_depth_strength_" + String{ Vertical::kDepthImageNames[i] }, m_depthDraft.depthIntensities[i]);
		if (!SkinPreset::SaveWithConfig(m_draft, configValues, Vertical::SettingsPersistence()))
		{
			m_error = I18n::Get(I18n::Mod::SkinSaveFailed);
			m_confirm = false;
			return;
		}
	}
	Vertical::DepthPreviewDraft().reset();
	m_game.reset();
	SkinPreset::Activate(save ? m_draft : m_original);
	m_finished = true;
}

void SkinOverlay::openSkinHelp()
{
	m_helpReturnFocus = m_focus;
	m_skinHelp = true;
	m_back.setBackButtonFocused(true);
	m_mouseHeld = -1;
	m_entryGate = {};
	m_entryClock.restart();
}

void SkinOverlay::closeSkinHelp()
{
	m_skinHelp = false;
	m_focus = !Portrait() && m_helpReturnFocus == 15 ? 17 : m_helpReturnFocus;
	m_back.setBackButtonFocused(m_focus == 10);
	m_entryGate = {};
	m_entryClock.restart();
}

void SkinOverlay::update()
{
	if (!Portrait() && m_focus == 15)
		m_focus = 17;
	syncPreviewBga();
	m_back.setModScreenLayout();
	m_back.setBackButtonFocused(m_skinHelp || (m_focus == 10 && !m_skinHelp && !m_confirm && !m_depthDialog));
	const bool helpBackClicked = m_back.update(noco::HitTestEnabledYN{ InputUtils::IsUIMouseInputEnabled() }, !m_skinHelp);
	if (m_game)
	{
		try
		{
			(void)m_game->update();
		}
		catch (const Error& error)
		{
			m_error = error.what();
			m_game.reset();
		}
	}
	m_scroll += (m_index - m_scroll) * (1.0 - std::exp(-18.0 * Scene::DeltaTime()));
	if (SkinFixture::Smoke())
	{
		updateFixture();
		return;
	}
	if (ModDiagnostics::Arguments().contains(U"--enhanced-menu-test"))
	{
		if (m_fixtureClock.sF() > .5)
			close(false);
		return;
	}
	// Read each device every frame so changing focus or releasing FX cannot
	// replay a stale delta. Both configured digital and analog knobs use this path.
	m_cursor.update();
	m_adjust.update();
	m_knob.update();
	m_fieldNav.update();
	if (!m_entryGate.accept(m_entryClock.sF(), KeyConfig::Pressed(kButtonStart) || MouseL.pressed(), KeyConfig::Down(kButtonStart) || MouseL.down()))
		return;
	if (m_skinHelp)
	{
		if (helpBackClicked || KeyConfig::Down(kButtonBack) || KeyEscape.down() || KeyConfig::Down(kButtonStart))
		{
			closeSkinHelp();
		}
		return;
	}
	const int32 knobDelta = m_knob.deltaCursor();
	const bool selectWithKnob = KeyConfig::Pressed(kButtonFX_L) || KeyConfig::Pressed(kButtonFX_R);
	if (m_depthDialog)
	{
		updateDepthDialog();
		return;
	}
	if (m_confirm)
	{
		if (KeyConfig::Down(kButtonBack))
		{
			m_confirm = false;
			return;
		}
		if (KeyLeft.down() || KeyRight.down() || KeyTab.down() || KeyConfig::Down(kButtonFX_L) || KeyConfig::Down(kButtonFX_R))
			m_yes = !m_yes;
		const double u = Unit(), cx = Scene::Width() / 2.0, cy = Scene::Height() / 2.0;
		const RectF yes{ cx - 145 * u, cy + 12 * u, 120 * u, 44 * u }, no{ cx + 25 * u, cy + 12 * u, 120 * u, 44 * u };
		if (Click(yes))
		{
			close(true);
			return;
		}
		if (Click(no))
		{
			close(false);
			return;
		}
		if (KeyConfig::Down(kButtonStart))
			close(m_yes);
		return;
	}
	if (KeyConfig::Down(kButtonBack))
	{
		requestClose();
		return;
	}
	const auto previewBga = PreviewBgaControlRect();
	if (InputUtils::IsUIMouseInputEnabled() && previewBga.mouseOver())
		m_focus = 16;
	if (Click(previewBga))
	{
		m_focus = 16;
		m_keyboardRegion = false;
		m_mouseHeld = -1;
		setPreviewBga(!previewBgaChecked());
		return; // One click toggles only the checkbox, never an underlying setting.
	}
	if (KeyTab.down())
	{
		m_focus = TabFocus(m_focus, KeyShift.pressed());
		m_keyboardRegion = true;
		m_mouseHeld = -1;
	}
	if (knobDelta != 0)
		m_keyboardRegion = false;
	if (selectWithKnob)
	{
		// FX is a modifier only: holding it must not alter the current value.
		// Arrows and knobs share TAB order and reverse navigation.
		const int32 selectionDelta = m_adjust.deltaCursor() + knobDelta;
		m_focus = StepFocus(m_focus, selectionDelta);
		m_keyboardRegion = false;
		m_mouseHeld = -1;
		return;
	}
	if (m_focus == 16)
	{
		m_mouseHeld = -1;
		if (m_fieldNav.deltaCursor() != 0)
		{
			m_focus = m_fieldNav.deltaCursor() > 0 ? 14 : 13;
			return;
		}
		if (KeyConfig::Down(kButtonStart))
		{
			setPreviewBga(!previewBgaChecked());
			return;
		}
		if (const int32 delta = m_adjust.deltaCursor() + knobDelta; delta != 0)
		{
			setPreviewBga(delta > 0);
			return;
		}
		// Without a keyboard action, allow pointer focus to leave the checkbox.
	}
	if (IsOptionField(m_focus) && m_fieldNav.deltaCursor() != 0)
	{
		const int32 next = StepOptionFocus(m_focus, m_fieldNav.deltaCursor());
		if (next != 0 && next != 10)
			m_focus = next;
		m_mouseHeld = -1;
	}
	bool wheelHandled = false;
	for (const int32 field : NumericFields)
	{
		if (InputUtils::IsUIMouseInputEnabled() && SettingRect(field).mouseOver())
			m_focus = field;
		if (Click(SettingRect(field)))
		{
			m_focus = field;
			m_keyboardRegion = false;
			if (field == 17 && !Click(AdjustRect(field, false)) && !Click(AdjustRect(field, true)))
			{
				requestPreviewBga();
				syncPreviewBga();
			}
		}
		if (InputUtils::IsUIMouseInputEnabled() && SettingRect(field).mouseOver() && Mouse::Wheel() != 0.0)
		{
			m_focus = field;
			adjustValue(field, Mouse::Wheel() < 0 ? 1 : -1);
			wheelHandled = true;
		}
		for (int32 button = 0; button < 2; ++button)
		{
			if (Click(AdjustRect(field, button == 1)))
			{
				m_focus = field;
				m_keyboardRegion = false;
				adjustValue(field, button ? 1 : -1);
				m_mouseHeld = field * 2 + button;
				m_mouseNext = 0.35;
				m_mouseRepeat.restart();
			}
		}
	}
	for (const int32 field : ChoiceFields())
	{
		const auto hit = ChoiceRow(field);
		const auto choice = Choice(field, m_draft, m_depthDraft.backgroundDepthEnabled);
		if (InputUtils::IsUIMouseInputEnabled() && hit.mouseOver())
			m_focus = field;
		if (Click(hit))
		{
			m_focus = field;
			m_keyboardRegion = false;
		}
		const bool left = ChoiceArrowEnabled(choice, false) && Click(ChoiceArrow(field, choice, false));
		const bool right = ChoiceArrowEnabled(choice, true) && Click(ChoiceArrow(field, choice, true));
		if (left || right)
		{
			m_focus = field;
			m_keyboardRegion = false;
			adjustValue(field, left ? -1 : 1);
		}
		else if (field == 15 && Click(hit))
		{
			requestPreviewBga(); // Selecting or clicking a clamped endpoint is still an interaction.
			syncPreviewBga();
		}
		if (InputUtils::IsUIMouseInputEnabled() && hit.mouseOver() && Mouse::Wheel() != 0)
		{
			m_focus = field;
			m_keyboardRegion = false;
			adjustValue(field, Mouse::Wheel() < 0 ? 1 : -1);
			wheelHandled = true;
		}
	}
	if (InputUtils::IsUIMouseInputEnabled() && SkinHelpRect().mouseOver())
		m_focus = 14;
	if (Click(SkinHelpRect()) || (m_focus == 14 && KeyConfig::Down(kButtonStart)))
	{
		openSkinHelp();
		return;
	}
	if (Click(DepthPlusRect()))
	{
		m_focus = 9;
		m_keyboardRegion = false;
		adjustValue(9, 1);
	}
	if (!MouseL.pressed())
		m_mouseHeld = -1;
	if (m_mouseHeld >= 0 && InputUtils::IsUIMouseInputEnabled() && AdjustRect(m_mouseHeld / 2, m_mouseHeld % 2 == 1).mouseOver() && m_mouseRepeat.sF() >= m_mouseNext)
	{
		adjustValue(m_mouseHeld / 2, m_mouseHeld % 2 ? 1 : -1);
		m_mouseNext = m_mouseRepeat.sF() + 0.05;
	}
	if (m_focus == 0 && !wheelHandled)
	{
		if (!m_entries.isEmpty())
			changeSelection(m_index + m_cursor.deltaCursor() + knobDelta);
	}
	{
		const double u = Unit();
		for (int32 i = 0; i < static_cast<int32>(m_entries.size()); ++i)
		{
			const double y = ListCenterY() + (i - m_scroll) * 52 * u;
			if (y >= PresetList().y + 24 * u && y <= PresetList().br().y - 24 * u && Click(PresetRow(i - m_scroll)))
			{
				m_focus = 0;
				changeSelection(i);
			}
		}
	}
	if (IsOptionField(m_focus))
		adjustValue(m_focus, m_adjust.deltaCursor() + knobDelta);
	if (KeyConfig::Down(kButtonStart) && IsOptionField(m_focus))
		adjustValue(m_focus, 1);
	else if (KeyConfig::Down(kButtonStart) && (m_focus == 0 || m_focus == 10))
		requestClose();
}

void SkinOverlay::updateFixture()
{
	const double wall = m_fixtureClock.sF();
	if (!m_error.isEmpty())
		throw Error{ m_error };
	if (m_game && m_fixtureTrace)
	{
		const auto& view = m_game->previewView();
		const auto& d = view.detailedJudgments;
		const int32 judged = d.fastError + d.fastNear + d.fastCritical + d.perfectCritical + d.slowCritical + d.slowNear + d.slowError;
		m_fixtureTrace->writeln(wall, U",", m_game->previewTime(), U",", view.score, U",", view.gaugePercentage, U",", m_draft.folder, U",", static_cast<int>(m_draft.missing), U",", m_draft.background1Brightness, U",", m_draft.background2Opacity, U",", m_draft.laserWidthPercent, U",", m_draft.noteHeightPercent, U",", judged, U",", view.inputTiming.count, U",", view.inputTiming.meanMs(), U",", view.inputTiming.absoluteMeanMs(), U",", view.previewChipDemoCount, U",", d.fastError, U",", d.fastNear, U",", d.fastCritical, U",", d.perfectCritical, U",", d.slowCritical, U",", d.slowNear, U",", d.slowError, U",", view.exScore, U",", view.exMaximum);
	}
	const auto once = [&](int32 id, double time)
	{
		if (wall < time || m_fixtureStages.contains(id))
			return false;
		m_fixtureStages.insert(id);
		return true;
	};
	if (ModDiagnostics::Arguments().contains(U"--viewport-options-smoke"))
	{
		if (once(100, .25))
		{
			// Render each supported locale with this real preview and its existing hit geometry.
			const String originalLanguage{ ConfigIni::GetString(ConfigIni::Key::kLanguage) };
			const std::array<StringView, 5> languages{ U"English", U"Japanese", U"Korean", U"Simplified Chinese", U"Traditional Chinese" };
			RenderTexture localizedOutput{ Scene::Size(), HasDepth::Yes };
			for (size_t language = 0; language < languages.size(); ++language)
			{
				I18n::LoadLanguage(languages[language]);
				for (const auto& entry : m_entries)
					if (entry.folder == U"default")
						SkinFixture::Check(entry.description == U"K-Shoot MANIA v2.3.0 default skin", U"skin description metadata stays English across language changes");
				for (const int32 field : ChoiceFields())
				{
					const auto choice = Choice(field, m_draft, m_depthDraft.backgroundDepthEnabled);
					const auto row = ChoiceRow(field);
					const auto arrow = ChoiceArrow(field, choice, choice.index < choice.last);
					SkinFixture::Check(arrow.x >= row.x && arrow.rightX() <= row.rightX() + 2 * Unit(), U"localized choice arrow stays in its clickable row");
				}
				for (const int32 field : OptionOrder())
				{
					if (field == 9)
						continue;
					const auto layout = SettingLayout(field);
					const auto& reference = SettingLayout(field == 1 || field == 2 || field == 3 || field == 6 || field == 7 || field == 15 || field == 17 ? 1 : 4);
					SkinFixture::Check(layout.colon.x == reference.colon.x && layout.label.rightX() < layout.colon.x && layout.value.x > layout.colon.rightX(), U"column colon and independent title/value regions align");
					SkinFixture::Check(layout.value.rightX() < AdjustRect(field, false).x, U"values cannot overlap button pair");
				}
				for (const int32 field : ChoiceFields())
				{
					const auto choice = Choice(field, m_draft, m_depthDraft.backgroundDepthEnabled);
					for (const bool right : { false, true })
						SkinFixture::Check(ChoiceArrow(field, choice, right) == AdjustRect(field, right), U"choice arrows occupy numeric control slots");
				}
				SkinFixture::Check(!DepthPlusRect().intersects(AdjustRect(7, false)) && !DepthPlusRect().intersects(SettingLayout(7).value), U"depth detail button has its own nonoverlapping slot");
				for (int stage = 0; stage < 4; ++stage)
				{
					m_confirm = stage == 1;
					m_depthDialog = stage == 2;
					m_skinHelp = stage == 3;
					m_back.setBackButtonFocused(m_skinHelp);
					{
						const ScopedRenderTarget3D t3{ localizedOutput.clear(Palette::Black) };
						const ScopedRenderTarget2D t2{ localizedOutput };
						draw();
						Graphics3D::Flush();
						Graphics2D::Flush();
					}
					Image image;
					localizedOutput.readAsImage(image);
					image.save(FsUtils::GetResourcePath(U"viewport-l10n-{}-{}-{}-{}.png"_fmt(language, Scene::Width(), Scene::Height(), stage)));
				}
				m_confirm = false;
				m_depthDialog = false;
				m_skinHelp = false;
				m_back.setBackButtonFocused(false);
			}
			{
				const GameRender::Scope renderScope{ m_previewContext };
				MusicGame::Graphics::TimingOverlay timing;
				MusicGame::TimingHudSettings settings;
				settings.display = TimingMsDisplay::kAll;
				const MusicGame::TimingFeedback feedback{ MusicGame::Judgment::JudgmentResult::kNearFast, 75, 0 };
				RenderTexture frame{ Scene::Size() };
				for (const int32 milliseconds : { 0, 849, 850, 975, 1099, 1100 })
				{
					timing.update(FastSlowMode::kNew, settings, feedback, milliseconds / 1000.0);
					{
						const ScopedRenderTarget2D target{ frame.clear(Palette::Black) };
						timing.draw();
						Graphics2D::Flush();
					}
					Image image;
					frame.readAsImage(image);
					image.save(FsUtils::GetResourcePath(U"timing-fade-{}.png"_fmt(milliseconds)));
				}
			}
			I18n::LoadLanguage(originalLanguage);
			SkinFixture::Check(TabFocus(0, false) == 1 && TabFocus(1, false) == 16 && TabFocus(16, false) == 14 && TabFocus(14, false) == 10 && TabFocus(10, false) == 0, U"Tab cycles list-options-preview-help-back");
			SkinFixture::Check(TabFocus(5, false) == 16 && TabFocus(8, true) == 0 && TabFocus(16, true) == 1 && TabFocus(10, true) == 14, U"Tab treats all options as one region and resets on entry");
			SkinFixture::Check(StepFocus(1, 1) == 7 && StepFocus(7, 1) == 9 && StepFocus(3, 1) == 17 && StepFocus(17, 1) == (Portrait() ? 15 : 6) && (!Portrait() || StepFocus(15, 1) == 6) && StepFocus(13, 1) == 16 && StepFocus(16, 1) == 14 && StepFocus(0, -1) == 10, U"knob preserves individual targets including depth plus");
			SkinFixture::Check(IsOptionField(15) == Portrait() && IsOptionField(17) && !IsOptionField(16), U"portrait layout visibility matches active option navigation");
			const auto checkbox = PreviewBgaControlRect(), preview = PreviewRect(m_previewSize);
			SkinFixture::Check(checkbox.w > 0 && checkbox.h > 0 && checkbox.x >= 0 && checkbox.rightX() <= Scene::Width() && checkbox.bottomY() < SettingRect(1).y && !checkbox.intersects(preview), U"permanent preview checkbox stays in the upper blank area outside the preview");
			SkinFixture::Check(!checkbox.intersects(OptionsRect()) && SettingRect(16).w == 0 && SettingRect(16).h == 0, U"preview checkbox does not retain a normal setting-row hitbox");
			for (const auto order : { ChoiceFields(), OptionOrder(), FocusOrder() })
				SkinFixture::Check((std::find(order.begin(), order.end(), 15) != order.end()) == Portrait(), U"portrait layout is excluded from every landscape input and draw order");
			if (!Portrait())
			{
				const auto previous = m_draft;
				adjustValue(15, 1);
				adjustValue(15, -1);
				SkinFixture::Check(m_draft == previous, U"hidden layout input preserves the saved portrait preference");
				SkinFixture::Check(SettingRect(15).w == 0 && SettingRect(15).h == 0, U"hidden layout has no mouse target");
				SkinFixture::Check(SettingRect(17).y == SettingRect(12).y && SettingRect(6).y == SettingRect(13).y, U"landscape BGA opacity and indicator rows close the hidden layout gap");
			}
			SkinFixture::Check(SettingRect(6).x == PolicyRect().x && SettingRect(8).x > SettingRect(6).x, U"two-column option order");
			SkinFixture::Check(OptionsRect().bottomY() < PreviewTop() && OptionsRect().y >= Vertical::MenuContent::Rect().y, U"option grid stays above preview inside letterbox");
			{
				Vertical::DiagnosticInputReplay::Session replay;
				const int32 oldType = ConfigIni::GetInt(ConfigIni::Key::kLaserInputType);
				ConfigIni::SetInt(ConfigIni::Key::kLaserInputType, ConfigIni::Value::LaserInputType::kKeyboard);
				const auto pulse = [&](Button button, bool knob)
				{
					Vertical::DiagnosticInputReplay::Frame(0);
					if (knob)
						m_knob.update();
					else
						m_fieldNav.update();
					Vertical::DiagnosticInputReplay::Frame(Vertical::DiagnosticInputReplay::Mask(button));
					if (knob)
					{
						m_knob.update();
						return m_knob.deltaCursor();
					}
					m_fieldNav.update();
					return m_fieldNav.deltaCursor();
				};
				const int32 down = pulse(kButtonDown, false), up = pulse(kButtonUp, false);
				SkinFixture::Check(StepOptionFocus(7, down) == 9 && StepOptionFocus(9, down) == 2 && StepOptionFocus(2, up) == 9, U"arrow device reaches depth plus between depth and background brightness");
				const int32 right = pulse(kButtonLeftLaserR, true), left = pulse(kButtonLeftLaserL, true);
				SkinFixture::Check(StepFocus(7, right) == 9 && StepFocus(9, right) == 2 && StepFocus(2, left) == 9, U"laser device reaches depth plus in both directions");
				ConfigIni::SetInt(ConfigIni::Key::kLaserInputType, oldType);
			}
			SkinFixture::Check(!dirty(), U"unchanged viewport has no save confirmation requirement");
			const auto depthBefore = m_depthDraft.backgroundDepthEnabled;
			m_depthDraft.backgroundDepthEnabled = !depthBefore;
			SkinFixture::Check(dirty(), U"depth draft participates in the save decision");
			m_depthDraft.backgroundDepthEnabled = depthBefore;
			SkinFixture::Check(!dirty(), U"restoring the last saved state suppresses save confirmation again");
			{
				const GameRender::Scope scope{ m_previewContext };
				SkinFixture::Check(m_previewSize == Scene::Size() && m_game->renderContext().outputSize == m_previewSize, U"preview uses the actual gameplay output resolution rather than a fixed portrait size");
				auto info = PreviewInfo();
				info.playOption.skinPreview = false;
				SkinFixture::Check(m_game->settingsHispeed().type == MusicGame::HispeedType::OMod && m_game->settingsHispeed().value == 450 && m_game->settingsEffectiveHispeed() == 450, U"preview always uses OMod 450 independently of saved hispeed");
				const auto& chart = m_game->chartData();
				const auto cache = kson::CreateTimingCache(chart.beat);
				MusicGame::Graphics::GraphicsMain ordinary{ chart, cache, {}, FileSystem::ParentPath(info.chartFilePath), info.playOption };
				ordinary.update(MusicGame::GameStatus{}, m_game->previewView(), cache);
				const auto expected = ordinary.geometrySignature(m_game->previewView());
				const auto actual = m_game->geometrySignature();
				SkinFixture::Check(actual.size() == expected.size(), U"preview and gameplay report the same geometry points");
				for (size_t point = 0; point < actual.size(); ++point)
					SkinFixture::Check(Abs(actual[point] - expected[point]) < .0001, U"preview camera gear endpoints judgment anchor and cursor plane match gameplay projection");
				JSON report;
				report[U"width"] = m_previewSize.x;
				report[U"height"] = m_previewSize.y;
				report[U"actual"] = actual;
				report[U"gameplay"] = expected;
				report.save(FsUtils::GetResourcePath(U"viewport-native-geometry.json"));
			}
			const auto savedDraft = m_draft;
			const auto savedDepth = m_depthDraft;
			const auto& columnOrder = OptionOrder();
			for (size_t i = 0; i + 1 < columnOrder.size(); ++i)
				SkinFixture::Check(StepOptionFocus(columnOrder[i], 1) == columnOrder[i + 1] && StepOptionFocus(columnOrder[i + 1], -1) == columnOrder[i], U"up/down follows left column then right column");
			for (const int32 field : ChoiceFields())
			{
				if (field == 7 && !Portrait())
				{
					const auto old = m_depthDraft.backgroundDepthEnabled;
					adjustValue(7, 1);
					SkinFixture::Check(Choice(7, m_draft, old).last == 0 && m_depthDraft.backgroundDepthEnabled == old, U"landscape depth is explicitly unavailable and cannot change");
					continue;
				}
				adjustValue(field, -100);
				const auto first = Choice(field, m_draft, m_depthDraft.backgroundDepthEnabled);
				SkinFixture::Check(first.index == 0 && !ChoiceArrowEnabled(first, false) && ChoiceArrowEnabled(first, true), U"first choice hides left arrow");
				adjustValue(field, -1);
				SkinFixture::Check(Choice(field, m_draft, m_depthDraft.backgroundDepthEnabled).index == 0, U"first choice blocks previous input");
				adjustValue(field, 100);
				const auto last = Choice(field, m_draft, m_depthDraft.backgroundDepthEnabled);
				SkinFixture::Check(last.index == last.last && ChoiceArrowEnabled(last, false) && !ChoiceArrowEnabled(last, true), U"last choice hides right arrow");
				adjustValue(field, 1);
				SkinFixture::Check(Choice(field, m_draft, m_depthDraft.backgroundDepthEnabled).index == last.last, U"last choice blocks next input");
			}
			m_draft = savedDraft;
			m_depthDraft = savedDepth;
			refreshDepth();
			refreshSkin();
			for (const int32 a : NumericFields)
				for (const int32 b : NumericFields)
					if (a != b)
						for (const bool pa : { false, true })
							for (const bool pb : { false, true })
								SkinFixture::Check(!AdjustRect(a, pa).intersects(AdjustRect(b, pb)), U"numeric button boxes do not overlap across rows or columns");
			SkinFixture::Check(SettingRect(3).x == SettingRect(2).x && SettingRect(4).x == SettingRect(5).x && SettingRect(4).y == SettingRect(1).y, U"screenshot layout groups both background values left and widths right");
			m_focus = TabFocus(0, false);
			m_keyboardRegion = true;
		}
		if (once(101, 1))
			ScreenCapture::SaveCurrentFrame(U"viewport-options-group.png");
		if (once(102, 1.5))
		{
			m_draft.indicatorPortrait = SkinPreset::IndicatorPortrait::Off;
			SkinPreset::Activate(m_draft);
		}
		if (once(103, 2))
			ScreenCapture::SaveCurrentFrame(U"viewport-indicator-off.png");
		if (once(104, 2.5))
		{
			m_draft.indicatorPortrait = SkinPreset::IndicatorPortrait::Both;
			SkinPreset::Activate(m_draft);
		}
		if (once(105, 3))
			ScreenCapture::SaveCurrentFrame(U"viewport-indicator-both.png");
		if (once(106, 3.5))
		{
			m_draft.indicatorPortrait = SkinPreset::IndicatorPortrait::Bottom;
			SkinPreset::Activate(m_draft);
		}
		if (once(107, 4))
		{
			m_depthDraft.backgroundDepthEnabled = false;
			refreshDepth();
		}
		if (once(108, 4.5))
			ScreenCapture::SaveCurrentFrame(U"viewport-depth-off.png");
		if (once(109, 5))
		{
			m_depthDraft.backgroundDepthEnabled = true;
			refreshDepth();
			m_depthDialog = true;
			m_depthIndex = 5;
		}
		if (once(110, 5.5))
			ScreenCapture::SaveCurrentFrame(U"viewport-depth-details.png");
		if (once(111, 6))
		{
			m_depthDraft.depthIntensities[5] = 0;
			refreshDepth();
			SkinFixture::Check(Vertical::EffectiveDepthConfig().depthIntensities[5] == 0, U"depth preview uses unsaved draft");
			m_depthDraft.ResetDepthImage(5);
			refreshDepth();
			SkinFixture::Check(Vertical::EffectiveDepthConfig().depthIntensities[5] == 35, U"depth individual reset keeps defaults");
			SkinFixture::Check(Vertical::ModConfig::Load().depthIntensities[5] == 35, U"depth preview did not persist draft");
			m_depthDialog = false;
		}
		if (once(112, 6.2))
		{
			m_focus = TabFocus(TabFocus(TabFocus(1, false), false), false);
			m_keyboardRegion = true;
			// Apply the real overlay focus on the next update before checking BACK.
			return;
		}
		if (once(113, 6.6))
		{
			SkinFixture::Check(m_focus == 10 && m_back.backButtonFocused(), U"BACK group remains visible and focused without a mouse hover");
			ScreenCapture::SaveCurrentFrame(U"viewport-back-group.png");
		}
		if (once(114, 6.8))
		{
			m_focus = TabFocus(10, false);
			m_keyboardRegion = true;
		}
		const std::array<SkinPreset::KeyBeamMode, 6> modes{ SkinPreset::KeyBeamMode::Normal, SkinPreset::KeyBeamMode::AllCrit, SkinPreset::KeyBeamMode::AllPerfect, SkinPreset::KeyBeamMode::OnlyCrit, SkinPreset::KeyBeamMode::OnlyPerfect, SkinPreset::KeyBeamMode::Normal };
		for (int i = 0; i < 6; ++i)
		{
			if (once(120 + i, 7 + i))
			{
				m_draft.keyBeamMode = modes[i];
				m_draft.keyBeamOpacityPercent = i == 0 ? 0 : 100;
				SkinPreset::Activate(m_draft);
				m_focus = 8;
				m_keyboardRegion = false;
			}
			if (once(130 + i, 7.5 + i))
				ScreenCapture::SaveCurrentFrame(U"viewport-beam-{}.png"_fmt(i));
		}
		if (once(141, 13))
		{
			const auto before = m_draft;
			const auto time = m_game->previewTime();
			const auto texture = TextureAsset(U"bt_chip.gif").id();
			adjustValue(4, 100);
			adjustValue(11, 100);
			adjustValue(12, -100);
			adjustValue(13, -100);
			SkinFixture::Check(m_draft.laserWidthPercent == 200 && m_draft.slamThicknessPercent == 200 && m_draft.keyBeamLengthPercent == 25 && m_draft.keyBeamOpacityPercent == 0, U"new setting bounds apply through actual controls");
			SkinFixture::Check(TextureAsset(U"bt_chip.gif").id() == texture && m_game->previewTime() == time, U"numeric settings preserve textures and music clock");
			adjustValue(11, -100);
			adjustValue(12, 100);
			adjustValue(13, 100);
			SkinFixture::Check(m_draft.slamThicknessPercent == 50 && m_draft.keyBeamLengthPercent == 100 && m_draft.keyBeamOpacityPercent == 100, U"new reverse bounds apply");
			m_focus = 14;
			openSkinHelp();
			SkinFixture::Check(m_skinHelp && m_back.backButtonFocused(), U"help opens with BACK focused");
			closeSkinHelp();
			SkinFixture::Check(!m_skinHelp && m_focus == 14 && !m_back.backButtonFocused(), U"help restores its previous selection");
			m_draft = before;
			refreshSkin();
		}
		if (m_fixtureStages.contains(150) && once(140, 14))
		{
			TextWriter{ FsUtils::GetResourcePath(U"viewport-options-passed.txt") }.writeln(U"PASS: group/individual focus, option bounds, depth draft/reset, five beam modes and zero opacity");
			close(false);
		}
		return;
	}
	if (once(0, 2.5))
		ScreenCapture::SaveCurrentFrame(U"preview-default.png");
	if (once(1, 4.0))
		for (int32 i = 0; i < static_cast<int32>(m_entries.size()); ++i)
			if (m_entries[i].folder == U"한글 Partial")
				changeSelection(i);
	if (once(2, 6.0))
		ScreenCapture::SaveCurrentFrame(U"preview-partial.png");
	if (once(3, 7.0))
	{
		m_draft.missing = SkinPreset::MissingMode::Error;
		refreshSkin();
	}
	if (once(4, 9.0))
		ScreenCapture::SaveCurrentFrame(U"preview-error.png");
	if (once(5, 10.0))
	{
		m_draft.missing = SkinPreset::MissingMode::Default;
		refreshSkin();
	}
	if (once(20, 11.0))
	{
		adjustValue(2, -10);
	}
	if (once(21, 11.5))
		ScreenCapture::SaveCurrentFrame(U"viewport-bg1-zero.png");
	if (once(22, 12.0))
	{
		adjustValue(3, -10);
	}
	if (once(23, 12.5))
		ScreenCapture::SaveCurrentFrame(U"viewport-both-zero.png");
	if (once(24, 13.0))
	{
		adjustValue(2, 5);
		adjustValue(3, 5);
	}
	if (once(25, 13.5))
		ScreenCapture::SaveCurrentFrame(U"viewport-background-half.png");
	if (once(26, 14.0))
	{
		adjustValue(2, 5);
		adjustValue(3, 5);
	}
	if (once(6, 16.9))
		ScreenCapture::SaveCurrentFrame(U"preview-before-reset.png");
	if (once(7, 17.25))
		ScreenCapture::SaveCurrentFrame(U"preview-reset-half.png");
	if (once(8, 17.7))
		ScreenCapture::SaveCurrentFrame(U"preview-reset-zero.png");
	if (once(9, 18.3))
		ScreenCapture::SaveCurrentFrame(U"preview-loop.png");
	if (once(10, 25.0))
		ScreenCapture::SaveCurrentFrame(U"preview-second-loop.png");
	if (once(30, 20.0))
	{
		adjustValue(4, -11);
		adjustValue(5, -10);
	}
	if (once(31, 21.0))
		ScreenCapture::SaveCurrentFrame(U"viewport-width-50-note-50.png");
	if (once(32, 22.0))
	{
		m_draft.laserWidthPercent = SkinPreset::kVerticalLaserPercent;
		adjustValue(5, 10);
	}
	if (once(33, 23.0))
		ScreenCapture::SaveCurrentFrame(U"viewport-vertical-note-100.png");
	if (once(34, 24.0))
	{
		adjustValue(4, 11);
		adjustValue(5, 20);
	}
	if (once(35, 25.5))
		ScreenCapture::SaveCurrentFrame(U"viewport-width-125-note-200.png");
	if (once(38, 27))
	{
		adjustValue(4, 100);
		adjustValue(11, 100);
		adjustValue(12, -100);
		adjustValue(13, -5);
	}
	if (once(39, 28))
		ScreenCapture::SaveCurrentFrame(U"viewport-width-200-slam-200.png");
	if (once(40, 30))
	{
		m_draft.laserWidthPercent = 125;
		m_draft.slamThicknessPercent = 100;
		m_draft.keyBeamLengthPercent = 100;
		m_draft.keyBeamOpacityPercent = 100;
		refreshSkin();
	}
	if (once(37, 31.5))
		ScreenCapture::SaveCurrentFrame(U"viewport-curves-125.png");
	if (once(36, 34.0))
	{
		m_draft.background1Brightness = 75;
		m_draft.background2Opacity = 40;
		m_draft.laserWidthPercent = SkinPreset::kVerticalLaserPercent;
		m_draft.noteHeightPercent = 125;
		SkinPreset::Activate(m_draft);
	}
	if (once(11, 38.5))
	{
		m_confirm = true;
		ScreenCapture::SaveCurrentFrame(U"preview-confirm.png");
	}
	if (once(12, 39.0))
		close(ModDiagnostics::Arguments().contains(U"--skin-smoke-save"));
}

void SkinOverlay::draw() const
{
	// Render at the original full logical size, then uniformly scale the complete scene.
	if (m_game)
	{
		Graphics2D::Flush();
		const auto oldCamera = Graphics3D::GetCameraTransform();
		const auto oldEye = Graphics3D::GetEyePosition();
		{
			const ScopedRenderTarget2D target2D{ m_target.clear(Palette::Black) };
			const ScopedRenderTarget3D target3D{ m_target };
			m_game->draw();
			Graphics3D::Flush();
			Graphics2D::Flush();
		}
		Graphics3D::SetCameraTransform(oldCamera, oldEye);
		if (SkinFixture::Smoke())
		{
			static int renderedFrames = 0;
			if (++renderedFrames == 40)
			{
				Image source;
				m_target.readAsImage(source);
				source.save(FsUtils::GetResourcePath(U"viewport-offscreen-native.png"));
				m_game->draw();
				Graphics3D::Flush();
				Graphics2D::Flush();
				ScreenCapture::SaveCurrentFrame(U"viewport-direct-native.png");
				m_fixtureStages.insert(150);
				return;
			}
		}
	}
	const double u = Unit(), leftWidth = Scene::Width() * 2.0 / 3.0;
	Scene::Rect().draw(ColorF{ 0.0, 0.7 });
	auto heading = ModMenuStyle::TitlePosition();
	ModMenuStyle::Title(U"VIEWPORT CUSTOM", heading, Scene::Width() * .48);
	const auto help = SkinHelpRect();
	help.draw(ColorF{ 0, .50 });
	if (m_focus == 14)
		help.drawFrame(Max(1.0, u), Palette::White);
	ModMenuStyle::Hover(help, !m_skinHelp && !m_confirm && !m_depthDialog);
	ModMenuStyle::Text(I18n::Get(I18n::Mod::SkinHelp), help, 18 * u);
	const auto policy = PolicyRect();
	if (m_keyboardRegion && IsOptionField(m_focus))
		OptionsRect().drawFrame(1 * u, ColorF{ 1.0, .75 });

	for (const int32 field : NumericFields)
	{
		const auto row = SettingRect(field);
		if (m_focus == field)
			row.drawFrame(1 * u, ColorF{ 1.0, 0.65 });
		ModMenuStyle::Hover(row, !m_skinHelp && !m_confirm && !m_depthDialog);
		const auto [title, value] = SplitSettingText(SettingText(field, m_draft));
		DrawSettingText(SettingLayout(field), title, value, 17 * u);
		for (int32 button = 0; button < 2; ++button)
		{
			const auto rect = AdjustRect(field, button == 1);
			rect.draw(ColorF{ 1.0, 0.1 });
			ModMenuStyle::Hover(rect, !m_skinHelp && !m_confirm && !m_depthDialog);
			AdjustSymbol(rect, button == 1);
		}
	}
	for (const int32 field : ChoiceFields())
	{
		const auto rect = ChoiceRow(field);
		if (m_focus == field)
			rect.drawFrame(1 * u, ColorF{ 1.0, .65 });
		ModMenuStyle::Hover(rect, !m_skinHelp && !m_confirm && !m_depthDialog);
		const auto choice = Choice(field, m_draft, m_depthDraft.backgroundDepthEnabled);
		DrawSettingText(SettingLayout(field), choice.title, choice.value, 17 * u);
		for (const bool right : { false, true })
		{
			if (!ChoiceArrowEnabled(choice, right))
				continue;
			const auto button = ChoiceArrow(field, choice, right);
			button.draw(ColorF{ 1.0, .1 });
			ModMenuStyle::Hover(button, !m_skinHelp && !m_confirm && !m_depthDialog);
			ModMenuStyle::Text(right ? U"▶" : U"◀", button, 17 * u);
		}
	}
	const auto depthPlus = DepthPlusRect();
	depthPlus.draw(ColorF{ 1.0, .1 });
	if (m_focus == 9)
		depthPlus.drawFrame(1 * u, Palette::White);
	ModMenuStyle::Hover(depthPlus, Portrait() && !m_skinHelp && !m_confirm && !m_depthDialog);
	AdjustSymbol(depthPlus, true);
	const auto preview = PreviewRect(m_previewSize);
	const Vec2 previewSize = preview.size, previewPos = preview.pos;
	const double scale = preview.w / m_previewSize.x;
	RectF{ previewPos, previewSize }.draw(Palette::Black).drawFrame(1 * u, ColorF{ 0.45 });
	if (m_game)
		m_target.scaled(scale).draw(previewPos);
	const auto previewBga = PreviewBgaControlRect();
	previewBga.draw(ColorF{ 0.0, 0.7 });
	if (previewBgaBlinking())
	{
		const double phase = (previewBgaNow() - m_previewBgaFeedbackStart) * Math::TwoPi * 2.0;
		previewBga.draw(ColorF{ 1.0, 0.10 + 0.15 * (0.5 + 0.5 * std::cos(phase)) });
	}
	if (m_focus == 16)
		previewBga.drawFrame(Max(1.0, u), Palette::White);
	ModMenuStyle::Hover(previewBga, !m_skinHelp && !m_confirm && !m_depthDialog);
	const RectF box{ previewBga.x + 6 * u, previewBga.center().y - 8 * u, 16 * u, 16 * u };
	box.drawFrame(Max(1.0, u), Palette::White);
	if (previewBgaChecked())
	{
		const Vec2 a{ box.x + 3 * u, box.y + 8 * u }, b{ box.x + 7 * u, box.y + 12 * u }, c{ box.x + 13 * u, box.y + 4 * u };
		Line{ a, b }.draw(Max(1.0, 2 * u), Palette::White);
		Line{ b, c }.draw(Max(1.0, 2 * u), Palette::White);
	}
	ModMenuStyle::Text(I18n::Get(I18n::Mod::PreviewMovieLabel), RectF{ box.rightX() + 6 * u, previewBga.y, previewBga.w - 34 * u, previewBga.h }, 17 * u);
	Line{ leftWidth, Portrait() ? PresetPanel().y : 76 * u, leftWidth, Portrait() ? PresetPanel().br().y : Scene::Height() - 70 * u }.draw(1 * u, ColorF{ 1.0, 0.2 });
	if (m_focus == 0)
	{
		PresetPanel().drawFrame(Portrait() ? PortraitScale() : 2 * u, Palette::White);
		const auto panel = PresetPanel();
		RectF{ panel.x + 2 * u, panel.y + 2 * u, panel.w - 4 * u, 40 * u }.draw(ColorF{ 1.0, 0.12 });
	}
	Label(U"SKIN PRESET", 23 * u, { leftWidth + 24 * u, Portrait() ? 104 * PortraitScale() + ContentOffset() : 112 * u });
	const RectF listArea = PresetList();
	{
		struct RestoreScissor
		{
			Rect old = Graphics2D::GetScissorRect();
			~RestoreScissor()
			{
				Graphics2D::SetScissorRect(old);
			}
		} restoreScissor;
		const ScopedRenderStates2D raster{ RasterizerState::SolidCullNoneScissor };
		Graphics2D::SetScissorRect(listArea.asRect());
		const RectF selectedRow = PresetRow();
		selectedRow.draw(ColorF{ 1.0, m_focus == 0 ? 0.23 : 0.13 });
		if (m_focus == 0)
			selectedRow.drawFrame(1 * u, ColorF{ 1.0, 0.8 });
		for (int32 i = 0; i < static_cast<int32>(m_entries.size()); ++i)
		{
			const double y = ListCenterY() + (i - m_scroll) * 52 * u;
			if (y < listArea.y + 24 * u || y > listArea.br().y - 24 * u)
				continue;
			ModMenuStyle::Hover(PresetRow(i - m_scroll), !m_skinHelp && !m_confirm && !m_depthDialog);
			// Keep full folder names, shrink long names to the available width.
			const auto text = AssetManagement::SystemFont()(m_entries[i].folder);
			const double size = Min(24 * u, (listArea.w - 32 * u) / Max(1.0, text.region(1.0).w));
			Label(m_entries[i].folder, size, Vec2{ leftWidth + 32 * u, y - 14 * u });
		}
	}
	if (!m_entries.isEmpty())
	{
		const auto& entry = m_entries[m_index];
		// Reserve a dedicated author row and three description rows above the hint.
		const Vec2 detailsPos{ 24 * u, previewPos.y + previewSize.y + 8 * u };
		const double detailsSize = (Portrait() ? 17 : 14) * u;
		const double detailsStep = (Portrait() ? 20 : 16) * u;
		FitLabel(String{ I18n::Get(I18n::Mod::AuthorLabel) } + entry.author, detailsSize, detailsPos, leftWidth - 48 * u);
		// Skin-authored metadata is language-independent; only the Author label is localized.
		const auto lines = entry.description.split(U'\n');
		for (size_t line = 0; line < Min(size_t{ 3 }, lines.size()); ++line)
			FitLabel(lines[line], detailsSize, detailsPos + Vec2{ 0, (line + 1) * detailsStep }, leftWidth - 48 * u);
	}
	m_back.draw();
	ModMenuStyle::Footer(U"↑↓: {}   ←→ / LASER: {}"_fmt(I18n::Get(I18n::Mod::ItemSelect), I18n::Get(I18n::Mod::ValueAdjust)), U"TAB / FX + LASER: {}   START: {}   BACK: {}"_fmt(I18n::Get(I18n::Mod::GroupItemMove), I18n::Get(I18n::Mod::Enter), I18n::Get(I18n::Mod::Close)));
	if (!m_error.isEmpty())
		AssetManagement::SystemFont()(m_error).draw(16 * u, RectF{ 24 * u, Portrait() ? 1107 * PortraitScale() : 160 * u, leftWidth - 48 * u, 25 * u }, Palette::Orange);
	if (m_skinHelp)
	{
		Scene::Rect().draw(ColorF{ 0, .70 });
		const RectF body{ Scene::Width() * .10, Scene::Height() * .28, Scene::Width() * .80, Scene::Height() * .50 };
		ModMenuStyle::Text(I18n::Get(I18n::Mod::SkinHelp), RectF{ body.x, body.y - 48 * u, body.w, 36 * u }, 26 * u);
		AssetManagement::SystemFont()(I18n::Get(I18n::Mod::SkinHelpText)).draw(TextStyle::Outline(0, .12, ColorF{ 0, .9 }), 20 * u, body, Palette::White);
		m_back.draw();
		return;
	}
	if (m_depthDialog)
	{
		drawDepthDialog();
		m_back.draw();
		return;
	}
	if (m_confirm)
	{
		ModMenuStyle::Dialog(I18n::Get(I18n::Mod::SaveQuestion), { U"YES", U"NO" }, m_yes ? 0 : 1);
		m_back.draw();
	}
}

bool SkinOverlay::PaletteClicked()
{
	return Click(PaletteRect());
}

void SkinOverlay::DrawPalette(bool focused)
{
	const auto rect = PaletteRect();
	const double u = Unit();
	const Vec2 c = rect.center();
	if (focused || (InputUtils::IsUIMouseInputEnabled() && rect.mouseOver()))
		rect.rounded(9 * u).draw(ColorF{ 0.0, 0.35 }).drawFrame(1 * u, Palette::White);
	// Shared UI icon stays available independently of the selected skin.
	static const Texture icon{ FsUtils::GetResourcePath(U"ui/custom_icon.png") };
	const double iconScale = 48 * u / Max(icon.width(), icon.height());
	icon.scaled(iconScale).drawAt(c);
}
