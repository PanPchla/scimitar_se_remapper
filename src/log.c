#include <stdio.h>
#include <stdarg.h>
#include <time.h>

static int should_log = 1;
static int to_file = 0;
static FILE* logfile = NULL;

// int log_init(int log, char* path) {
//     should_log = log;
//     if (should_log && path != NULL) {
//         logfile = fopen(path, "a");
//         if (logfile == NULL) {
//             fputs("failed to open logfile\n", stderr);
//             return -1;
//         } else {
//             to_file = 1;
//         }
//     }
//     return 0;
// }

void disable_log() {
    should_log = 0;
    if (logfile != NULL) {
        fclose(logfile);
        to_file = 0;
    }
}

int write_to_file(char* path) {
    if (should_log) {
        logfile = fopen(path, "a");
        if (logfile == NULL) {
            return -1;
        } else {
            to_file = 1;
            return 0;
        }
    }
    return 0;
}

void print_common(const char* format, va_list args, FILE* output) {
    if (should_log) {
        if (to_file) {
            va_list spare_args;
            va_copy(spare_args, args);
            vfprintf(logfile, format, spare_args);
        }
        vfprintf(output, format, args);
    }
}

void print_error(const char* format, ...) {
    time_t current_time;
    struct tm * time_info;
    char time_string[sizeof "[HH:MM:SS] \0"];

    time(&current_time);
    time_info = localtime(&current_time);

    strftime(time_string, sizeof(time_string), "[%H:%M:%S] ", time_info);
    if (should_log) {
        fputs(time_string, stderr);
        if (to_file) {
            fputs(time_string, logfile);
        }
    }

    va_list args;
    va_start(args, format);

    print_common(format, args, stderr);
        
    va_end(args);
}

void print_normal(const char* format, ...) {
    va_list args;
    va_start(args, format);

    print_common(format, args, stdout);
        
    va_end(args);
}

void log_terminate() {
    if (logfile == NULL) {
        fclose(logfile);
    }
}