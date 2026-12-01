// Тест на декодирането и избора на източник на скорост (на компютър).
#include "speed_select.hpp"

#include <cmath>
#include <cstdio>

static int failures = 0;

#define CHECK(cond)                                                       \
	do                                                                    \
	{                                                                     \
		if (!(cond))                                                      \
		{                                                                 \
			std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++;                                                   \
		}                                                                 \
	} while (0)

static bool near(float a, float b)
{
	return std::fabs(a - b) < 0.05f;
}

int main()
{
	using namespace speed;
	std::printf("decode\n");
	{
		// MSS 8.5 km/h = 2361 mm/s = 0x0939, напред
		const std::uint8_t mss[8] = { 0x39, 0x09, 0, 0, 0, 0, 0xFF, 0x01 | (3 << 2) };
		std::uint16_t raw = 0;
		std::uint8_t dir = 0;
		CHECK(decode(MSS, mss, 8, raw, dir));
		CHECK(raw == 2361);
		CHECK(dir == DIR_FORWARD);
		CHECK(near(to_kmh(MSS, raw), 8.5f));
		CHECK(!decode(MSS, mss, 7, raw, dir));
		// 65256: 12.25 km/h = 3136 / 256 в байтове 3-4
		const std::uint8_t veh[8] = { 0xFF, 0xFF, 0x40, 0x0C, 0xFF, 0xFF, 0xFF, 0xFF };
		CHECK(decode(VEHICLE, veh, 8, raw, dir));
		CHECK(raw == 3136);
		CHECK(dir == DIR_NOT_AVAILABLE);
		CHECK(near(to_kmh(VEHICLE, raw), 12.25f));
	}

	std::printf("select\n");
	std::array<Sample, COUNT> s{};
	CHECK(!select(s, 1000, 0).valid);

	s[WBSD] = { true, 1000, 2500, DIR_FORWARD }; // 9.0 km/h колела
	s[VEHICLE] = { true, 1000, 2560, DIR_NOT_AVAILABLE }; // 10.0 km/h
	Result r = select(s, 1100, 0);
	CHECK(r.valid && (r.source == seeder::SpeedSource::Wbsd) && near(r.kmh, 9.0f));

	s[GBSD] = { true, 1050, 2000, DIR_REVERSE }; // радар: 7.2 km/h назад
	r = select(s, 1100, 0);
	CHECK(r.valid && (r.source == seeder::SpeedSource::Gbsd) && r.reverse && near(r.kmh, 7.2f));

	s[MSS] = { true, 1100, 0xFE00, DIR_FORWARD }; // невалидна стойност – пропуска се
	r = select(s, 1100, 0);
	CHECK(r.source == seeder::SpeedSource::Gbsd);
	s[MSS].raw = 1000;
	r = select(s, 1120, 0);
	CHECK(r.source == seeder::SpeedSource::Mss);

	// MSS спира да идва -> след 500 ms преминава на GBSD (още свеж ли е? 1050 -> 1650 не)
	r = select(s, 1601, 0);
	CHECK(r.source == seeder::SpeedSource::Wbsd || r.source == seeder::SpeedSource::Gbsd || r.source == seeder::SpeedSource::Vehicle65256 || !r.valid);
	s[GBSD].lastMs = 1500;
	r = select(s, 1700, 0);
	CHECK(r.source == seeder::SpeedSource::Gbsd);

	// фиксиран източник: само той
	r = select(s, 1100, 4);
	CHECK(r.valid && (r.source == seeder::SpeedSource::Vehicle65256) && !r.reverse);
	r = select(s, 1700, 4);
	CHECK(!r.valid); // 65256 е остарял

	// съобщение, получено „след“ прочитането на часовника, не е остаряло
	s[MSS].lastMs = 2005;
	r = select(s, 2000, 1);
	CHECK(r.valid && (r.source == seeder::SpeedSource::Mss));

	// посока „грешка“ – не се ползва
	s[MSS].direction = DIR_ERROR;
	CHECK(!select(s, 2000, 1).valid);

	if (0 == failures)
	{
		std::printf("ALL SPEED TESTS PASSED\n");
		return 0;
	}
	std::printf("%d FAILURE(S)\n", failures);
	return 1;
}
