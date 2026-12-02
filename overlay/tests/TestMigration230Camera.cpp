#include <catch2/catch.hpp>
#include <sstream>
#include "kson/IO/KshIO.hpp"
#include "MusicGame/Camera/CameraMath.hpp"
#include "MusicGame/Camera/CamPattern/CamPatternMain.hpp"

namespace
{
	using namespace MusicGame::Camera;

	kson::ChartData ParseCameraChart(std::string_view body, std::string_view definitions = {}, int version = 171)
	{
		std::istringstream stream("title=Migration camera\nt=120\nver=" + std::to_string(version) + "\n--\n" + std::string(body) + "--\n" + std::string(definitions));
		const auto chart = kson::LoadKshChartData(stream);
		REQUIRE(chart.error == kson::ErrorType::None);
		return chart;
	}

	CamStatus PatternAt(const CamPatternMain& pattern, kson::Pulse pulse)
	{
		CamStatus status;
		pattern.applyToCamStatus(status, pulse);
		return status;
	}

	void RequireSameCamera(const CamStatus& actual, const CamStatus& expected)
	{
		REQUIRE(actual.zoomTop == Approx(expected.zoomTop));
		REQUIRE(actual.zoomBottom == Approx(expected.zoomBottom));
		REQUIRE(actual.shiftX == Approx(expected.shiftX));
		REQUIRE(actual.rotationDeg == Approx(expected.rotationDeg));
		REQUIRE(actual.rotationDegHighway == Approx(expected.rotationDegHighway));
		REQUIRE(actual.rotationDegJdgline == Approx(expected.rotationDegJdgline));
		REQUIRE(actual.rotationDegLayer == Approx(expected.rotationDegLayer));
		REQUIRE(actual.spinDegForLayer == Approx(expected.spinDegForLayer));
		REQUIRE(actual.centerSplit == Approx(expected.centerSplit));
		REQUIRE(actual.highwayWipe == Approx(expected.highwayWipe));
	}
}

TEST_CASE("Parsed 2.3 camera graphs and custom pulse patterns retain independent axes", "[Migration230][Camera]")
{
	const auto chart = ParseCameraChart(
		"rotation_deg=7\nrotation_deg_highway=10\nrotation_deg_jdgline=-20\nrotation_deg_layer=30\nhighway_wipe=40\n"
		"zoom_top=12\nzoom_bottom=-30\nzoom_side=6\ncenter_split=8\ncam_play=Orbit;192;2\n0000|00|--\n",
		"#define_cam Orbit zoom_top=0:0,192:100;zoom_bottom=0:0,192:20;zoom_side=0:0,192:60;rotation_deg=0:0,192:5;rotation_deg_highway=0:0,192:15;rotation_deg_jdgline=0:0,192:-25;rotation_deg_layer=0:0,192:35;center_split=0:0,192:12;highway_wipe=0:0,192:30\n");
	const kson::Pulse halfway = kson::kResolution * 2;
	for (const bool inverted : { false, true })
	{
		CAPTURE(inverted);
		CamSystem camera(chart);
		camera.update(chart, halfway);
		CamStatus status = camera.status();
		CamPatternMain pattern(chart, inverted);
		pattern.applyToCamStatus(status, halfway);
		const double sign = inverted ? -1.0 : 1.0;
		REQUIRE(status.zoomTop == Approx(112.0));
		REQUIRE(status.zoomBottom == Approx(-10.0));
		REQUIRE(status.shiftX == Approx(1.0 + sign * 10.0));
		REQUIRE(status.rotationDeg == Approx(7.0 + sign * 5.0));
		REQUIRE(status.rotationDegHighway == Approx(10.0 + sign * 15.0));
		REQUIRE(status.rotationDegJdgline == Approx(-20.0 - sign * 25.0));
		REQUIRE(status.rotationDegLayer == Approx(30.0 + sign * 35.0));
		REQUIRE(status.spinDegForLayer == Approx(0.0));
		REQUIRE(status.centerSplit == Approx(20.0));
		REQUIRE(status.highwayWipe == Approx(70.0));
		REQUIRE(HighwayWipeRate(status.highwayWipe) == Approx(0.7));
		REQUIRE_FALSE(status.useLegacyZoomTop);
		const auto beforeReset = PatternAt(pattern, halfway);
		pattern.reset();
		RequireSameCamera(PatternAt(pattern, halfway), beforeReset);
		RequireSameCamera(PatternAt(pattern, kson::kResolution4), CamStatus{});
	}
	REQUIRE(HighwayWipeRate(-50.0) == Approx(0.5));
	REQUIRE(HighwayWipeRate(150.0) == Approx(1.0));
}

