// THT платката (ESP32S3_Tractor_Controller rev B) използвана като AUX-N джойстик.
#pragma once

#include "driver/gpio.h"

#include <array>

namespace board
{
	/// IN1..IN10 – през оптрони, активни при 0 (бутонът свързва клемата към маса)
	constexpr std::array<gpio_num_t, 10> BUTTON_PINS = {
		GPIO_NUM_4, ///< IN1  – бутон 1
		GPIO_NUM_5, ///< IN2  – бутон 2
		GPIO_NUM_6, ///< IN3  – бутон 3
		GPIO_NUM_7, ///< IN4  – бутон 4
		GPIO_NUM_15, ///< IN5  – бутон 5
		GPIO_NUM_16, ///< IN6  – бутон 6
		GPIO_NUM_8, ///< IN7  – бутон 7
		GPIO_NUM_9, ///< IN8  – бутон 8
		GPIO_NUM_10, ///< IN9  – бутон 9
		GPIO_NUM_11, ///< IN10 – бутон 10
	};

	/// OUT1..OUT8 – не се ползват от джойстика, държат се изключени
	constexpr std::array<gpio_num_t, 8> OUTPUT_PINS = {
		GPIO_NUM_1, GPIO_NUM_2, GPIO_NUM_42, GPIO_NUM_41, GPIO_NUM_40, GPIO_NUM_39, GPIO_NUM_47, GPIO_NUM_21,
	};

	/// CAN модул SN65HVD230: TX -> GPIO17, RX -> GPIO18
	constexpr gpio_num_t CAN_TX_PIN = GPIO_NUM_17;
	constexpr gpio_num_t CAN_RX_PIN = GPIO_NUM_18;
} // namespace board
