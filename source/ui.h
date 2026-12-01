// SPDX-License-Identifier: MIT
// Drawing the screen from the app state. Every control adds its touch target
// (ui_hit.h) as it is drawn.
#pragma once

#include <stdint.h>

#include "app.h"

void uiDraw(const App *app, uint64_t now_ns);

// The views, between the header and the help line.
void uiDrawMetronome(const App *app, uint64_t now_ns);
void uiDrawTones(const App *app);
void uiDrawTuner(const App *app);
// The panel over the view, if there's one.
void uiDrawOverlay(const App *app);
