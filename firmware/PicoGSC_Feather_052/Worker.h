#pragma once
#include "Config.h"

namespace gsc {
extern bool pipeline_fault;
bool start_worker();
bool worker_running();
bool render_half(unsigned half);
void start_lines(int channel);
bool finish_lines(bool cancel);
bool benchmark_worker(uint32_t &micros_per_frame);

} // namespace gsc
