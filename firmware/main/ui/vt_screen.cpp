#include "vt_screen.hpp"

#include "../vt_ids.hpp"

#include <cstdio>

namespace ui
{
	namespace
	{
		using seeder::Alarm;
		using seeder::Command;
		using seeder::Motion;
		using seeder::SeqState;
		using texts::Id;

		constexpr std::uint32_t REJECT_SHOW_MS = 4000;

		/// Сериозни аларми – изписват се първи, когато има няколко
		constexpr std::uint32_t SERIOUS_ALARMS = seeder::alarm_bit(Alarm::LiftTimeout) | seeder::alarm_bit(Alarm::LowerTimeout) |
		  seeder::alarm_bit(Alarm::WingsInTimeout) | seeder::alarm_bit(Alarm::WingsOutTimeout) | seeder::alarm_bit(Alarm::BlockedLeft) |
		  seeder::alarm_bit(Alarm::BlockedRight) | seeder::alarm_bit(Alarm::LiftSensorsConflict) | seeder::alarm_bit(Alarm::WingSensorsConflict);

		/// „ВДИГАНЕ СЛЕД 1.8м“ – разстоянието в метри с един знак след запетаята
		std::string with_distance(texts::Lang lang, Id prefix, std::int32_t cm)
		{
			char number[16];
			const std::int32_t dm = (cm + 5) / 10;
			std::snprintf(number, sizeof(number), " %ld.%ld", static_cast<long>(dm / 10), static_cast<long>(dm % 10));
			std::string result = texts::get(lang, prefix);
			result += number;
			result += texts::get(lang, Id::Metre);
			return result;
		}

		int count_bits(std::uint32_t v)
		{
			int n = 0;
			while (0 != v)
			{
				v &= (v - 1);
				n++;
			}
			return n;
		}
	} // namespace

	void VtScreen::on_connected()
	{
		sentStrings.clear();
		sentNumbers.clear();
		sentColours.clear();
		sentFills.clear();
		sentLines.clear();
		sentVisible.clear();
		sentPositions.clear();
		sentFontColours.clear();
		activeMask = 0;
		if (0 == wantedMask)
		{
			wantedMask = vt_ids::MASK_MAIN;
		}
	}

	void VtScreen::show_message(const char *utf8, std::uint32_t nowMs, std::uint32_t durationMs)
	{
		message = utf8;
		messageUntilMs = nowMs + durationMs;
	}

	void VtScreen::put_string(Sink &sink, std::uint16_t id, const std::string &utf8, std::size_t length)
	{
		const std::string encoded = texts::to_vt(language, utf8, length);
		auto it = sentStrings.find(id);
		if (((it == sentStrings.end()) || (it->second != encoded)) && sink.change_string(id, encoded))
		{
			sentStrings[id] = encoded;
		}
	}

	void VtScreen::put_number(Sink &sink, std::uint16_t id, std::uint32_t value)
	{
		auto it = sentNumbers.find(id);
		if (((it == sentNumbers.end()) || (it->second != value)) && sink.change_number(id, value))
		{
			sentNumbers[id] = value;
		}
	}

	void VtScreen::put_background(Sink &sink, std::uint16_t id, std::uint8_t colour)
	{
		auto it = sentColours.find(id);
		if (((it == sentColours.end()) || (it->second != colour)) && sink.change_background(id, colour))
		{
			sentColours[id] = colour;
		}
	}

	void VtScreen::put_fill(Sink &sink, std::uint16_t id, std::uint8_t colour)
	{
		auto it = sentFills.find(id);
		if (((it == sentFills.end()) || (it->second != colour)) && sink.change_fill_colour(id, colour))
		{
			sentFills[id] = colour;
		}
	}

	void VtScreen::put_line(Sink &sink, std::uint16_t id, std::uint8_t colour, std::uint8_t width)
	{
		const std::uint16_t packed = static_cast<std::uint16_t>((colour << 8) | width);
		auto it = sentLines.find(id);
		if (((it == sentLines.end()) || (it->second != packed)) && sink.change_line(id, colour, width))
		{
			sentLines[id] = packed;
		}
	}

	void VtScreen::put_visible(Sink &sink, std::uint16_t id, bool visible)
	{
		auto it = sentVisible.find(id);
		if (((it == sentVisible.end()) || (it->second != visible)) && sink.set_visible(id, visible))
		{
			sentVisible[id] = visible;
		}
	}

