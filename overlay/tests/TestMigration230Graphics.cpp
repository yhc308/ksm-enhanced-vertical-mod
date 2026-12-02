#include <catch2/catch.hpp>
#include <limits>
#include "MusicGame/Graphics/Movie/MovieUtils.hpp"
#include "Vertical/VerticalCameraProfile.hpp"

namespace
{
	BasicCamera3D MovieTestCamera(Size size)
	{
		if (size.y > size.x)
			return Vertical::MakeCamera(size, {});
		const Vec3 eye{ 0.0, 45.0, -366.0 };
		return BasicCamera3D{ size, 45_deg, eye, eye + Vec3{ 0.0, -25.88190451, 96.59258263 } };
	}
}

TEST_CASE("Full-screen movie preserves authored screen-height coordinates in both layouts", "[Migration230][Movie][Geometry]")
{
	using namespace MusicGame::Graphics;
	for (const Size size : std::array<Size, 5>{ { { 640, 480 }, { 1280, 720 }, { 1920, 1080 }, { 720, 1280 }, { 1080, 1920 } } })
	{
		const auto camera = MovieTestCamera(size);
		for (const Size videoSize : std::array<Size, 3>{ { { 1920, 1080 }, { 640, 480 }, { 1080, 1920 } } })
		{
			for (const double scale : { 0.5, 1.0, 1.5 })
			{
				kson::KshMovieInfo movie;
				movie.x = 0.2;
				movie.y = -0.1;
				movie.scale = scale;
				const auto transform = MovieUtils::FullScreenTransform(camera, movie, videoSize, Float3{ 0.0f, -41.0f, 0.0f });
				const auto center = camera.worldToScreenPoint(transform.transformPoint(Float3::Zero()));
				const auto left = camera.worldToScreenPoint(transform.transformPoint(Float3{ -0.5f, 0.0f, 0.0f }));
				const auto right = camera.worldToScreenPoint(transform.transformPoint(Float3{ 0.5f, 0.0f, 0.0f }));
				const auto top = camera.worldToScreenPoint(transform.transformPoint(Float3{ 0.0f, 0.5f, 0.0f }));
				const auto bottom = camera.worldToScreenPoint(transform.transformPoint(Float3{ 0.0f, -0.5f, 0.0f }));
				// The oracle is the authored pixel placement, not another camera-space calculation.
				REQUIRE(center.x == Approx(size.x * 0.5 + size.y * movie.x).margin(0.02));
				REQUIRE(center.y == Approx(size.y * 0.5 + size.y * movie.y).margin(0.02));
				REQUIRE(Abs(right.x - left.x) == Approx(size.y * scale * videoSize.x / videoSize.y).margin(0.02));
				REQUIRE(Abs(bottom.y - top.y) == Approx(size.y * scale).margin(0.02));
				REQUIRE(Abs(right.y - left.y) < 0.02);
				REQUIRE(Abs(top.x - bottom.x) < 0.02);
			}
		}
	}
}

TEST_CASE("Missing movie dimensions keep a finite inert transform", "[Migration230][Movie][Boundary]")
{
	const auto camera = MovieTestCamera({ 720, 1280 });
	const auto transform = MusicGame::Graphics::MovieUtils::FullScreenTransform(camera, {}, Size::Zero(), Float3{ 0.0f, -41.0f, 0.0f });
	REQUIRE(transform == Mat4x4::Identity());
}


