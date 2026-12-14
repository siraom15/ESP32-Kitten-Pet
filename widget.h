// =====================================================================
//  widget.h - page 1: date, time, weather, mini cat
// =====================================================================
#pragma once
#include <stdint.h>

extern uint32_t lastWidgetDraw;   // 0 = redraw on the next loop
void renderWidget();