TEST_CASE("Parsed custom slam direction and chart inversion have distinct semantics", "[Migration230][Camera]")
{
	for (const bool flipByDirection : { false, true })
	{
		const auto chart = ParseCameraChart("cam_slam_l=Orbit;192\n0000|00|--\n",
			std::string("#define_cam Orbit zoom_side=0:0,192:60;rotation_deg_highway=0:0,192:40;rotation_deg_jdgline=0:0,192:-20;rotation_deg_layer=0:0,192:80;highway_wipe=0:0,192:50;slam_shake=0;flip_by_direction=") + (flipByDirection ? "1\n" : "0\n"));
		for (const bool inverted : { false, true })
		{
			CAPTURE(flipByDirection, inverted);
			CamPatternMain pattern(chart, inverted);
			REQUIRE(pattern.hasCustomEventWithoutSlamShake(0, -1));
			REQUIRE_FALSE(pattern.hasCustomEventWithoutSlamShake(0, 1));
			pattern.onLaserSlamJudged(0, -1, 0);
			const auto status = PatternAt(pattern, kson::kResolution * 2);
			const double sign = flipByDirection || inverted ? -1.0 : 1.0;
			REQUIRE(status.shiftX == Approx(sign * 5.0));
			REQUIRE(status.rotationDegHighway == Approx(sign * 20.0));
			REQUIRE(status.rotationDegJdgline == Approx(sign * -10.0));
			REQUIRE(status.rotationDegLayer == Approx(sign * 40.0));
			REQUIRE(status.highwayWipe == Approx(25.0));
			pattern.reset();
			RequireSameCamera(PatternAt(pattern, kson::kResolution * 2), CamStatus{});
			pattern.onLaserSlamJudged(0, -1, 0);
			RequireSameCamera(PatternAt(pattern, kson::kResolution * 2), status);
		}
	}
}

TEST_CASE("Spin count and half-spin angle affect highway without scaling independent layer spin", "[Migration230][Camera]")
{
	for (const auto& markers : { std::pair{ "@(192;1", "@(192;2" }, std::pair{ "@<192;60", "@<192;120" } })
	{
		CAPTURE(markers.first, markers.second);
		const auto first = ParseCameraChart(std::string("0000|00|--") + markers.first + "\n");
		const auto second = ParseCameraChart(std::string("0000|00|--") + markers.second + "\n");
		CamPatternMain firstPattern(first, false);
		CamPatternMain secondPattern(second, false);
		firstPattern.onLaserSlamJudged(0, -1, 0);
		secondPattern.onLaserSlamJudged(0, -1, 0);
		const auto a = PatternAt(firstPattern, kson::kResolution);
		const auto b = PatternAt(secondPattern, kson::kResolution);
		REQUIRE(std::abs(a.rotationDegHighway) > 1.0);
		REQUIRE(b.rotationDegHighway == Approx(a.rotationDegHighway * 2.0));
		REQUIRE(b.rotationDegJdgline == Approx(a.rotationDegJdgline));
		REQUIRE(b.spinDegForLayer == Approx(a.spinDegForLayer));
		REQUIRE(b.rotationDegLayer == Approx(0.0));
	}
}

TEST_CASE("Settings loop reset removes stale camera invocations and permits the same slam again", "[Migration230][Camera]")
{
	for (const auto* marker : { "@(192;2", "@<192;90", "S<192;250;3;2" })
	{
		CAPTURE(marker);
		const auto chart = ParseCameraChart(std::string("0000|00|--") + marker + "\n");
		CamPatternMain pattern(chart, false);
		const kson::Pulse invocation = kson::kResolution;
		const kson::Pulse sample = invocation + kson::kResolution;
		pattern.onLaserSlamJudged(0, -1, invocation);
		const auto first = PatternAt(pattern, sample);
		REQUIRE(std::abs(first.rotationDegHighway) + std::abs(first.shiftX) > 0.1);
		// Duplicate judgment in the same loop must not restart the effect.
		pattern.onLaserSlamJudged(0, -1, sample);
		RequireSameCamera(PatternAt(pattern, sample), first);
		pattern.reset();
		RequireSameCamera(PatternAt(pattern, sample), CamStatus{});
		pattern.onLaserSlamJudged(0, -1, invocation);
		RequireSameCamera(PatternAt(pattern, sample), first);
	}
}

TEST_CASE("Legacy zoom remains in authored units until patterns have been added", "[Migration230][Camera]")
{
	for (const int version : { 166, 171 })
	{
		const auto chart = ParseCameraChart("cam_play=Zoom;192\n0000|00|--\n",
			"#define_cam Zoom zoom_top=0:75,192:75\n", version);
		CamSystem camera(chart);
		camera.update(chart, kson::kResolution);
		CamStatus status = camera.status();
		CamPatternMain pattern(chart, false);
		pattern.applyToCamStatus(status, kson::kResolution);
		REQUIRE(status.zoomTop == Approx(75.0));
		REQUIRE(status.useLegacyZoomTop == (version < 167));
		REQUIRE(status.useLegacyJdgScale == (version < 167));
		REQUIRE(ScaledLegacyZoomTop(status.zoomTop) == Approx(1.0));
	}
	REQUIRE(ScaledLegacyZoomTop(-75.0) == Approx(-0.4));
}
