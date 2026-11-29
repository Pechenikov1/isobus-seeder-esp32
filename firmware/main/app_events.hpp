// Опашка от събития от CAN нишките (VT, TC) към управляващата задача.
// Всичко, което променя логиката, минава през тук – логиката работи само в една нишка.
#pragma once

#include <cstdint>

namespace app_events
{
	enum class Type : std::uint8_t
	{
		SoftKey, ///< натиснат софтуерен бутон на VT (objectId)
		NumericChange, ///< въведено число на VT (objectId, value)
		TcSectionControlState, ///< TC превключи автоматичния контрол на секциите (value 1 = авто, 0 = ръчно)
		AuxFunction, ///< AUX-N: objectId = функция, value = стойност 1 (0 пуснат, 1 натиснат, 2 задържан)
		AuxAssignmentFailed, ///< терминалът отказа запазеното задаване на бутоните
		JoystickState, ///< пряк режим: value = бутони (бит 0..15) | брой бутони << 16
	};

	struct Event
	{
		Type type;
		std::uint16_t objectId;
		std::uint32_t value;
	};

	void init();

	/// Не блокира. Връща false, ако опашката е пълна.
	bool post(const Event &event);

	/// Не блокира. Връща false, ако няма събитие.
	bool receive(Event &event);
} // namespace app_events
