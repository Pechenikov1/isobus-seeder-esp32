// ГЕНЕРИРАН ФАЙЛ – не редактирайте. Източник: tools/gen_pool.py
#pragma once

#include <cstdint>

namespace joystick_ids
{
	constexpr std::uint32_t DESIGN_MASK_PX = 480;
	constexpr std::uint32_t DESIGN_KEY_PX = 80;
	constexpr int BUTTON_COUNT = 10;
	constexpr std::uint16_t WORKING_SET = 0;
	constexpr std::uint16_t MASK_MAIN = 1000;
	constexpr std::uint16_t BOX_FIRST = 4001; ///< кутийка на бутон N = BOX_FIRST + N - 1
	constexpr std::uint16_t VARIANT_TEXT = 4020;
	constexpr std::uint16_t VARIANT_LEN = 24;
	constexpr std::uint16_t AUX_INPUT_FIRST = 5001; ///< AUX-N вход на бутон N = AUX_INPUT_FIRST + N - 1
} // namespace joystick_ids
