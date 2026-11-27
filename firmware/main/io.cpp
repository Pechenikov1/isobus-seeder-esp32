#include "io.hpp"

#include "board.hpp"

#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "esp_log.h"

#include <array>
#include <atomic>

namespace io
{
	namespace
	{
		constexpr const char *TAG = "io";
		constexpr int DEBOUNCE_SAMPLES = 3; ///< 3 еднакви четения по 20 ms = 60 ms
		constexpr std::uint32_t RPM_WINDOW_MS = 500;

		std::array<bool, board::INPUT_PINS.size()> stableState{};
		std::array<int, board::INPUT_PINS.size()> debounceCount{};

		pcnt_unit_handle_t fanUnit = nullptr;
		std::uint32_t rpmWindowStartMs = 0;
		float fanRpmFiltered = 0.0f;

		std::atomic<std::uint32_t> canFrames{ 0 };
		std::uint32_t lastCanFramesSeen = 0;
		std::uint32_t lastCanActivityMs = 0;

		void set_led(bool on)
		{
			gpio_set_level(board::STATUS_LED_PIN, (on == board::STATUS_LED_ACTIVE_HIGH) ? 1 : 0);
		}

		void init_fan_counter()
		{
			pcnt_unit_config_t unitConfig = {};
			unitConfig.low_limit = -1;
			unitConfig.high_limit = 30000;
			if (ESP_OK != pcnt_new_unit(&unitConfig, &fanUnit))
			{
				ESP_LOGE(TAG, "PCNT: unit");
				fanUnit = nullptr;
				return;
			}

			pcnt_glitch_filter_config_t filterConfig = {};
			filterConfig.max_glitch_ns = 5000; // оптронът е бавен – филтрираме кратки смущения
			pcnt_unit_set_glitch_filter(fanUnit, &filterConfig);

			pcnt_chan_config_t channelConfig = {};
			channelConfig.edge_gpio_num = board::FAN_PULSE_PIN;
			channelConfig.level_gpio_num = -1;
			pcnt_channel_handle_t channel = nullptr;
			if (ESP_OK != pcnt_new_channel(fanUnit, &channelConfig, &channel))
			{
				ESP_LOGE(TAG, "PCNT: channel");
				return;
			}
			// Броим само спадащия фронт (импулсът дърпа входа към маса)
			pcnt_channel_set_edge_action(channel, PCNT_CHANNEL_EDGE_ACTION_HOLD, PCNT_CHANNEL_EDGE_ACTION_INCREASE);
			pcnt_unit_enable(fanUnit);
			pcnt_unit_clear_count(fanUnit);
			pcnt_unit_start(fanUnit);
		}
	} // namespace

	void init()
	{
		// Изходи: първо ниско ниво, после посока – без кратко включване при старт
		std::uint64_t outMask = 0;
		for (gpio_num_t pin : board::OUTPUT_PINS)
		{
			gpio_reset_pin(pin);
			gpio_set_level(pin, 0);
			outMask |= (1ULL << pin);
		}
		gpio_config_t outConfig = {};
		outConfig.pin_bit_mask = outMask;
		outConfig.mode = GPIO_MODE_OUTPUT;
		outConfig.pull_up_en = GPIO_PULLUP_DISABLE;
		outConfig.pull_down_en = GPIO_PULLDOWN_DISABLE;
		outConfig.intr_type = GPIO_INTR_DISABLE;
		gpio_config(&outConfig);
		all_outputs_off();

		// Входове: външни 10k към 3.3V са на платката, вътрешните са само резерв
		std::uint64_t inMask = 0;
		for (gpio_num_t pin : board::INPUT_PINS)
		{
			inMask |= (1ULL << pin);
		}
		gpio_config_t inConfig = {};
		inConfig.pin_bit_mask = inMask;
		inConfig.mode = GPIO_MODE_INPUT;
		inConfig.pull_up_en = GPIO_PULLUP_ENABLE;
		inConfig.pull_down_en = GPIO_PULLDOWN_DISABLE;
		inConfig.intr_type = GPIO_INTR_DISABLE;
		gpio_config(&inConfig);

		gpio_config_t ledConfig = {};
		ledConfig.pin_bit_mask = (1ULL << board::STATUS_LED_PIN);
		ledConfig.mode = GPIO_MODE_OUTPUT;
		gpio_config(&ledConfig);
		set_led(false);

		init_fan_counter();
	}

