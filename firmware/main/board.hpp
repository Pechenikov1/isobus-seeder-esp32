// Назначение на изводите – платка Tractor_Controller_SMD (ESP32-S3-WROOM-1-N16R8).
// Сменете тук, ако ползвате THT платката или друга разводка.
#pragma once

#include "driver/gpio.h"

#include <array>

namespace board
{
	/// OUT1..OUT8 – гейт драйвери на MOSFET-ите (1 = включен соленоид)
	constexpr std::array<gpio_num_t, 8> OUTPUT_PINS = {
		GPIO_NUM_4, ///< OUT1 – съединител лява секция
		GPIO_NUM_5, ///< OUT2 – съединител дясна секция
		GPIO_NUM_6, ///< OUT3 – вдигане
		GPIO_NUM_7, ///< OUT4 – спускане
		GPIO_NUM_15, ///< OUT5 – крила прибиране (транспорт)
		GPIO_NUM_16, ///< OUT6 – крила разгъване (работа)
		GPIO_NUM_8, ///< OUT7 – резерв
		GPIO_NUM_9, ///< OUT8 – резерв
	};

	/// IN1..IN10 – през оптрони, активни при 0 (входът на платката е свързан към маса)
	constexpr std::array<gpio_num_t, 10> INPUT_PINS = {
		GPIO_NUM_38, ///< IN1 – сеялката е вдигната
		GPIO_NUM_39, ///< IN2 – сеялката е спусната
		GPIO_NUM_40, ///< IN3 – крилата са прибрани
		GPIO_NUM_41, ///< IN4 – крилата са разгънати
		GPIO_NUM_42, ///< IN5 – празен бункер
		GPIO_NUM_2, ///< IN6 – импулси от вентилатора (брояч PCNT)
		GPIO_NUM_1, ///< IN7 – задръстен ботуш ляво
		GPIO_NUM_21, ///< IN8 – задръстен ботуш дясно
		GPIO_NUM_14, ///< IN9 – резерв
		GPIO_NUM_13, ///< IN10 – резерв
	};

	enum InputIndex : int
	{
		IN_RAISED = 0,
		IN_LOWERED = 1,
		IN_WINGS_IN = 2,
		IN_WINGS_OUT = 3,
		IN_HOPPER_EMPTY = 4,
		IN_FAN_PULSES = 5,
		IN_BLOCKED_LEFT = 6,
		IN_BLOCKED_RIGHT = 7,
		IN_SPARE9 = 8,
		IN_SPARE10 = 9,
	};

	enum OutputIndex : int
	{
		OUT_CLUTCH_LEFT = 0,
		OUT_CLUTCH_RIGHT = 1,
		OUT_LIFT = 2,
		OUT_LOWER = 3,
		OUT_WINGS_IN = 4,
		OUT_WINGS_OUT = 5,
		OUT_SPARE7 = 6,
		OUT_SPARE8 = 7,
	};

	constexpr gpio_num_t FAN_PULSE_PIN = GPIO_NUM_2;

	/// CAN (TWAI) към MCP2562: TXD -> GPIO17, RXD -> GPIO18
	constexpr gpio_num_t CAN_TX_PIN = GPIO_NUM_17;
	constexpr gpio_num_t CAN_RX_PIN = GPIO_NUM_18;

	/// Светодиод за състояние / CAN трафик
	constexpr gpio_num_t STATUS_LED_PIN = GPIO_NUM_48;
	constexpr bool STATUS_LED_ACTIVE_HIGH = true;
} // namespace board
