// Светодиод за състояние (D6 на платката AUX-N WROOM-1). Чист C++ – тества се на компютър.
#pragma once

#include <cstdint>

namespace status_led
{
	enum class State
	{
		CanFault, ///< няма CAN връзка: мига бързо
		Searching, ///< CAN работи, терминалът още не е свързан: мига бавно
		Connected ///< терминалът е свързан: свети постоянно
	};

	constexpr std::uint32_t FAST_HALF_PERIOD_MS = 100;
	constexpr std::uint32_t SLOW_HALF_PERIOD_MS = 500;

	constexpr State state(bool canOk, bool vtConnected)
	{
		return !canOk ? State::CanFault : (vtConnected ? State::Connected : State::Searching);
	}

	constexpr bool is_on(State current, std::uint32_t nowMs)
	{
		return (State::Connected == current) ||
		  (0 == ((nowMs / ((State::CanFault == current) ? FAST_HALF_PERIOD_MS : SLOW_HALF_PERIOD_MS)) % 2));
	}
} // namespace status_led