	seeder::Inputs read_inputs(std::uint32_t nowMs, std::int32_t pulsesPerRev)
	{
		for (std::size_t i = 0; i < board::INPUT_PINS.size(); i++)
		{
			const bool active = (0 == gpio_get_level(board::INPUT_PINS[i]));
			if (active == stableState[i])
			{
				debounceCount[i] = 0;
			}
			else if (++debounceCount[i] >= DEBOUNCE_SAMPLES)
			{
				stableState[i] = active;
				debounceCount[i] = 0;
			}
		}

		const std::uint32_t windowMs = nowMs - rpmWindowStartMs;
		if ((nullptr != fanUnit) && (windowMs >= RPM_WINDOW_MS))
		{
			int pulses = 0;
			pcnt_unit_get_count(fanUnit, &pulses);
			pcnt_unit_clear_count(fanUnit);
			rpmWindowStartMs = nowMs;
			const float ppr = static_cast<float>((pulsesPerRev > 0) ? pulsesPerRev : 1);
			const float rpm = (static_cast<float>(pulses) * 60000.0f) / (static_cast<float>(windowMs) * ppr);
			fanRpmFiltered = (0.0f == fanRpmFiltered) ? rpm : (0.6f * fanRpmFiltered + 0.4f * rpm);
			if (fanRpmFiltered < 1.0f)
			{
				fanRpmFiltered = 0.0f;
			}
		}

		seeder::Inputs in;
		in.raised = stableState[board::IN_RAISED];
		in.lowered = stableState[board::IN_LOWERED];
		in.wingsIn = stableState[board::IN_WINGS_IN];
		in.wingsOut = stableState[board::IN_WINGS_OUT];
		in.hopperEmpty = stableState[board::IN_HOPPER_EMPTY];
		in.blockedLeft = stableState[board::IN_BLOCKED_LEFT];
		in.blockedRight = stableState[board::IN_BLOCKED_RIGHT];
		in.fanRpm = fanRpmFiltered;
		return in;
	}

	bool input_active(int index)
	{
		if ((index < 0) || (index >= static_cast<int>(stableState.size())))
		{
			return false;
		}
		return stableState[index];
	}

	void write_outputs(const seeder::Outputs &out)
	{
		gpio_set_level(board::OUTPUT_PINS[board::OUT_CLUTCH_LEFT], out.clutch[0] ? 1 : 0);
		gpio_set_level(board::OUTPUT_PINS[board::OUT_CLUTCH_RIGHT], out.clutch[1] ? 1 : 0);
		gpio_set_level(board::OUTPUT_PINS[board::OUT_LIFT], out.lift ? 1 : 0);
		gpio_set_level(board::OUTPUT_PINS[board::OUT_LOWER], out.lower ? 1 : 0);
		gpio_set_level(board::OUTPUT_PINS[board::OUT_WINGS_IN], out.wingsIn ? 1 : 0);
		gpio_set_level(board::OUTPUT_PINS[board::OUT_WINGS_OUT], out.wingsOut ? 1 : 0);
		gpio_set_level(board::OUTPUT_PINS[board::OUT_SPARE7], 0);
		gpio_set_level(board::OUTPUT_PINS[board::OUT_SPARE8], 0);
	}

	void all_outputs_off()
	{
		for (gpio_num_t pin : board::OUTPUT_PINS)
		{
			gpio_set_level(pin, 0);
		}
	}

	void note_can_activity()
	{
		canFrames.fetch_add(1, std::memory_order_relaxed);
	}

	void update_led(std::uint32_t nowMs, bool alarmActive)
	{
		const std::uint32_t frames = canFrames.load(std::memory_order_relaxed);
		if (frames != lastCanFramesSeen)
		{
			lastCanFramesSeen = frames;
			lastCanActivityMs = nowMs;
		}

		bool on;
		if ((nowMs - lastCanActivityMs) < 100)
		{
			on = (0 != ((nowMs / 60) & 1)); // трафик – бързо премигване
		}
		else
		{
			const std::uint32_t phase = nowMs % 1000;
			on = (phase < 60) || (alarmActive && (phase >= 200) && (phase < 260));
		}
		set_led(on);
	}
} // namespace io
