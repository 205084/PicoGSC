#pragma once
namespace gsc {
void begin_menu();
void poll_menu();
bool menu_open();
bool menu_command(char command);
void dismiss_menu();
}
