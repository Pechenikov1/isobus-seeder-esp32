// Параметри на контролера – една таблица за NVS, VT менюто и тестовете.
// Чист C++ (без ESP-IDF), за да се тества и на компютър.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace seeder
{
	enum class ParamId : std::uint8_t
	{
		WaitAMs = 0, ///< Таймер А: изчакване след изключване на секциите, преди вдигане
		TurnBMs, ///< (не се ползва от 0.4.7 – спускането е по ранното „ВКЛ“ от TC; ключът остава за NVS)
		LiftMaxMs, ///< Таймер за сигурност: вдигане
		LowerMaxMs, ///< Таймер за сигурност: спускане
		WingsMaxMs, ///< Таймер за сигурност: крила (двете посоки)
		LowerDelayMs, ///< минимално време след „спусната“, преди съединителите да могат да се включат
		FanMinRpm, ///< Минимални обороти на вентилатора (0 = без контрол)
		FanPulsesPerRev, ///< Импулси на оборот на датчика на вентилатора
		FanGraceMs, ///< Време след включване на секциите, преди да се следят оборотите
		WingsNeedRaised, ///< 1 = крилата се движат само при напълно вдигната сеялка
		WidthMm, ///< Работна ширина (общо за двете секции)
		OffsetXMm, ///< Разстояние от прикачването до ботушите (назад = отрицателно)
		HopperDelayMs, ///< Закъснение на алармата „празен бункер“
		BlockedDelayMs, ///< Закъснение на алармата „задръстен ботуш“
		Language, ///< 0 = български, 1 = English (VT екранът, след рестарт)
		JoystickMode, ///< 0 = AUX-N (задаване на терминала), 1 = пряк (собствено CAN съобщение от джойстика)
		AutoHydraulics, ///< 1 = автоматично вдигане/спускане на края на нивата (TC); 0 = TC управлява само секциите
		LiftDistanceCm, ///< X: разстояние след изключване на двете секции, преди вдигане (и след Таймер А)
		LowerBeforeCm, ///< Y: сеялката да е долу толкова преди линията за включване
		TcLeadMs, ///< L: изпреварване на TC при включване (обявява се в DDOP като DDI 205)
		TcOffMs, ///< изпреварване на TC при изключване (DDI 206)
		SeedTravelMs, ///< време от включване на съединителя до семето в земята
		LowerTimeMs, ///< начална оценка на времето за спускане (после се учи от датчика)
		StopSpeedKmh10, ///< под тази скорост (x0.1 km/h) тракторът се смята за спрян
		StopWarnS, ///< след толкова секунди спрян трактор при чакаща автоматика – съобщение
		SpeedSource, ///< 0 = авто, 1 = MSS, 2 = GBSD (радар/GPS), 3 = WBSD (колела), 4 = PGN 65256
		Count
	};

	constexpr std::size_t PARAM_COUNT = static_cast<std::size_t>(ParamId::Count);

	struct ParamDef
	{
		const char *nvsKey; ///< ключ в NVS (до 15 знака)
		std::int32_t defaultValue;
		std::int32_t minValue;
		std::int32_t maxValue;
	};

	// Стойностите са в mm, ms, об/мин или брой. Редът трябва да съвпада с ParamId.
	constexpr std::array<ParamDef, PARAM_COUNT> PARAM_DEFS = { {
	  { "t_wait_a", 500, 0, 5000 },
	  { "t_turn_b", 8000, 0, 60000 },
	  { "t_lift_max", 8000, 1000, 60000 },
	  { "t_lower_max", 8000, 1000, 60000 },
	  { "t_wings_max", 15000, 1000, 120000 },
	  { "t_lower_dly", 300, 0, 5000 },
	  { "fan_min_rpm", 1500, 0, 10000 },
	  { "fan_ppr", 1, 1, 100 },
	  { "fan_grace", 5000, 0, 60000 },
	  { "wings_raised", 1, 0, 1 },
	  { "width_mm", 6000, 1000, 20000 },
	  { "offset_x_mm", -1500, -20000, 20000 },
	  { "hopper_dly", 3000, 0, 60000 },
	  { "blocked_dly", 2000, 0, 60000 },
	  { "language", 0, 0, 1 },
	  { "joy_mode", 0, 0, 1 },
	  { "auto_hyd", 0, 0, 1 },
	  { "lift_dist_cm", 250, 0, 3000 },
	  { "lower_bef_cm", 50, 0, 1000 },
	  { "tc_lead_ms", 5000, 500, 15000 },
	  { "tc_off_ms", 300, 0, 5000 },
	  { "seed_trav_ms", 500, 0, 5000 },
	  { "lower_t_ms", 2000, 200, 20000 },
	  { "stop_kmh10", 3, 1, 50 },
	  { "stop_warn_s", 30, 5, 600 },
	  { "speed_src", 0, 0, 4 },
	} };

	class Params
	{
	public:
		Params()
		{
			for (std::size_t i = 0; i < PARAM_COUNT; i++)
			{
				values[i] = PARAM_DEFS[i].defaultValue;
			}
		}

		std::int32_t get(ParamId id) const
		{
			return values[static_cast<std::size_t>(id)];
		}

		/// Задава стойност, ограничена в допустимия диапазон. Връща записаната стойност.
		std::int32_t set(ParamId id, std::int32_t value)
		{
			const auto &def = PARAM_DEFS[static_cast<std::size_t>(id)];
			if (value < def.minValue)
			{
				value = def.minValue;
			}
			if (value > def.maxValue)
			{
				value = def.maxValue;
			}
			values[static_cast<std::size_t>(id)] = value;
			return value;
		}

		std::uint32_t ms(ParamId id) const
		{
			const std::int32_t v = get(id);
			return (v < 0) ? 0u : static_cast<std::uint32_t>(v);
		}

	private:
		std::array<std::int32_t, PARAM_COUNT> values{};
	};
} // namespace seeder
