#include "seeder_logic.hpp"

namespace seeder
{
	namespace
	{
		bool elapsed(std::uint32_t nowMs, std::uint32_t sinceMs, std::uint32_t durationMs)
		{
			return static_cast<std::uint32_t>(nowMs - sinceMs) >= durationMs;
		}
	} // namespace

	void SeederLogic::command(Command cmd)
	{
		if (Command::None == pendingCommand)
		{
			pendingCommand = cmd;
		}
		else
		{
			pendingCommand2 = cmd;
		}
	}

	void SeederLogic::update(std::uint32_t nowMs, const Inputs &input, const TcInput &tc)
	{
		in = input;
		nowCached = nowMs;
		st.tcConnected = tc.connected;
		st.fanRpm = in.fanRpm;

		// Защита: противоречиви крайни изключватели
		set_alarm(Alarm::LiftSensorsConflict, in.raised && in.lowered);
		set_alarm(Alarm::WingSensorsConflict, in.wingsIn && in.wingsOut);

		// Следим кога сеялката е стъпила долу (за закъснение Y)
		if (in.lowered && !loweredPrev)
		{
			loweredSinceMs = nowMs;
		}
		loweredPrev = in.lowered;

		// Командите на водача имат приоритет
		if (Command::None != pendingCommand)
		{
			const Command c1 = pendingCommand;
			const Command c2 = pendingCommand2;
			pendingCommand = Command::None;
			pendingCommand2 = Command::None;
			handle_command(c1, nowMs);
			if (Command::None != c2)
			{
				handle_command(c2, nowMs);
			}
		}

		update_motion(nowMs);

		if (Mode::Auto == st.mode)
		{
			update_sequence(nowMs, tc);
		}
		motionFinishedOk = false;
		motionFinishedFault = false;

		update_clutches(nowMs, tc);
		update_alarms(nowMs);

		// Хидравлични изходи
		out.lift = (Motion::Lift == activeMotion);
		out.lower = (Motion::Lower == activeMotion);
		out.wingsIn = (Motion::WingsIn == activeMotion);
		out.wingsOut = (Motion::WingsOut == activeMotion);
		st.motion = activeMotion;
	}

	void SeederLogic::handle_command(Command cmd, std::uint32_t nowMs)
	{
		switch (cmd)
		{
			case Command::Lift:
			{
				if ((Mode::Auto == st.mode) && (SeqState::WaitA == st.seq))
				{
					// 3.3: ръчно „Вдигане“ по време на изчакване А – прескачаме таймера, цикълът продължава
					st.seq = SeqState::Lifting;
					lowerAsap = false;
					request_motion(Motion::Lift, nowMs);
				}
				else
				{
					abort_sequence();
					request_motion(Motion::Lift, nowMs);
				}
			}
			break;

			case Command::Lower:
			{
				if ((Mode::Auto == st.mode) && (SeqState::Turning == st.seq))
				{
					// Водачът спуска по-рано по време на обръщането – това е следващата стъпка на цикъла
					st.seq = SeqState::Lowering;
					request_motion(Motion::Lower, nowMs);
				}
				else
				{
					abort_sequence();
					request_motion(Motion::Lower, nowMs);
				}
			}
			break;

			case Command::WingsIn:
			case Command::WingsOut:
			{
				abort_sequence();
				if ((0 != params.get(ParamId::WingsNeedRaised)) && !in.raised)
				{
					reject(Reject::WingsNeedRaised, nowMs);
				}
				else
				{
					request_motion((Command::WingsIn == cmd) ? Motion::WingsIn : Motion::WingsOut, nowMs);
				}
			}
			break;

			case Command::Stop:
			{
				abort_sequence();
				stop_motion();
			}
			break;

			case Command::ToggleSection1:
			case Command::ToggleSection2:
			{
				const int idx = (Command::ToggleSection1 == cmd) ? 0 : 1;
				if (Mode::Manual != st.mode)
				{
					reject(Reject::ManualOnlyInManualMode, nowMs);
				}
				else if (st.manualSection[idx])
				{
					st.manualSection[idx] = false; // изключване е позволено винаги
				}
				else if (!in.lowered)
				{
					reject(Reject::NotLowered, nowMs);
				}
				else
				{
					st.manualSection[idx] = true;
				}
			}
			break;

			case Command::ToggleMode:
			{
				if (Mode::Manual == st.mode)
				{
					st.mode = Mode::Auto;
					st.seq = SeqState::Idle;
					lowerAsap = false;
				}
				else
				{
					// Към ръчен режим: секциите остават както са в момента
					st.manualSection[0] = out.clutch[0];
					st.manualSection[1] = out.clutch[1];
					abort_sequence();
					st.mode = Mode::Manual;
				}
			}
			break;

			case Command::AckAlarms:
			{
				ackedAlarms |= st.activeAlarms;
				latchedAlarms = 0; // таймаутите се изчистват с потвърждение
			}
			break;

			case Command::None:
			default:
				break;
		}
	}