	void VtScreen::put_position(Sink &sink, std::uint16_t id, std::uint16_t parent, std::int16_t x, std::int16_t y)
	{
		const std::int32_t packed = (static_cast<std::int32_t>(x) << 16) | static_cast<std::uint16_t>(y);
		auto it = sentPositions.find(id);
		if (((it == sentPositions.end()) || (it->second != packed)) && sink.move_child(id, parent, x, y))
		{
			sentPositions[id] = packed;
		}
	}

	void VtScreen::put_font_colour(Sink &sink, std::uint16_t fontId, std::uint8_t colour, std::uint8_t size)
	{
		const std::uint8_t type = (texts::Lang::Bg == language) ? 5 : 0; // кодовата таблица на пула
		auto it = sentFontColours.find(fontId);
		if (((it == sentFontColours.end()) || (it->second != colour)) && sink.change_font_colour(fontId, colour, size, type))
		{
			sentFontColours[fontId] = colour;
		}
	}

	void VtScreen::refresh_graphics(const ScreenInput &in, Sink &sink, const std::uint8_t sectionColours[2])
	{
		// Апаратите – същият цвят като надписите на секциите
		put_fill(sink, vt_ids::FILL_METER1, sectionColours[0]);
		put_fill(sink, vt_ids::FILL_METER2, sectionColours[1]);

		// Бункер: син (семе); празен – тъмен отвътре, червен контур и надпис „ПРАЗЕН“.
		// Следва алармата (след „Закъсн. бункер“), за да не примигва, когато семето подскача пред датчика.
		const bool hopperEmpty = (0 != (in.status.activeAlarms & seeder::alarm_bit(Alarm::HopperEmpty)));
		put_fill(sink, vt_ids::FILL_HOPPER, hopperEmpty ? static_cast<std::uint8_t>(COLOUR_BLACK) : static_cast<std::uint8_t>(vt_ids::COLOUR_HOPPER));
		put_line(sink, vt_ids::LINE_HOPPER, hopperEmpty ? static_cast<std::uint8_t>(COLOUR_RED) : static_cast<std::uint8_t>(COLOUR_WHITE), hopperEmpty ? 3 : 1);
		put_visible(sink, vt_ids::GFX_HOPPER_EMPTY, hopperEmpty);

		// Перка: зелена при обороти, сива спряна, червена при ниски обороти
		const bool fanLow = (0 != (in.status.activeAlarms & seeder::alarm_bit(Alarm::FanLow)));
		put_fill(sink, vt_ids::FILL_FAN, fanLow ? COLOUR_RED : ((in.inputs.fanRpm >= 1.0f) ? COLOUR_LIME : COLOUR_SILVER));

		// Крила: прибрани / разгънати / между тях (движат се или датчиците не са сигурни)
		std::uint16_t wings = vt_ids::GFX_WINGS_MID;
		if (in.inputs.wingsIn && !in.inputs.wingsOut)
		{
			wings = vt_ids::GFX_WINGS_IN;
		}
		else if (in.inputs.wingsOut && !in.inputs.wingsIn)
		{
			wings = vt_ids::GFX_WINGS_OUT;
		}
		for (std::uint16_t id : { vt_ids::GFX_WINGS_OUT, vt_ids::GFX_WINGS_MID, vt_ids::GFX_WINGS_IN })
		{
			if (id != wings)
			{
				put_visible(sink, id, false); // първо скриваме, после показваме – никога две наведнъж
			}
		}
		put_visible(sink, wings, true);

		// Ботушите изчезват, когато сеялката е вдигната (все едно са вдигнати назад)
		const bool raised = in.inputs.raised && !in.inputs.lowered;
		for (std::uint16_t id : { vt_ids::GFX_BOOTS, vt_ids::GFX_BOOTS_WINGS_OUT, vt_ids::GFX_BOOTS_WINGS_IN })
		{
			put_visible(sink, id, !raised);
		}

		// Машината: долу ботушите опират в земята, горе – 20 px по-високо, между тях – по средата
		std::int16_t y = static_cast<std::int16_t>(vt_ids::MACHINE_Y_MIDDLE);
		if (in.inputs.lowered && !in.inputs.raised)
		{
			y = static_cast<std::int16_t>(vt_ids::MACHINE_Y_LOWERED);
		}
		else if (in.inputs.raised && !in.inputs.lowered)
		{
			y = static_cast<std::int16_t>(vt_ids::MACHINE_Y_RAISED);
		}
		put_position(sink, vt_ids::GFX_MACHINE, vt_ids::MASK_MAIN, static_cast<std::int16_t>(vt_ids::MACHINE_X), y);
	}

