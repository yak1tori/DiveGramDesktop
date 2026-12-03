/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#include "divegram/divegram_performance.h"

#include "divegram/divegram_settings.h"

#include <QtCore/QtGlobal>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace DiveGram {

void ApplyPerformanceMode() {
#ifdef Q_OS_WIN
	const auto enabled = Settings::Get().lowPriority();
	const auto process = GetCurrentProcess();
	SetPriorityClass(
		process,
		enabled ? BELOW_NORMAL_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);

#ifdef PROCESS_POWER_THROTTLING_CURRENT_VERSION
	auto state = PROCESS_POWER_THROTTLING_STATE();
	state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
	state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
	state.StateMask = enabled
		? PROCESS_POWER_THROTTLING_EXECUTION_SPEED
		: 0;
	SetProcessInformation(
		process,
		ProcessPowerThrottling,
		&state,
		sizeof(state));
#endif
#endif
}

} // namespace DiveGram