	void SeederLogic::abort_sequence()
	{
		st.seq = SeqState::Idle;
		lowerAsap = false;
	}

	bool SeederLogic::motion_target_reached(Motion m) const
	{
		switch (m)
		{
			case Motion::Lift:
				return in.raised;
			case Motion::Lower:
				return in.lowered;
			case Motion::WingsIn:
				return in.wingsIn;
			case Motion::WingsOut:
				return in.wingsOut;
			case Motion::None:
			default:
				return true;
		}
	}

	bool SeederLogic::motion_blocked_by_sensors(Motion m) const
	{
		if ((Motion::Lift == m) || (Motion::Lower == m))
		{
			return in.raised && in.lowered;
		}
		if ((Motion::WingsIn == m) || (Motion::WingsOut == m))
		{
			return in.wingsIn && in.wingsOut;
		}
		return false;
	}

	std::uint32_t SeederLogic::motion_timeout(Motion m) const
	{
		switch (m)
		{
			case Motion::Lift:
				return params.ms(ParamId::LiftMaxMs);
			case Motion::Lower:
				return params.ms(ParamId::LowerMaxMs);
			case Motion::WingsIn:
			case Motion::WingsOut:
				return params.ms(ParamId::WingsMaxMs);
			case Motion::None:
			default:
				return 0;
		}
	}

	Alarm SeederLogic::motion_alarm(Motion m) const
	{
		switch (m)
		{
			case Motion::Lift:
				return Alarm::LiftTimeout;
			case Motion::Lower:
				return Alarm::LowerTimeout;
			case Motion::WingsIn:
				return Alarm::WingsInTimeout;
			case Motion::WingsOut:
			default:
				return Alarm::WingsOutTimeout;
		}
	}

	void SeederLogic::request_motion(Motion m, std::uint32_t nowMs)
	{
		if (Motion::None == m)
		{
			stop_motion();
			return;
		}
		if (m == activeMotion)
		{
			return; // вече се изпълнява
		}
		if (motion_blocked_by_sensors(m))
		{
			stop_motion();
			reject(Reject::SensorConflict, nowMs);
			motionFinishedFault = true;
			return;
		}
		if (motion_target_reached(m))
		{
			// Крайният изключвач вече е активен – няма какво да движим
			stop_motion();
			if (st.seq == SeqState::Idle)
			{
				reject(Reject::AlreadyThere, nowMs);
			}
			motionFinishedOk = true;
			return;
		}

		const bool wasMoving = (Motion::None != activeMotion);
		stop_motion();
		if (wasMoving)
		{
			// Пауза, за да не са отворени два хидравлични клапана едновременно
			queuedMotion = m;
			queuedMotionAtMs = nowMs + REVERSE_DEAD_TIME_MS;
		}
		else
		{
			activeMotion = m;
			motionStartMs = nowMs;
		}
	}

	void SeederLogic::stop_motion()
	{
		activeMotion = Motion::None;
		queuedMotion = Motion::None;
	}