TEST_CASE("Lane reference maps the fixed far-edge endpoints, not the judgment line", "[Migration230][Movie][Geometry]")
{
	using namespace MusicGame::Graphics::MovieUtils;
	// Independent analytic projection of the neutral plane and default camera
	// profiles at 720x1280. Scale these pixel observations for the other 16:9
	// portrait resolutions; do not derive the oracle from LaneReferenceLayout.
	const Vec2 nativeLeft{ 304.419984116941, 335.890060340314 };
	const Vec2 nativeRight{ 415.580015883059, 335.890060340314 };
	const Vec2 portraitLeft{ 333.561235067194, 448.0 };
	const Vec2 portraitRight{ 386.438764932806, 448.0 };
	for (const Size size : { Size{ 360, 640 }, Size{ 540, 960 }, Size{ 720, 1280 }, Size{ 900, 1600 }, Size{ 1080, 1920 } })
	{
		CAPTURE(size.x, size.y);
		const auto layout = LaneReferenceLayout(size);
		const double resolutionScale = size.y / 1280.0;
		const Vec2 center{ size.x / 2.0, size.y / 2.0 };
		const double idealScale = (portraitRight.x - portraitLeft.x) / (nativeRight.x - nativeLeft.x);
		const Vec2 idealOffset = (portraitLeft + (Vec2{ 360.0, 640.0 } - nativeLeft) * idealScale - Vec2{ 360.0, 640.0 }) / 1280.0;
		// The independent oracle uses double projection. Siv3D stores view and
		// projection matrices as floats; subtracting the portrait camera's
		// one-unit focus from its eye changes ideal placement by up to 0.007px
		// at 1080x1920. Compare that numerical error in pixels, not a normalized
		// coefficient tolerance whose pixel meaning changes with resolution.
		REQUIRE(Abs(layout.scale - idealScale) * size.y < 0.01);
		REQUIRE((layout.offset - idealOffset).length() * size.y < 0.01);

		// Separately require exact alignment with the actual renderer's far
		// edge. Float rounding must not be compensated by moving that edge.
		const Vec3 eye{ 0.0, 45.0, -366.0 };
		const BasicCamera3D nativeCamera{ size, 45_deg, eye, eye + Vec3{ 0.0, -25.88190451, 96.59258263 } };
		const auto portraitCamera = MovieTestCamera(size);
		const float halfWidth = static_cast<float>(MusicGame::Graphics::kHighwayPlaneSize.x / (2 * Vertical::kHighwayUVScaleX));
		for (const float x : { -halfWidth, halfWidth })
		{
			const Float3 farEdge = Vertical::NeutralFarAnchor() + Float3{ x, 0.0f, 0.0f };
			const Vec2 nativePoint{ nativeCamera.worldToScreenPoint(farEdge).xy() };
			const Vec2 portraitPoint{ portraitCamera.worldToScreenPoint(farEdge).xy() };
			const Vec2 alignedPoint = center + (nativePoint - center) * layout.scale + layout.offset * size.y;
			REQUIRE((alignedPoint - portraitPoint).length() < 0.00001);
		}
		const auto map = [&](Vec2 point)
		{
			return center + (point * resolutionScale - center) * layout.scale + layout.offset * size.y;
		};
		REQUIRE((map(nativeLeft) - portraitLeft * resolutionScale).length() < 0.02);
		REQUIRE((map(nativeRight) - portraitRight * resolutionScale).length() < 0.02);
		// One uniform scale preserves a video's aspect and relative composition.
		const Vec2 origin{ 320.0, 400.0 };
		REQUIRE((map(origin + Vec2{ 20.0, 0.0 }) - map(origin)).length() ==
			Approx((map(origin + Vec2{ 0.0, 20.0 }) - map(origin)).length()).margin(0.00001));
	}
}

TEST_CASE("Lane-reference video preserves authored scale and offset at five portrait resolutions", "[Migration230][Movie][Geometry]")
{
	using namespace MusicGame::Graphics::MovieUtils;
	for (const Size size : { Size{ 360, 640 }, Size{ 540, 960 }, Size{ 720, 1280 }, Size{ 900, 1600 }, Size{ 1080, 1920 } })
	{
		const auto camera = MovieTestCamera(size);
		const auto layout = LaneReferenceLayout(size);
		const double resolutionScale = size.y / 1280.0;
		for (const Size movieSize : { Size{ 1920, 1080 }, Size{ 640, 480 }, Size{ 1080, 1920 } })
		{
			kson::KshMovieInfo movie;
			movie.x = 0.2;
			movie.y = -0.1;
			movie.scale = 0.65;
			const auto transform = FullScreenTransform(camera, movie, movieSize, Float3{ 0, -41, 0 }, layout);
			const auto center = camera.worldToScreenPoint(transform.transformPoint(Float3::Zero()));
			const auto left = camera.worldToScreenPoint(transform.transformPoint(Float3{ -.5f, 0, 0 }));
			const auto right = camera.worldToScreenPoint(transform.transformPoint(Float3{ .5f, 0, 0 }));
			const auto top = camera.worldToScreenPoint(transform.transformPoint(Float3{ 0, .5f, 0 }));
			const auto bottom = camera.worldToScreenPoint(transform.transformPoint(Float3{ 0, -.5f, 0 }));
			REQUIRE(center.x == Approx(481.776212461671 * resolutionScale).margin(0.02));
			REQUIRE(center.y == Approx(531.773443080508 * resolutionScale).margin(0.02));
			REQUIRE(Abs(bottom.y - top.y) == Approx(395.772690500430 * resolutionScale).margin(0.02));
			REQUIRE(Abs(right.x - left.x) == Approx(395.772690500430 * resolutionScale * movieSize.x / movieSize.y).margin(0.02));
			REQUIRE(Abs(top.x - bottom.x) < 0.02);
			REQUIRE(Abs(right.y - left.y) < 0.02);
		}
	}
}

