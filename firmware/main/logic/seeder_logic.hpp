// Логика на управление на пневматичната сеялка (State Machine) – по docs/concept_bg.md.
// Чист C++ без ESP-IDF: всички входове идват отвън, времето се подава в милисекунди.
#pragma once

#include "params.hpp"

#include <cstdint>

namespace seeder
{
	/// Състояние на входовете след филтриране (true = активен, т.е. изводът е свързан към маса)
	struct Inputs
	{
		bool raised = false; ///< IN1 – напълно вдигната
		bool lowered = false; ///< IN2 – напълно спусната
		bool wingsIn = false; ///< IN3 – крилата са прибрани (транспорт)
		bool wingsOut = false; ///< IN4 – крилата са разгънати (работа)
		bool hopperEmpty = false; ///< IN5 – празен бункер
		bool blockedLeft = false; ///< IN7 – задръстен ботуш, ляво
		bool blockedRight = false; ///< IN8 – задръстен ботуш, дясно
		float fanRpm = 0.0f; ///< IN6 – обороти на вентилатора
	};

	/// Данни от Task Controller
	struct TcInput
	{
		bool connected = false;
		bool section[2] = { false, false }; ///< желано състояние на секциите (Setpoint Condensed Work State)
	};

	/// Команди от водача (VT бутони или AUX-N)
	enum class Command : std::uint8_t
	{
		None = 0,
		Lift,
		Lower,
		WingsIn,
		WingsOut,
		Stop, ///< спира всяко хидравлично движение и автоматиката
		ToggleSection1,
		ToggleSection2,
		ToggleMode,
		AckAlarms
	};

	struct Outputs
	{
		bool clutch[2] = { false, false }; ///< OUT1, OUT2 – съединители на дозаторите
		bool lift = false; ///< OUT3
		bool lower = false; ///< OUT4
		bool wingsIn = false; ///< OUT5
		bool wingsOut = false; ///< OUT6

		bool operator==(const Outputs &o) const
		{
			return clutch[0] == o.clutch[0] && clutch[1] == o.clutch[1] && lift == o.lift && lower == o.lower &&
			  wingsIn == o.wingsIn && wingsOut == o.wingsOut;
		}
	};

	enum class Mode : std::uint8_t
	{
		Manual = 0,
		Auto = 1
	};

	/// Състояния на автоматичния цикъл на обръщане (Headland Sequence)
	enum class SeqState : std::uint8_t
	{
		Idle = 0, ///< автоматиката чака: сеялката долу и TC включва секция
		Working, ///< секциите работят, сеялката е на земята
		WaitA, ///< TC изключи двете секции – изчакваме таймер А
		Lifting, ///< вдигане
		Turning, ///< обръщане – таймер Б
		Lowering, ///< спускане
		Ready ///< долу, чакаме TC да включи секциите
	};

	enum class Motion : std::uint8_t
	{
		None = 0,
		Lift,
		Lower,
		WingsIn,
		WingsOut
	};

	/// Аларми (битова маска). Номерът на бита е и индекс в таблицата с DTC.
	enum class Alarm : std::uint8_t
	{
		LiftTimeout = 0,
		LowerTimeout,
		WingsInTimeout,
		WingsOutTimeout,
		HopperEmpty,
		BlockedLeft,
		BlockedRight,
		FanLow,
		LiftSensorsConflict, ///< IN1 и IN2 са активни едновременно
		WingSensorsConflict, ///< IN3 и IN4 са активни едновременно
		Count
	};

	constexpr std::uint32_t alarm_bit(Alarm a)
	{
		return 1u << static_cast<std::uint8_t>(a);
	}

	/// Защо последната команда беше отказана (за съобщение на екрана)
	enum class Reject : std::uint8_t
	{
		None = 0,
		NotLowered, ///< секция не може да се включи – сеялката не е спусната
		ManualOnlyInManualMode, ///< ръчно включване на секции има само в ръчен режим
		WingsNeedRaised, ///< крилата се движат само при вдигната сеялка
		AlreadyThere, ///< движението не е нужно – крайният изключвач вече е активен
		SensorConflict ///< двата крайни изключвача на една ос са активни – движението е блокирано
	};

	struct Status
	{
		Mode mode = Mode::Manual;
		SeqState seq = SeqState::Idle;
		Motion motion = Motion::None;
		bool manualSection[2] = { false, false };
		bool tcConnected = false;
		std::uint32_t activeAlarms = 0; ///< активни в момента (за DM1)
		std::uint32_t unackedAlarms = 0; ///< активни и непотвърдени (за алармения екран)
		Reject lastReject = Reject::None;
		std::uint32_t lastRejectMs = 0;
		float fanRpm = 0.0f;
	};

	class SeederLogic
	{
	public:
		static constexpr std::uint32_t REVERSE_DEAD_TIME_MS = 150; ///< пауза при смяна на хидравлична посока

		explicit SeederLogic(const Params &p) :
		  params(p)
		{
		}

		void set_params(const Params &p)
		{
			params = p;
		}

		/// Подава команда. Изпълнява се при следващото update().
		void command(Command cmd);

		/// Основен цикъл – вика се периодично (напр. на 20 ms).
		void update(std::uint32_t nowMs, const Inputs &in, const TcInput &tc);

		const Outputs &outputs() const
		{
			return out;
		}

		const Status &status() const
		{
			return st;
		}

	private:
		void handle_command(Command cmd, std::uint32_t nowMs);
		void request_motion(Motion m, std::uint32_t nowMs);
		void stop_motion();
		void abort_sequence();
		bool motion_target_reached(Motion m) const;
		bool motion_blocked_by_sensors(Motion m) const;
		std::uint32_t motion_timeout(Motion m) const;
		Alarm motion_alarm(Motion m) const;
		void update_motion(std::uint32_t nowMs);
		void update_sequence(std::uint32_t nowMs, const TcInput &tc);
		void update_clutches(std::uint32_t nowMs, const TcInput &tc);
		void update_alarms(std::uint32_t nowMs);
		void set_alarm(Alarm a, bool active);
		void reject(Reject r, std::uint32_t nowMs);

		Params params;
		Inputs in{};
		Outputs out{};
		Status st{};

		Command pendingCommand = Command::None;
		Command pendingCommand2 = Command::None; ///< втора команда в същия цикъл (рядко)

		// Хидравлично движение
		Motion activeMotion = Motion::None;
		std::uint32_t motionStartMs = 0;
		Motion queuedMotion = Motion::None; ///< чака изтичане на паузата при смяна на посоката
		std::uint32_t queuedMotionAtMs = 0;
		bool motionFinishedOk = false; ///< събитие за автоматиката (еднократно)
		bool motionFinishedFault = false;

		// Автоматичен цикъл
		std::uint32_t seqTimerStartMs = 0;
		bool lowerAsap = false; ///< TC включи секциите по време на вдигане – спускаме веднага след това

		// Съединители
		bool loweredPrev = false;
		std::uint32_t loweredSinceMs = 0;

		// Аларми
		std::uint32_t latchedAlarms = 0; ///< таймаутите остават до потвърждение
		std::uint32_t ackedAlarms = 0;
		std::uint32_t hopperSinceMs = 0;
		std::uint32_t blockedLeftSinceMs = 0;
		std::uint32_t blockedRightSinceMs = 0;
		std::uint32_t clutchOnSinceMs = 0;
		bool anyClutchPrev = false;
		std::uint32_t nowCached = 0;
	};

	const char *seq_state_name(SeqState s);
	const char *motion_name(Motion m);
} // namespace seeder
