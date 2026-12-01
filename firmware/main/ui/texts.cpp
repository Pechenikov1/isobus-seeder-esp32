#include "texts.hpp"

#include <array>

namespace texts
{
	namespace
	{
		struct Pair
		{
			const char *bg;
			const char *en;
		};

		// Ограничения на дължините: виж vt_ids.hpp (*_LEN)
		constexpr std::array<Pair, static_cast<std::size_t>(Id::Count)> TABLE = { {
		  { "АВТО", "AUTO" }, // ModeAuto (7)
		  { "РЪЧЕН", "MANUAL" }, // ModeManual (7)
		  { "TC: свързан", "TC: connected" }, // TcConnected (16)
		  { "TC: няма", "TC: none" }, // TcNone
		  { "ГОРЕ", "RAISED" }, // PosRaised (13)
		  { "ДОЛУ", "LOWERED" }, // PosLowered
		  { "МЕЖДИННО", "MIDDLE" }, // PosMiddle
		  { "ВДИГА...", "LIFTING..." }, // PosLifting
		  { "СПУСКА...", "LOWERING..." }, // PosLowering
		  { "ГРЕШКА ДАТЧ.", "SENSOR ERROR" }, // PosSensorError
		  { "ПРИБРАНИ", "FOLDED" }, // WingsIn (13)
		  { "РАЗГЪНАТИ", "UNFOLDED" }, // WingsOut
		  { "МЕЖДИННО", "MIDDLE" }, // WingsMiddle
		  { "ПРИБИРА...", "FOLDING..." }, // WingsFolding
		  { "РАЗГЪВА...", "UNFOLDING..." }, // WingsUnfolding
		  { "РЪЧЕН", "MANUAL" }, // SeqManual (18)
		  { "ИЗЧАКВА TC", "WAITING TC" }, // SeqIdle
		  { "РАБОТА", "WORKING" }, // SeqWorking
		  { "ИЗЧАКВАНЕ А", "WAIT A" }, // SeqWaitA
		  { "ВДИГАНЕ", "LIFTING" }, // SeqLifting
		  { "ОБРЪЩАНЕ", "TURNING" }, // SeqTurning
		  { "СПУСКАНЕ", "LOWERING" }, // SeqLowering
		  { "ГОТОВ", "READY" }, // SeqReady
		  { "ЛЯВА", "LEFT" }, // Section1 (12 с ВКЛ/ИЗКЛ)
		  { "ДЯСНА", "RIGHT" }, // Section2
		  { "ВКЛ", "ON" }, // SectionOn
		  { "ИЗКЛ", "OFF" }, // SectionOff
		  { "ОК", "OK" }, // Ok
		  { "ПРАЗЕН!", "EMPTY!" }, // HopperEmpty
		  { "ЗАДРЪСТ. Л", "BLOCKED L" }, // BlockedLeft
		  { "ЗАДРЪСТ. Д", "BLOCKED R" }, // BlockedRight
		  { "ЗАДРЪСТ. Л+Д", "BLOCKED L+R" }, // BlockedBoth
		  { "+ още аларми", "+ more alarms" }, // MoreAlarms (26)
		  { "Важи след рестарт на контролера", "Takes effect after restart" }, // AppliesAfterRestart (38)
		  { "AUX: задайте бутоните на терминала", "AUX: assign joystick on the terminal" }, // AuxAssignmentFailed (38)
		  { "ВДИГАНЕ СЛЕД", "LIFT IN" }, // SeqLiftIn (+ " 12.3м" <= 18)
		  { "СПУСКАНЕ СЛЕД", "LOWER IN" }, // SeqLowerIn
		  { "ПАУЗА: СПРЯН", "PAUSED: STOPPED" }, // SeqPausedStopped
		  { "НЯМА СКОРОСТ", "NO SPEED" }, // SeqNoSpeed
		  { "САМО СЕКЦИИ", "SECTIONS ONLY" }, // SeqSectionsOnly
		  { "м", "m" }, // Metre
		  { "км/ч", "km/h" }, // KmH
		  { "--- км/ч", "--- km/h" }, // SpeedNone (14)
		  { "Тракторът е спрян - автоматиката чака", "Tractor stopped - automation waits" }, // StoppedLong (38)
		  { "Късно спускане: увеличете изпрев. TC", "Late lowering: increase TC lead time" }, // LateLowering (38)
		} };

