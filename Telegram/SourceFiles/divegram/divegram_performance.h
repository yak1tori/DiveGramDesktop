/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

namespace DiveGram {

// Lowers the process priority and enables the Windows efficiency mode,
// so a game running next to the client always gets the CPU first.
void ApplyPerformanceMode();

} // namespace DiveGram