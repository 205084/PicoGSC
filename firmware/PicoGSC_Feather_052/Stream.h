#pragma once
#include "Config.h"

namespace gsc {
enum class Mode { Stopped, Sequential, Pipeline, Continuous };
bool is_live();
extern uint32_t frames_ok, frames_to, fps_shown;
void select_mode(Mode requested);
bool pause_stream();
void stream_status();
void run_bridge();

} // namespace gsc
