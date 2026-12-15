/*
This file is part of DiveGram Desktop,
a fork of Telegram Desktop (GPLv3).
*/
#pragma once

#include "ui/click_handler.h"

class PeerData;

namespace DiveGram {

// Whether the peer is a user who has a DiveGram badge.
[[nodiscard]] bool HasBadge(PeerData *peer);

// Opens the badge description window on click.
[[nodiscard]] ClickHandlerPtr BadgeLink(PeerData *peer);

// Draws the badge in a square (x, y, size, size).
// Single-color badges are tinted with the given color.
void PaintBadge(
	QPainter &p,
	PeerData *peer,
	int x,
	int y,
	int size,
	const QColor &tint);

} // namespace DiveGram
