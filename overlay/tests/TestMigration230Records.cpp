#include <catch2/catch.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "IR/IRHash.hpp"
#include "kson/IO/KshIO.hpp"
#include "kson/IO/KsonIO.hpp"

namespace
{
	class IrFixture
	{
	private:
		std::filesystem::path m_directory;
		std::vector<std::filesystem::path> m_paths;

	public:
		IrFixture()
			: m_directory(std::filesystem::temp_directory_path() /
				("ksm_migration230_ir_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
		{
			REQUIRE(std::filesystem::create_directory(m_directory));
		}

		~IrFixture()
		{
			std::error_code error;
			for (const auto& path : m_paths)
			{
				std::filesystem::remove(path, error);
			}
			std::filesystem::remove(m_directory, error);
		}

		FilePath write(std::string_view content, bool kson = false)
		{
			const auto path = m_directory / (kson ? u8"譜面_스코어.kson" : u8"譜面_스코어.ksh");
			std::ofstream output(path, std::ios::binary | std::ios::trunc);
			REQUIRE(output.is_open());
			output.write(content.data(), static_cast<std::streamsize>(content.size()));
			output.close();
			REQUIRE(output.good());
			m_paths.push_back(path);
			const auto bytes = path.u8string();
			return Unicode::FromUTF8(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
		}

		String hash(std::string_view content)
		{
			return IRHash::Calculate(write(content));
		}
	};

	const std::string kIrHeader = "title=Migration IR\nt=120\nver=171\n";
	const std::string kIrNotes = "--\n1000|00|--\n0000|10|--\n--\n";
}

TEST_CASE("Native IR keeps cosmetic movie and layer edits out of chart identity", "[Migration230][IR]")
{
	IrFixture fixture;
	const auto baseline = fixture.hash(kIrHeader + kIrNotes);
	REQUIRE_FALSE(baseline.isEmpty());
	const std::string cosmetics =
		"v=movie.mp4\nvo=123\nv_loop=1\nv_placement=background\nv_blend_mode=add\n"
		"v_opacity=0.5\nv_scale=1.2\nvx=0.1\nvy=-0.2\nv_rotation=1\n"
		"bg=custom\nlayer=custom\nrotation_deg_layer=42\nrotation_deg_layer_curve=0.2;0.8\n";
	REQUIRE(fixture.hash(kIrHeader + cosmetics + kIrNotes) == baseline);
	REQUIRE(fixture.hash(kIrHeader + kIrNotes + "#define_fx Custom type=Retrigger;waveLength=1/8\n#define_filter Custom type=Peaking\n") == baseline);
	REQUIRE(fixture.hash(std::string("\xEF\xBB\xBF") + kIrHeader + kIrNotes) == baseline);
	REQUIRE(fixture.hash(kIrHeader + "--\n0100|00|--\n0000|10|--\n--\n") != baseline);
}

TEST_CASE("Native IR includes highway and judgment rotations, wipe, and custom camera definitions", "[Migration230][IR]")
{
	IrFixture fixture;
	const auto baseline = fixture.hash(kIrHeader + kIrNotes);
	for (const auto* event : { "rotation_deg_highway=15\n", "rotation_deg_jdgline=-25\n", "highway_wipe=50\n", "cam_play=Orbit;192\n" })
	{
		CAPTURE(event);
		REQUIRE(fixture.hash(kIrHeader + "--\n" + event + "1000|00|--\n0000|10|--\n--\n") != baseline);
	}
	const auto first = fixture.hash(kIrHeader + kIrNotes + "#define_cam Orbit rotation_deg_highway=0:0,192:10\n");
	const auto second = fixture.hash(kIrHeader + kIrNotes + "#define_cam Orbit rotation_deg_highway=0:0,192:20\n");
	REQUIRE(first != baseline);
	REQUIRE(second != first);
}

TEST_CASE("KSON 2.3 camera chart and its canonical KSH produce the same public IR hash", "[Migration230][IR]")
{
	IrFixture fixture;
	std::istringstream source(kIrHeader +
		"--\ncam_play=Orbit;192\nhighway_wipe=50\nrotation_deg_jdgline=-20\n1000|00|--\n--\n"
		"#define_cam Orbit rotation_deg_highway=0:0,192:45;rotation_deg_layer=0:0,192:30\n");
	const auto chart = kson::LoadKshChartData(source);
	REQUIRE(chart.error == kson::ErrorType::None);
	std::ostringstream ksonOutput;
	REQUIRE(kson::SaveKsonChartData(ksonOutput, chart) == kson::ErrorType::None);
	const auto ksonPath = fixture.write(ksonOutput.str(), true);
	std::istringstream roundTripInput(ksonOutput.str());
	const auto roundTrip = kson::LoadKsonChartData(roundTripInput);
	REQUIRE(roundTrip.error == kson::ErrorType::None);
	std::ostringstream kshOutput;
	REQUIRE(kson::SaveKshChartData(kshOutput, roundTrip) == kson::ErrorType::None);
	const auto expected = fixture.hash(kshOutput.str());
	REQUIRE_FALSE(expected.isEmpty());
	REQUIRE(IRHash::Calculate(ksonPath) == expected);
}
