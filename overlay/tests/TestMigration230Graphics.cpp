#include <catch2/catch.hpp>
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
