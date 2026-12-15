#pragma once
#include "Config.h"

namespace gsc {
void read_commands();
bool diagnostic(char cmd, int arg);
void cmd_stats();
void print_status_line();

} // namespace gsc