	void VtScreen::set_mask(Sink &sink, std::uint16_t mask)
	{
		if ((mask != activeMask) && sink.change_active_mask(mask))
		{
			activeMask = mask;
		}
	}

	void VtScreen::refresh(const ScreenInput &in, Sink &sink)
	{
		const auto L = language;
		const auto &st = in.status;
		if (0 == wantedMask)
		{
			wantedMask = vt_ids::MASK_MAIN;
		}

		// --- режим и връзка с TC
		const bool isAuto = (seeder::Mode::Auto == st.mode);
		put_string(sink, vt_ids::STR_MODE, texts::get(L, isAuto ? Id::ModeAuto : Id::ModeManual), vt_ids::STR_MODE_LEN);
		put_background(sink, vt_ids::STR_MODE, isAuto ? COLOUR_LIME : COLOUR_YELLOW);
		put_string(sink, vt_ids::STR_TC, texts::get(L, st.tcConnected ? Id::TcConnected : Id::TcNone), vt_ids::STR_TC_LEN);

		// --- положение на сеялката
		Id pos;
		if (in.inputs.raised && in.inputs.lowered)
		{
			pos = Id::PosSensorError;
		}
		else if (Motion::Lift == st.motion)
		{
			pos = Id::PosLifting;
		}
		else if (Motion::Lower == st.motion)
		{
			pos = Id::PosLowering;
		}
		else if (in.inputs.raised)
		{
			pos = Id::PosRaised;
		}
		else if (in.inputs.lowered)
		{
			pos = Id::PosLowered;
		}
		else
		{
			pos = Id::PosMiddle;
		}
		put_string(sink, vt_ids::STR_POSITION, texts::get(L, pos), vt_ids::STR_POSITION_LEN);

		// --- крила
		Id wings;
		if (in.inputs.wingsIn && in.inputs.wingsOut)
		{
			wings = Id::PosSensorError;
		}
		else if (Motion::WingsIn == st.motion)
		{
			wings = Id::WingsFolding;
		}
		else if (Motion::WingsOut == st.motion)
		{
			wings = Id::WingsUnfolding;
		}
		else if (in.inputs.wingsIn)
		{
			wings = Id::WingsIn;
		}
		else if (in.inputs.wingsOut)
		{
			wings = Id::WingsOut;
		}
		else
		{
			wings = Id::WingsMiddle;
		}
		put_string(sink, vt_ids::STR_WINGS, texts::get(L, wings), vt_ids::STR_WINGS_LEN);

		// --- автоматичен цикъл (с оставащото разстояние до вдигане/спускане)
		std::string seq = texts::get(L, Id::SeqManual);
		if (isAuto && !st.autoHydraulics)
		{
			seq = texts::get(L, Id::SeqSectionsOnly);
		}
		else if (isAuto && (seeder::Pause::Stopped == st.pause))
		{
			seq = texts::get(L, Id::SeqPausedStopped);
		}
		else if (isAuto && (seeder::Pause::NoSpeed == st.pause))
		{
			seq = texts::get(L, Id::SeqNoSpeed);
		}
		else if (isAuto)
		{
			switch (st.seq)
			{
				case SeqState::Idle:
					seq = texts::get(L, Id::SeqIdle);
					break;
				case SeqState::Working:
					seq = texts::get(L, Id::SeqWorking);
					break;
				case SeqState::WaitLift:
					seq = (st.liftInCm > 0) ? with_distance(L, Id::SeqLiftIn, st.liftInCm) : texts::get(L, Id::SeqWaitA);
					break;
				case SeqState::Lifting:
					seq = texts::get(L, Id::SeqLifting);
					break;
				case SeqState::Turning:
					seq = texts::get(L, Id::SeqTurning);
					break;
				case SeqState::WaitLower:
					seq = (st.lowerInCm >= 0) ? with_distance(L, Id::SeqLowerIn, st.lowerInCm) : texts::get(L, Id::SeqTurning);
					break;
				case SeqState::Lowering:
					seq = texts::get(L, Id::SeqLowering);
					break;
				case SeqState::Ready:
					seq = texts::get(L, Id::SeqReady);
					break;
			}
		}
		put_string(sink, vt_ids::STR_SEQUENCE, seq, vt_ids::STR_SEQUENCE_LEN);

		// --- скорост и източник („8.5 км/ч MSS“)
		std::string speed = texts::get(L, Id::SpeedNone);
		if (st.speedValid)
		{
			char number[16];
			const std::int32_t tenths = static_cast<std::int32_t>(st.speedKmh * 10.0f + 0.5f);
			std::snprintf(number, sizeof(number), "%ld.%ld ", static_cast<long>(tenths / 10), static_cast<long>(tenths % 10));
			speed = number;
			speed += texts::get(L, Id::KmH);
			speed += " ";
			speed += seeder::speed_source_name(st.speedSource);
		}
		put_string(sink, vt_ids::STR_SPEED, speed, vt_ids::STR_SPEED_LEN);

		// --- бутон „АВТО ХИДРАВЛИКА“: зелен, когато е включена
		put_background(sink, vt_ids::KEY_AUTOHYD, st.autoHydraulics ? COLOUR_LIME : COLOUR_GREY);
		// надписът: черен върху светлия фон, бял върху сивия
		put_font_colour(sink, vt_ids::FONT_KEY_AUTOHYD, st.autoHydraulics ? COLOUR_BLACK : COLOUR_WHITE, static_cast<std::uint8_t>(vt_ids::FONT_SIZE_KEY));

		// --- секции: зелено = работи, жълто = поискана, но блокирана, сиво = изключена
		const std::uint16_t sectionIds[2] = { vt_ids::STR_SECTION1, vt_ids::STR_SECTION2 };
		const std::uint16_t sectionLens[2] = { vt_ids::STR_SECTION1_LEN, vt_ids::STR_SECTION2_LEN };
		const Id sectionNames[2] = { Id::Section1, Id::Section2 };
		std::uint8_t sectionColours[2] = { COLOUR_SILVER, COLOUR_SILVER };
		for (int i = 0; i < 2; i++)
		{
			const bool on = in.outputs.clutch[i];
			const bool wanted = isAuto ? (in.tc.connected && in.tc.section[i]) : st.manualSection[i];
			std::string label = texts::get(L, sectionNames[i]);
			label += " ";
			label += texts::get(L, on ? Id::SectionOn : Id::SectionOff);
			put_string(sink, sectionIds[i], label, sectionLens[i]);
			sectionColours[i] = on ? COLOUR_LIME : (wanted ? COLOUR_YELLOW : COLOUR_SILVER);
			put_background(sink, sectionIds[i], sectionColours[i]);
		}
		refresh_graphics(in, sink, sectionColours);

		// --- вентилатор, бункер, ботуши
		const float rpm = (in.inputs.fanRpm > 0.0f) ? in.inputs.fanRpm : 0.0f;
		put_number(sink, vt_ids::NUM_FAN_RPM, static_cast<std::uint32_t>(rpm + 0.5f));
		const bool fanLow = (0 != (st.activeAlarms & seeder::alarm_bit(Alarm::FanLow)));
		put_background(sink, vt_ids::NUM_FAN_RPM, fanLow ? COLOUR_RED : COLOUR_BLACK);

		const bool hopperAlarm = (0 != (st.activeAlarms & seeder::alarm_bit(Alarm::HopperEmpty)));
		put_string(sink, vt_ids::STR_HOPPER, texts::get(L, hopperAlarm ? Id::HopperEmpty : Id::Ok), vt_ids::STR_HOPPER_LEN);
		put_background(sink, vt_ids::STR_HOPPER, hopperAlarm ? COLOUR_RED : COLOUR_BLACK);

		Id boots = Id::Ok;
		if (in.inputs.blockedLeft && in.inputs.blockedRight)
		{
			boots = Id::BlockedBoth;
		}
		else if (in.inputs.blockedLeft)
		{
			boots = Id::BlockedLeft;
		}
		else if (in.inputs.blockedRight)
		{
			boots = Id::BlockedRight;
		}
		put_string(sink, vt_ids::STR_BOOTS, texts::get(L, boots), vt_ids::STR_BOOTS_LEN);
		put_background(sink, vt_ids::STR_BOOTS, (Id::Ok == boots) ? COLOUR_BLACK : COLOUR_RED);

		// --- съобщение: отказана команда > временно съобщение > първата активна аларма
		std::string msg;
		if ((seeder::Reject::None != st.lastReject) && ((in.nowMs - st.lastRejectMs) < REJECT_SHOW_MS))
		{
			msg = texts::reject(L, st.lastReject);
		}
		else if (!message.empty() && (static_cast<std::int32_t>(messageUntilMs - in.nowMs) > 0))
		{
			msg = message;
		}
		else if (isAuto && st.stoppedLong)
		{
			msg = texts::get(L, Id::StoppedLong);
		}
		else if (isAuto && st.lateLowering && ((SeqState::Lowering == st.seq) || (SeqState::Ready == st.seq)))
		{
			msg = texts::get(L, Id::LateLowering);
		}
		else
		{
			for (std::uint8_t a = 0; a < static_cast<std::uint8_t>(Alarm::Count); a++)
			{
				if (0 != (st.activeAlarms & (1u << a)))
				{
					msg = "! ";
					msg += texts::alarm(L, static_cast<Alarm>(a));
					break;
				}
			}
		}
		put_string(sink, vt_ids::STR_MESSAGE, msg, vt_ids::STR_MESSAGE_LEN);

		// --- полета в настройките (стойност във VT = параметър - отместване)
		for (const auto &field : vt_ids::SETTING_FIELDS)
		{
			const std::int32_t vtValue = in.params.get(field.param) - field.vtOffset;
			put_number(sink, field.objectId, static_cast<std::uint32_t>(vtValue));
		}

		// --- аларма: нова непотвърдена аларма отваря червения екран „АЛАРМА“ (висок приоритет, най-силен звук).
		// При няколко аларми първо се изписва сериозната (хидравлика, ботуши, датчици).
		if (0 != st.unackedAlarms)
		{
			const std::uint32_t serious = st.unackedAlarms & SERIOUS_ALARMS;
			const std::uint32_t shown = (0 != serious) ? serious : st.unackedAlarms; // първо се изписва сериозната
			int first = 0;
			while ((first < static_cast<int>(Alarm::Count)) && (0 == (shown & (1u << first))))
			{
				first++;
			}
			put_string(sink, vt_ids::STR_ALARM_TEXT, texts::alarm(L, static_cast<Alarm>(first)), vt_ids::STR_ALARM_TEXT_LEN);
			put_string(sink,
			           vt_ids::STR_ALARM_MORE,
			           (count_bits(st.unackedAlarms) > 1) ? texts::get(L, Id::MoreAlarms) : "",
			           vt_ids::STR_ALARM_MORE_LEN);
			set_mask(sink, vt_ids::MASK_ALARM);
		}
		else
		{
			set_mask(sink, wantedMask);
		}
	}

