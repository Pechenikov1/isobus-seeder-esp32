#include "direct_joystick.hpp"

namespace direct_joystick
{
	namespace
	{
		constexpr int STOP_BUTTON_INDEX = 2; // бутон 3
	}

	void DirectJoystick::reset()
	{
		online = false;
		current = 0;
		handled = 0;
		stopAckSent = false;
	}

	void DirectJoystick::on_state(std::uint32_t nowMs, const joystick_protocol::State &state)
	{
		const std::uint16_t mask = (state.count >= 16) ? 0xFFFF : static_cast<std::uint16_t>((1u << state.count) - 1u);
		const std::uint16_t buttons = state.buttons & mask;
		if (!online)
		{
			// Нова връзка: задържаните в момента бутони не дават команда
			handled = buttons;
		}
		current = buttons;
		handled &= current; // пуснатите бутони могат да дадат команда при следващото натискане
		online = true;
		lastMessageMs = nowMs;
	}

	int DirectJoystick::update(std::uint32_t nowMs, seeder::Command *out, int maxCommands)
	{
		if (online && ((nowMs - lastMessageMs) > joystick_protocol::TIMEOUT_MS))
		{
			reset(); // няма връзка – всичко е пуснато, без команди
		}
		if (!online)
		{
			return 0;
		}

		int n = 0;
		for (int i = 0; (i < static_cast<int>(BUTTON_MAP.size())) && (n < maxCommands); i++)
		{
			const std::uint16_t bit = static_cast<std::uint16_t>(1u << i);
			if ((0 != (current & bit)) && (0 == (handled & bit)))
			{
				handled |= bit;
				if (STOP_BUTTON_INDEX == i)
				{
					stopPressedSinceMs = nowMs;
					stopAckSent = false;
				}
				if (seeder::Command::None != BUTTON_MAP[i])
				{
					out[n++] = BUTTON_MAP[i];
				}
			}
		}

		// Задържан „Стоп“ 2 s -> потвърждаване на алармите (веднъж за натискане)
		const std::uint16_t stopBit = static_cast<std::uint16_t>(1u << STOP_BUTTON_INDEX);
		const bool stopHeld = (0 != (current & stopBit)) && (0 != (handled & stopBit));
		if (stopHeld && !stopAckSent && ((nowMs - stopPressedSinceMs) >= STOP_HOLD_ACK_MS) && (n < maxCommands))
		{
			out[n++] = seeder::Command::AckAlarms;
			stopAckSent = true;
		}
		return n;
	}
} // namespace direct_joystick
