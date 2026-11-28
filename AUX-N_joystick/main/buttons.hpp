// Бутони: филтър против трептене и стойности за AUX-N (ISO 11783-6, Auxiliary Input Type 2, Boolean).
// Чист C++ – тества се на компютър.
#pragma once

#include <cstdint>

namespace buttons
{
	constexpr std::uint32_t DEBOUNCE_MS = 30; ///< състоянието трябва да е стабилно толкова време
	constexpr std::uint32_t HELD_AFTER_MS = 300; ///< след толкова време натиснат бутон става „задържан“

	/// AUX-N стойност 1 за бутон: 0 = пуснат, 1 = натиснат, 2 = задържан
	enum AuxValue : std::uint16_t
	{
		RELEASED = 0,
		PRESSED = 1,
		HELD = 2
	};

	/// Максимален брой преходи 0 -> 1 преди да започне отначало (стойност 2 на AUX-N)
	constexpr std::uint16_t MAX_TRANSITIONS = 0xFAFF;

	class Button
	{
	public:
		struct Report
		{
			bool changed = false; ///< стойността се е променила – изпрати към терминала
			std::uint16_t value1 = RELEASED;
			std::uint16_t value2 = 0; ///< брой натискания от включването
		};

		/// raw – суровото четене (true = натиснат), nowMs – текущото време
		Report update(bool raw, std::uint32_t nowMs);

		bool pressed() const
		{
			return stable;
		}

	private:
		bool stable = false;
		bool candidate = false;
		std::uint32_t candidateSinceMs = 0;
		std::uint32_t pressedSinceMs = 0;
		std::uint16_t value1 = RELEASED;
		std::uint16_t transitions = 0;
	};
} // namespace buttons