TEST_CASE("Lane-reference placement stays fixed when the rendering camera changes", "[Migration230][Movie][Geometry]")
{
	using namespace MusicGame::Graphics::MovieUtils;
	const Size size{ 720, 1280 };
	const auto layout = LaneReferenceLayout(size);
	Vertical::LayoutSettings alternative;
	alternative.laneTopY = 0.25;
	alternative.judgmentLineY = 0.85;
	alternative.laneWidth = 0.8;
	const auto alternateCamera = Vertical::MakeCamera(size, alternative);
	for (const auto& camera : { MovieTestCamera(size), alternateCamera })
	{
		const auto transform = FullScreenTransform(camera, {}, Size{ 640, 480 }, Float3{ 0, -41, 0 }, layout);
		const auto center = camera.worldToScreenPoint(transform.transformPoint(Float3::Zero()));
		const auto top = camera.worldToScreenPoint(transform.transformPoint(Float3{ 0, .5f, 0 }));
		const auto bottom = camera.worldToScreenPoint(transform.transformPoint(Float3{ 0, -.5f, 0 }));
		REQUIRE(center.x == Approx(360.0).margin(0.02));
		REQUIRE(center.y == Approx(592.661549311343).margin(0.02));
		REQUIRE(Abs(bottom.y - top.y) == Approx(608.881062308354).margin(0.02));
	}
}

TEST_CASE("Fill-screen identity and invalid layout inputs preserve finite native placement", "[Migration230][Movie][Boundary]")
{
	using namespace MusicGame::Graphics::MovieUtils;
	for (const Size size : { Size{ 0, 0 }, Size{ 0, 1280 }, Size{ -1, 1280 }, Size{ 720, -1 }, Size{ 640, 480 }, Size{ 1280, 720 }, Size{ 1920, 1080 } })
	{
		const auto layout = LaneReferenceLayout(size);
		REQUIRE(layout.scale == 1.0);
		REQUIRE(layout.offset.x == 0.0);
		REQUIRE(layout.offset.y == 0.0);
	}
	const auto camera = MovieTestCamera({ 720, 1280 });
	kson::KshMovieInfo movie;
	movie.x = .1;
	movie.y = -.2;
	movie.scale = .75;
	const auto native = FullScreenTransform(camera, movie, { 640, 480 }, Float3{ 0, -41, 0 });
	REQUIRE(FullScreenTransform(camera, movie, { 640, 480 }, Float3{ 0, -41, 0 }, ScreenLayout{}) == native);
	for (const ScreenLayout layout : {
		ScreenLayout{ 0.0, {} }, ScreenLayout{ -1.0, {} },
		ScreenLayout{ std::numeric_limits<double>::infinity(), {} },
		ScreenLayout{ 1.0, Vec2{ std::numeric_limits<double>::quiet_NaN(), 0.0 } } })
	{
		REQUIRE(FullScreenTransform(camera, movie, { 640, 480 }, Float3{ 0, -41, 0 }, layout) == native);
	}
}