	void SeederLogic::update_motion(std::uint32_t nowMs)
	{
		if ((Motion::None != queuedMotion) && (static_cast<std::int32_t>(nowMs - queuedMotionAtMs) >= 0))
		{
			const Motion m = queuedMotion;
			queuedMotion = Motion::None;
			activeMotion = m;
			motionStartMs = nowMs;
		}

		if (Motion::None == activeMotion)
		{
			return;
		}

		if (motion_blocked_by_sensors(activeMotion))
		{
			// Противоречиви изключватели по време на движение – спираме веднага
			stop_motion();
			motionFinishedFault = true;
			return;
		}

		if (motion_target_reached(activeMotion))
		{
			stop_motion();
			motionFinishedOk = true;
		}
		else if (elapsed(nowMs, motionStartMs, motion_timeout(activeMotion)))
		{
			// Таймерът за сигурност изтече без краен изключвач → хидравлична грешка
			latchedAlarms |= alarm_bit(motion_alarm(activeMotion));
			ackedAlarms &= ~alarm_bit(motion_alarm(activeMotion));
			stop_motion();
			motionFinishedFault = true;
		}
	}

	void SeederLogic::update_sequence(std::uint32_t nowMs, const TcInput &tc)
	{
		const bool anyOn = tc.connected && (tc.section[0] || tc.section[1]);
		const bool allOff = tc.connected && !tc.section[0] && !tc.section[1];

		if (!tc.connected)
		{
			// Без TC няма автоматика. Започнато движение довършва до крайния изключвач.
			st.seq = SeqState::Idle;
			lowerAsap = false;
			return;
		}

		switch (st.seq)
		{
			case SeqState::Idle:
			{
				if (in.lowered && anyOn && (Motion::None == activeMotion) && (Motion::None == queuedMotion))
				{
					st.seq = SeqState::Working;
				}
			}
			break;

			case SeqState::Working:
			{
				if (allOff)
				{
					st.seq = SeqState::WaitA;
					seqTimerStartMs = nowMs;
				}
				else if (!in.lowered)
				{
					st.seq = SeqState::Idle; // вдигната отвън – автоматиката се рестартира
				}
			}
			break;

			case SeqState::WaitA:
			{
				if (anyOn)
				{
					st.seq = SeqState::Working;
				}
				else if (elapsed(nowMs, seqTimerStartMs, params.ms(ParamId::WaitAMs)))
				{
					st.seq = SeqState::Lifting;
					lowerAsap = false;
					request_motion(Motion::Lift, nowMs);
					if (motionFinishedOk)
					{
						// вече е горе
						st.seq = SeqState::Turning;
						seqTimerStartMs = nowMs;
					}
				}
			}
			break;

			case SeqState::Lifting:
			{
				if (anyOn)
				{
					lowerAsap = true;
				}
				if (motionFinishedFault)
				{
					st.seq = SeqState::Idle;
				}
				else if (motionFinishedOk || ((Motion::None == activeMotion) && (Motion::None == queuedMotion) && in.raised))
				{
					if (lowerAsap)
					{
						st.seq = SeqState::Lowering;
						request_motion(Motion::Lower, nowMs);
					}
					else
					{
						st.seq = SeqState::Turning;
						seqTimerStartMs = nowMs;
					}
				}
			}
			break;

			case SeqState::Turning:
			{
				if (anyOn || elapsed(nowMs, seqTimerStartMs, params.ms(ParamId::TurnBMs)))
				{
					st.seq = SeqState::Lowering;
					request_motion(Motion::Lower, nowMs);
					if (motionFinishedOk)
					{
						st.seq = SeqState::Ready;
					}
				}
			}
			break;

			case SeqState::Lowering:
			{
				if (motionFinishedFault)
				{
					st.seq = SeqState::Idle;
				}
				else if (motionFinishedOk || ((Motion::None == activeMotion) && (Motion::None == queuedMotion) && in.lowered))
				{
					st.seq = SeqState::Ready;
				}
			}
			break;

			case SeqState::Ready:
			{
				if (!in.lowered)
				{
					st.seq = SeqState::Idle;
				}
				else if (anyOn)
				{
					st.seq = SeqState::Working;
				}
			}
			break;

			default:
				st.seq = SeqState::Idle;
				break;
		}
	}

