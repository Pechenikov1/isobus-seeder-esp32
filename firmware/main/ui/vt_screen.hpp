// Логика на VT екрана: какво се показва, навигация между маските, бутони и настройки.
// Не зависи от AgIsoStack – изпращането минава през интерфейса Sink, за да се тества на компютър.
#pragma once

#include "../logic/seeder_logic.hpp"
#include "texts.hpp"

#include <cstdint>
#include <map>
#include <string>

namespace ui
{
	/// Цветове от стандартната VT палитра (ISO 11783-6)
	enum Colour : std::uint8_t
	{
		COLOUR_BLACK = 0,
		COLOUR_WHITE = 1,
		COLOUR_SILVER = 7,
		COLOUR_GREY = 8,
		COLOUR_LIME = 10,
		COLOUR_RED = 12,
		COLOUR_YELLOW = 14
	};

	/// Изпращане на команди към терминала (реализира се с VirtualTerminalClient)
	class Sink
	{
	public:
		virtual ~Sink() = default;
		virtual bool change_string(std::uint16_t objectId, const std::string &vtEncoded) = 0;
		virtual bool change_number(std::uint16_t objectId, std::uint32_t value) = 0;
		virtual bool change_background(std::uint16_t objectId, std::uint8_t colour) = 0;
		virtual bool change_active_mask(std::uint16_t maskId) = 0;
		virtual bool change_fill_colour(std::uint16_t fillAttributesId, std::uint8_t colour) = 0;
		virtual bool change_line(std::uint16_t lineAttributesId, std::uint8_t colour, std::uint8_t width) = 0;
		virtual bool set_visible(std::uint16_t objectId, bool visible) = 0;
		virtual bool move_child(std::uint16_t objectId, std::uint16_t parentId, std::int16_t x, std::int16_t y) = 0;
		/// Сменя цвета на шрифт (Change Font Attributes); type: 0 = ISO 8859-1, 5 = ISO 8859-5
		virtual bool change_font_colour(std::uint16_t fontId, std::uint8_t colour, std::uint8_t size, std::uint8_t type) = 0;
	};

	/// Промяна на параметър, въведена от водача в менюто „Настройки“
	struct ParamChange
	{
		bool valid = false;
		seeder::ParamId id = seeder::ParamId::WaitAMs;
		std::int32_t value = 0;
	};

	/// Какво трябва да се покаже – всичко, което е нужно за един опреснявания на екрана
	struct ScreenInput
	{
		std::uint32_t nowMs = 0;
		seeder::Status status;
		seeder::Inputs inputs;
		seeder::Outputs outputs;
		seeder::TcInput tc;
		seeder::Params params;
	};

	class VtScreen
	{
	public:
		explicit VtScreen(texts::Lang lang) :
		  language(lang)
		{
		}

		/// Терминалът е (пре)свързан – всичко се изпраща наново.
		void on_connected();

		/// Опреснява екрана (вика се на ~100 ms). Изпраща само промените.
		void refresh(const ScreenInput &in, Sink &sink);

		/// Софтуерен бутон е натиснат. Връща команда за логиката (или Command::None).
		seeder::Command on_soft_key(std::uint16_t objectId, Sink &sink);

		/// Водачът е въвел число. Връща промяна на параметър, ако обектът е поле от настройките.
		ParamChange on_numeric_change(std::uint16_t objectId, std::uint32_t vtValue);

		/// Показва временно съобщение в долния ред (UTF-8).
		void show_message(const char *utf8, std::uint32_t nowMs, std::uint32_t durationMs = 5000);

		std::uint16_t active_mask() const
		{
			return activeMask;
		}

	private:
		void put_string(Sink &sink, std::uint16_t id, const std::string &utf8, std::size_t length);
		void put_number(Sink &sink, std::uint16_t id, std::uint32_t value);
		void put_background(Sink &sink, std::uint16_t id, std::uint8_t colour);
		void set_mask(Sink &sink, std::uint16_t mask);
		void put_fill(Sink &sink, std::uint16_t id, std::uint8_t colour);
		void put_line(Sink &sink, std::uint16_t id, std::uint8_t colour, std::uint8_t width);
		void put_visible(Sink &sink, std::uint16_t id, bool visible);
		void put_position(Sink &sink, std::uint16_t id, std::uint16_t parent, std::int16_t x, std::int16_t y);
		void put_font_colour(Sink &sink, std::uint16_t fontId, std::uint8_t colour, std::uint8_t size);
		void refresh_graphics(const ScreenInput &in, Sink &sink, const std::uint8_t sectionColours[2]);

		texts::Lang language;
		std::uint16_t activeMask = 0; ///< 0 = неизвестна (след свързване)
		std::uint16_t wantedMask = 0; ///< основен екран или настройки
		std::map<std::uint16_t, std::string> sentStrings;
		std::map<std::uint16_t, std::uint32_t> sentNumbers;
		std::map<std::uint16_t, std::uint8_t> sentColours;
		std::map<std::uint16_t, std::uint8_t> sentFills;
		std::map<std::uint16_t, std::uint16_t> sentLines; ///< (colour << 8) | width
		std::map<std::uint16_t, bool> sentVisible;
		std::map<std::uint16_t, std::int32_t> sentPositions; ///< (x << 16) | y
		std::map<std::uint16_t, std::uint8_t> sentFontColours;
		std::string message;
		std::uint32_t messageUntilMs = 0;
	};
} // namespace ui
