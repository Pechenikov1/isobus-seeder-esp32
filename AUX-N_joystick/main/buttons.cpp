#include "buttons.hpp"

namespace buttons
{
	Button::Report Button::update(bool raw, std::uint32_t nowMs)
	{
		Report report;

		// Филтър: ново състояние се приема, ако е стабилно DEBOUNCE_MS
		if (raw != candidate)
		{
			candidate = raw;
			candidateSinceMs = nowMs;
		}
		if ((candidate != stable) && ((nowMs - candidateSinceMs) >= DEBOUNCE_MS))
		{
			stable = candidate;
			if (stable)
			{
				transitions = (transitions >= MAX_TRANSITIONS) ? 0 : static_cast<std::uint16_t>(transitions + 1);
				pressedSinceMs = nowMs;
				value1 = PRESSED;
			}
			else
			{
				value1 = RELEASED;
			}
			report.changed = true;
		}
		else if (stable && (PRESSED == value1) && ((nowMs - pressedSinceMs) >= HELD_AFTER_MS))
		{
			value1 = HELD;
			report.changed = true;
		}

		report.value1 = value1;
		report.value2 = transitions;
		return report;
	}
} // namespace buttons
