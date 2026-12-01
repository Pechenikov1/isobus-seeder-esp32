#include "bench.hpp"

#include "driver/uart.h"
#include "esp_log.h"

#include <cstdlib>
#include <cstring>

namespace bench
{
	namespace
	{
		constexpr const char *TAG = "bench";

		bool enabled = false;
		bool speedOverride = false;
		float speedKmh = 0.0f;
		bool speedValid = true;
		bool reverse = false;
		bool tcOverride = false;
		bool tcSection[2] = { false, false };
		bool hydSim = false;
		std::uint32_t hydTravelMs = 3000;
		bool simRaised = false;
		bool simLowered = true;
		std::uint32_t liftRunMs = 0;
		std::uint32_t lowerRunMs = 0;
		std::uint32_t lastMs = 0;
		char line[48];
		std::size_t lineLen = 0;
		bool uartReady = false;

		void print_state()
		{
			ESP_LOGI(TAG,
			         "СТЕНД %s | скорост %s%.1f km/h%s | TC %s%d%d | хидравлика %s (%lu ms) горе=%d долу=%d",
			         enabled ? "ВКЛ" : "ИЗКЛ",
			         speedOverride ? "" : "(истинска) ",
			         static_cast<double>(speedKmh),
			         speedOverride ? (speedValid ? (reverse ? " назад" : "") : " НЯМА") : "",
			         tcOverride ? "" : "(истински) ",
			         tcSection[0] ? 1 : 0,
			         tcSection[1] ? 1 : 0,
			         hydSim ? "симулирана" : "истинска",
			         static_cast<unsigned long>(hydTravelMs),
			         simRaised ? 1 : 0,
			         simLowered ? 1 : 0);
		}

		seeder::Command handle(char *cmd)
		{
			while (' ' == *cmd)
			{
				cmd++;
			}
			char *arg = std::strchr(cmd, ' ');
			if (nullptr != arg)
			{
				*arg++ = 0;
				while (' ' == *arg)
				{
					arg++;
				}
			}
			const char *a = (nullptr != arg) ? arg : "";
			seeder::Command result = seeder::Command::None;

			if (0 == std::strcmp(cmd, "bench"))
			{
				enabled = (0 == std::strcmp(a, "on"));
			}
			else if (!enabled)
			{
				ESP_LOGW(TAG, "Първо: bench on");
				return result;
			}
			else if (0 == std::strcmp(cmd, "v"))
			{
				speedOverride = true;
				speedValid = (0 != std::strcmp(a, "-"));
				speedKmh = speedValid ? std::strtof(a, nullptr) : 0.0f;
			}
			else if (0 == std::strcmp(cmd, "rev"))
			{
				reverse = !reverse;
			}
			else if (0 == std::strcmp(cmd, "tc"))
			{
				tcOverride = (0 != std::strcmp(a, "real"));
				if (tcOverride && (std::strlen(a) >= 2))
				{
					tcSection[0] = ('1' == a[0]);
					tcSection[1] = ('1' == a[1]);
				}
			}
			else if (0 == std::strcmp(cmd, "hyd"))
			{
				hydSim = (0 != std::strcmp(a, "real"));
				if (hydSim && (0 != std::atoi(a)))
				{
					hydTravelMs = static_cast<std::uint32_t>(std::atoi(a));
				}
			}
			else if (0 == std::strcmp(cmd, "cmd"))
			{
				if (0 == std::strcmp(a, "lift"))
				{
					result = seeder::Command::Lift;
				}
				else if (0 == std::strcmp(a, "lower"))
				{
					result = seeder::Command::Lower;
				}
				else if (0 == std::strcmp(a, "stop"))
				{
					result = seeder::Command::Stop;
				}
				else if (0 == std::strcmp(a, "mode"))
				{
					result = seeder::Command::ToggleMode;
				}
				else if (0 == std::strcmp(a, "ack"))
				{
					result = seeder::Command::AckAlarms;
				}
			}
			print_state();
			return result;
		}
	} // namespace

	void init()
	{
		// Конзолата вече ползва UART0 за изход; драйверът добавя буфер за приемане
		uartReady = (ESP_OK == uart_driver_install(UART_NUM_0, 256, 0, 0, nullptr, 0));
	}

	seeder::Command poll()
	{
		if (!uartReady)
		{
			return seeder::Command::None;
		}
		std::uint8_t ch = 0;
		while (uart_read_bytes(UART_NUM_0, &ch, 1, 0) > 0)
		{
			if (('\r' == ch) || ('\n' == ch))
			{
				if (0 == lineLen)
				{
					continue;
				}
				line[lineLen] = 0;
				lineLen = 0;
				const seeder::Command c = handle(line);
				if (seeder::Command::None != c)
				{
					return c; // останалото се чете в следващия цикъл
				}
			}
			else if (lineLen < sizeof(line) - 1)
			{
				line[lineLen++] = static_cast<char>(ch);
			}
		}
		return seeder::Command::None;
	}

	bool active()
	{
		return enabled;
	}

	void apply(std::uint32_t nowMs, seeder::Inputs &inputs, seeder::TcInput &tc, const seeder::Outputs &prevOutputs)
	{
		const std::uint32_t dt = (0 == lastMs) ? 0 : (nowMs - lastMs);
		lastMs = nowMs;
		if (!enabled)
		{
			return;
		}
		if (speedOverride)
		{
			inputs.speedKmh = speedKmh;
			inputs.speedValid = speedValid;
			inputs.reverse = reverse;
			inputs.speedSource = seeder::SpeedSource::Mss;
		}
		if (tcOverride)
		{
			tc.connected = true;
			tc.section[0] = tcSection[0];
			tc.section[1] = tcSection[1];
		}
		if (hydSim)
		{
			if (prevOutputs.lift)
			{
				simLowered = false;
				liftRunMs += dt;
				if (liftRunMs >= hydTravelMs)
				{
					if (!simRaised)
					{
						ESP_LOGI(TAG, "сим. хидравлика: ГОРЕ");
					}
					simRaised = true;
				}
			}
			else
			{
				liftRunMs = 0;
			}
			if (prevOutputs.lower)
			{
				simRaised = false;
				lowerRunMs += dt;
				if (lowerRunMs >= hydTravelMs)
				{
					if (!simLowered)
					{
						ESP_LOGI(TAG, "сим. хидравлика: ДОЛУ");
					}
					simLowered = true;
				}
			}
			else
			{
				lowerRunMs = 0;
			}
			inputs.raised = simRaised;
			inputs.lowered = simLowered;
		}
	}
} // namespace bench
