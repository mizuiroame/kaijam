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
void uiDrawMidi(const App *app);
void uiDrawPiano(const App *app);
void uiDrawPads(const App *app);
// The panel over the view, if there's one.
void uiDrawOverlay(const App *app);
void uiDrawSetups(const App *app);
// A panel's dimmed backdrop (a tap outside closes it), and a picked row.
void uiPanelBackdrop(int x, int y, int w, int h);
void uiPanelHighlight(int x, int y, int w, int h);