	seeder::Command VtScreen::on_soft_key(std::uint16_t objectId, Sink &sink)
	{
		switch (objectId)
		{
			case vt_ids::KEY_LIFT:
				return Command::Lift;
			case vt_ids::KEY_LOWER:
				return Command::Lower;
			case vt_ids::KEY_STOP:
				return Command::Stop;
			case vt_ids::KEY_MODE:
				return Command::ToggleMode;
			case vt_ids::KEY_SECTION1:
				return Command::ToggleSection1;
			case vt_ids::KEY_SECTION2:
				return Command::ToggleSection2;
			case vt_ids::KEY_WINGS_IN:
				return Command::WingsIn;
			case vt_ids::KEY_WINGS_OUT:
				return Command::WingsOut;
			case vt_ids::KEY_SETTINGS:
				wantedMask = vt_ids::MASK_SETTINGS;
				set_mask(sink, wantedMask);
				return Command::None;
			case vt_ids::KEY_BACK:
				wantedMask = vt_ids::MASK_MAIN;
				set_mask(sink, wantedMask);
				return Command::None;
			case vt_ids::KEY_PAGE2:
				wantedMask = vt_ids::MASK_SETTINGS2;
				set_mask(sink, wantedMask);
				return Command::None;
			case vt_ids::KEY_PAGE1:
				wantedMask = vt_ids::MASK_SETTINGS;
				set_mask(sink, wantedMask);
				return Command::None;
			case vt_ids::KEY_AUTOHYD:
				return Command::ToggleAutoHydraulics;
			case vt_ids::KEY_ACK:
				return Command::AckAlarms;
			default:
				return Command::None;
		}
	}

	ParamChange VtScreen::on_numeric_change(std::uint16_t objectId, std::uint32_t vtValue)
	{
		ParamChange change;
		for (const auto &field : vt_ids::SETTING_FIELDS)
		{
			if (field.objectId == objectId)
			{
				sentNumbers[objectId] = vtValue; // терминалът вече показва тази стойност
				change.valid = true;
				change.id = field.param;
				change.value = static_cast<std::int32_t>(vtValue) + field.vtOffset;
				break;
			}
		}
		return change;
	}
} // namespace ui
