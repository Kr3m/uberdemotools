#pragma once


#include "app.hpp"


//
// platform_shared.cpp
//

static const int WindowWidth = 1024;
static const int WindowHeight = 768;

void InitImGui(); // After creating the context and before initializing the backends.
void SetUIScale(float scale);
bool IsRedrawNeeded(); // When true, the main loop must not wait for events.
void OnBeforeFrame(); // After processing the system events and before the backends' NewFrame functions.