	void SeederLogic::update_clutches(std::uint32_t nowMs, const TcInput &tc)
	{
		// 2.3: съединителите не могат да се включат, ако сеялката не е напълно спусната (+ закъснение Y)
		const bool allowed = in.lowered && !(in.raised && in.lowered) &&
		  elapsed(nowMs, loweredSinceMs, params.ms(ParamId::LowerDelayMs));

		for (int i = 0; i < 2; i++)
		{
			bool want = false;
			if (Mode::Manual == st.mode)
			{
				want = st.manualSection[i];
			}
			else
			{
				want = tc.connected && tc.section[i] && (SeqState::Working == st.seq);
			}
			out.clutch[i] = want && allowed;
		}

		const bool anyClutch = out.clutch[0] || out.clutch[1];
		if (anyClutch && !anyClutchPrev)
		{
			clutchOnSinceMs = nowMs;
		}
		anyClutchPrev = anyClutch;
	}

	void SeederLogic::update_alarms(std::uint32_t nowMs)
	{
		const bool anyClutch = out.clutch[0] || out.clutch[1];

		// Празен бункер (със закъснение)
		if (!in.hopperEmpty)
		{
			hopperSinceMs = nowMs;
		}
		set_alarm(Alarm::HopperEmpty, in.hopperEmpty && elapsed(nowMs, hopperSinceMs, params.ms(ParamId::HopperDelayMs)));

		// Задръстен ботуш – има смисъл само докато се сее
		if (!(in.blockedLeft && anyClutch))
		{
			blockedLeftSinceMs = nowMs;
		}
		if (!(in.blockedRight && anyClutch))
		{
			blockedRightSinceMs = nowMs;
		}
		set_alarm(Alarm::BlockedLeft, in.blockedLeft && anyClutch && elapsed(nowMs, blockedLeftSinceMs, params.ms(ParamId::BlockedDelayMs)));
		set_alarm(Alarm::BlockedRight, in.blockedRight && anyClutch && elapsed(nowMs, blockedRightSinceMs, params.ms(ParamId::BlockedDelayMs)));

		// Ниски обороти на вентилатора: само при сеене, след времето за раздвижване
		const std::int32_t minRpm = params.get(ParamId::FanMinRpm);
		const bool fanLow = (minRpm > 0) && anyClutch &&
		  elapsed(nowMs, clutchOnSinceMs, params.ms(ParamId::FanGraceMs)) &&
		  (in.fanRpm < static_cast<float>(minRpm));
		set_alarm(Alarm::FanLow, fanLow);

		// Таймаутите са „залепени“ до потвърждение
		st.activeAlarms = (st.activeAlarms & ~(alarm_bit(Alarm::LiftTimeout) | alarm_bit(Alarm::LowerTimeout) |
		                                       alarm_bit(Alarm::WingsInTimeout) | alarm_bit(Alarm::WingsOutTimeout))) |
		  latchedAlarms;

		// Потвърдена аларма, която вече не е активна, се „забравя“ – при ново появяване пак изскача
		ackedAlarms &= st.activeAlarms;
		st.unackedAlarms = st.activeAlarms & ~ackedAlarms;
	}

	void SeederLogic::set_alarm(Alarm a, bool active)
	{
		if (active)
		{
			st.activeAlarms |= alarm_bit(a);
		}
		else
		{
			st.activeAlarms &= ~alarm_bit(a);
		}
	}

	void SeederLogic::reject(Reject r, std::uint32_t nowMs)
	{
		st.lastReject = r;
		st.lastRejectMs = nowMs;
	}

	const char *seq_state_name(SeqState s)
	{
		switch (s)
		{
			case SeqState::Idle:
				return "Idle";
			case SeqState::Working:
				return "Working";
			case SeqState::WaitA:
				return "WaitA";
			case SeqState::Lifting:
				return "Lifting";
			case SeqState::Turning:
				return "Turning";
			case SeqState::Lowering:
				return "Lowering";
			case SeqState::Ready:
				return "Ready";
			default:
				return "?";
		}
	}

	const char *motion_name(Motion m)
	{
		switch (m)
		{
			case Motion::None:
				return "None";
			case Motion::Lift:
				return "Lift";
			case Motion::Lower:
				return "Lower";
			case Motion::WingsIn:
				return "WingsIn";
			case Motion::WingsOut:
				return "WingsOut";
			default:
				return "?";
		}
	}
} // namespace seeder
