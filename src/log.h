#pragma once

void disable_log();
int write_to_file(char* path);
void print_error(const char* format, ...);
void print_normal(const char* format, ...);
void log_terminate();