		constexpr std::array<Pair, static_cast<std::size_t>(seeder::Alarm::Count)> ALARMS = { {
		  { "Вдигане: изтече времето", "Lift timeout" },
		  { "Спускане: изтече времето", "Lower timeout" },
		  { "Прибиране крила: таймаут", "Wings fold timeout" },
		  { "Разгъване крила: таймаут", "Wings unfold timeout" },
		  { "Празен бункер", "Hopper empty" },
		  { "Задръстен ботуш ЛЯВО", "Blocked boot LEFT" },
		  { "Задръстен ботуш ДЯСНО", "Blocked boot RIGHT" },
		  { "Ниски обороти вентилатор", "Fan speed low" },
		  { "Датчици горе/долу: грешка", "Lift sensors conflict" },
		  { "Датчици крила: грешка", "Wing sensors conflict" },
		  { "Няма сигнал за скорост", "No speed signal" },
		} };

		constexpr std::array<Pair, 6> REJECTS = { {
		  { "", "" },
		  { "Секциите: сеялката не е спусната", "Sections: seeder is not lowered" },
		  { "Ръчни секции само в РЪЧЕН режим", "Manual sections only in MANUAL" },
		  { "Крилата: първо вдигнете сеялката", "Wings: raise the seeder first" },
		  { "Вече е в крайно положение", "Already at end position" },
		  { "Блокирано: грешка в датчиците", "Blocked: sensor conflict" },
		} };

		const char *pick(Lang lang, const Pair &p)
		{
			return (Lang::Bg == lang) ? p.bg : p.en;
		}

		/// Декодира един UTF-8 символ. Връща U+FFFD при грешка.
		char32_t next_codepoint(const std::string &s, std::size_t &i)
		{
			const auto b0 = static_cast<unsigned char>(s[i++]);
			if (b0 < 0x80)
			{
				return b0;
			}
			int extra = 0;
			char32_t cp = 0;
			if ((b0 & 0xE0) == 0xC0)
			{
				extra = 1;
				cp = b0 & 0x1F;
			}
			else if ((b0 & 0xF0) == 0xE0)
			{
				extra = 2;
				cp = b0 & 0x0F;
			}
			else if ((b0 & 0xF8) == 0xF0)
			{
				extra = 3;
				cp = b0 & 0x07;
			}
			else
			{
				return 0xFFFD;
			}
			for (int k = 0; k < extra; k++)
			{
				if ((i >= s.size()) || ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80))
				{
					return 0xFFFD;
				}
				cp = (cp << 6) | (static_cast<unsigned char>(s[i++]) & 0x3F);
			}
			return cp;
		}

		char to_iso8859_5(char32_t cp)
		{
			if (cp < 0xA0)
			{
				return static_cast<char>(cp);
			}
			if (0x00A7 == cp)
			{
				return static_cast<char>(0xFD); // §
			}
			if (0x2116 == cp)
			{
				return static_cast<char>(0xF0); // №
			}
			// Кирилица U+0401..U+045F -> 0xA1..0xFF (без U+040D и U+0450, U+045D)
			if ((cp >= 0x0401) && (cp <= 0x045F) && (0x040D != cp) && (0x0450 != cp) && (0x045D != cp))
			{
				return static_cast<char>(cp - 0x0360);
			}
			return '?';
		}

		char to_iso8859_1(char32_t cp)
		{
			return (cp <= 0xFF) ? static_cast<char>(cp) : '?';
		}
	} // namespace

	const char *get(Lang lang, Id id)
	{
		return pick(lang, TABLE[static_cast<std::size_t>(id)]);
	}

	const char *alarm(Lang lang, seeder::Alarm a)
	{
		return pick(lang, ALARMS[static_cast<std::size_t>(a)]);
	}

	const char *reject(Lang lang, seeder::Reject r)
	{
		const auto index = static_cast<std::size_t>(r);
		return (index < REJECTS.size()) ? pick(lang, REJECTS[index]) : "";
	}

	std::string to_vt(Lang lang, const std::string &utf8, std::size_t length)
	{
		std::string out;
		out.reserve(length);
		std::size_t i = 0;
		while ((i < utf8.size()) && (out.size() < length))
		{
			const char32_t cp = next_codepoint(utf8, i);
			out.push_back((Lang::Bg == lang) ? to_iso8859_5(cp) : to_iso8859_1(cp));
		}
		out.append(length - out.size(), ' ');
		return out;
	}
} // namespace texts