TEST_CASE("Lane-reference movie maps native rotating corners and pivot through one screen similarity", "[Migration230][Movie][Geometry]")
{
	using namespace MusicGame::Graphics;
	using namespace MusicGame::Graphics::MovieUtils;
	constexpr double scale = 0.4756883299284;
	constexpr double offsetY = -0.0369831646005;
	const Float3 nativePivot{ 0, -41, 0 };
	const std::array<Float3, 5> corners{{ { -.5f, -.5f, 0 }, { .5f, -.5f, 0 }, { .5f, .5f, 0 }, { -.5f, .5f, 0 }, { 0, 0, 0 } }};
	for (const Size size : { Size{ 360, 640 }, Size{ 540, 960 }, Size{ 720, 1280 }, Size{ 900, 1600 }, Size{ 1080, 1920 } })
	{
		CAPTURE(size.x, size.y);
		const Vec3 eye{ 0, 45, -366 };
		const BasicCamera3D nativeCamera{ size, 45_deg, eye, eye + Vec3{ 0, -25.88190451, 96.59258263 } };
		const auto portraitCamera = MovieTestCamera(size);
		kson::KshMovieInfo movie;
		movie.x = 0.2;
		movie.y = -0.1;
		movie.scale = 0.65;
		const auto nativeBillboard = FullScreenTransform(nativeCamera, movie, { 1920, 1080 }, nativePivot);
		const auto mapped = LaneReferenceMovieTransform(portraitCamera, movie, { 1920, 1080 }, nativePivot);
		const Vec2 screenCenter{ size.x / 2.0, size.y / 2.0 };
		const auto expected = [&](Float3 worldPoint)
		{
			const Vec2 nativeScreen{ nativeCamera.worldToScreenPoint(worldPoint).xy() };
			return screenCenter + (nativeScreen - screenCenter) * scale + Vec2{ 0, size.y * offsetY };
		};
		const auto localPivot = nativeBillboard.inverse().transformPoint(nativePivot);
		const auto expectedPivot = expected(nativePivot);
		REQUIRE(expectedPivot.y == Approx(569.859930182503 * size.y / 1280.0).margin(0.02));
		// Native world-Z rotation changes perspective as well as the orbit.
		// Compare projected native corners, not a second implementation of the
		// camera-space shear that the migration uses to obtain those pixels.
		for (const double angle : { -30_deg, -15_deg, 0.0, 15_deg, 90_deg, 180_deg, 270_deg })
		{
			CAPTURE(angle);
			const auto nativeRotated = nativeBillboard * TiltTransformMatrix(angle, nativePivot);
			const auto portraitRotated = mapped.rotated(angle);
			for (const auto corner : corners)
			{
				const auto wanted = expected(nativeRotated.transformPoint(corner));
				const Vec2 actual{ portraitCamera.worldToScreenPoint(portraitRotated.transformPoint(corner)).xy() };
				REQUIRE((actual - wanted).length() < 0.035);
			}
			const Vec2 actualPivot{ portraitCamera.worldToScreenPoint(portraitRotated.transformPoint(localPivot)).xy() };
			REQUIRE((actualPivot - expectedPivot).length() < 0.035);
		}
		const auto neutral = FullScreenTransform(portraitCamera, movie, { 1920, 1080 }, nativePivot, LaneReferenceLayout(size));
		for (const auto corner : corners)
		{
			const auto a = portraitCamera.worldToScreenPoint(neutral.transformPoint(corner));
			const auto b = portraitCamera.worldToScreenPoint(mapped.rotated(0).transformPoint(corner));
			REQUIRE((a.xy() - b.xy()).length() < 0.035);
		}
		REQUIRE(mapped.rotated(std::numeric_limits<double>::quiet_NaN()) == mapped.rotated(0));
	}
}

TEST_CASE("Invalid lane-reference movie geometry is inert", "[Migration230][Movie][Boundary]")
{
	using namespace MusicGame::Graphics::MovieUtils;
	const auto camera = MovieTestCamera({ 720, 1280 });
	const auto empty = LaneReferenceMovieTransform(camera, {}, { 0, 0 }, Float3{ 0, -41, 0 });
	REQUIRE(empty.rotated(90_deg) == Mat4x4::Identity());
	kson::KshMovieInfo movie;
	movie.x = std::numeric_limits<double>::infinity();
	const auto invalid = LaneReferenceMovieTransform(camera, movie, { 640, 480 }, Float3{ 0, -41, 0 });
	REQUIRE(invalid.rotated(-30_deg) == Mat4x4::Identity());
}

TEST_CASE("User movie opacity composes with authored alpha without overriding it", "[Migration230][Movie][Opacity]")
{
	using MusicGame::Graphics::MovieUtils::ApplyUserOpacity;
	// A chart's 60% fade remains 60% at the default setting, and becomes
	// 30% at user 50%. Native authored visibility is never replaced by 50%.
	REQUIRE(ApplyUserOpacity(0.6, 100) == Approx(0.6));
	REQUIRE(ApplyUserOpacity(0.6, 50) == Approx(0.3));
	REQUIRE(ApplyUserOpacity(0.6, 0) == 0.0);
	REQUIRE(ApplyUserOpacity(0.0, 100) == 0.0);
	REQUIRE(ApplyUserOpacity(1.0, 100) == 1.0);
	// The panel uses native alpha 1 for its video and black base. The same
	// factor also scales its 96/255 frame alpha; no visible frame at zero.
	REQUIRE(ApplyUserOpacity(1.0, 30) == Approx(0.3));
	REQUIRE(ApplyUserOpacity(96.0 / 255.0, 30) == Approx(28.8 / 255.0));
	REQUIRE(ApplyUserOpacity(96.0 / 255.0, 0) == 0.0);
	REQUIRE(ApplyUserOpacity(-0.1, 50) == 0.0);
	REQUIRE(ApplyUserOpacity(1.5, 50) == Approx(0.5));
	REQUIRE(ApplyUserOpacity(0.6, -10) == 0.0);
	REQUIRE(ApplyUserOpacity(0.6, 110) == Approx(0.6));
	REQUIRE(ApplyUserOpacity(std::numeric_limits<double>::quiet_NaN(), 50) == 0.0);
	REQUIRE(ApplyUserOpacity(std::numeric_limits<double>::infinity(), 50) == 0.0);
}
