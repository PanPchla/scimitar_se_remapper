#include "binds.h"
#include "log.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <libevdev/libevdev.h>

#define SPACE ' '
#define TAB '	'
#define NEWLINE '\n'

static int is_spaceish(char input) {
    return (input == SPACE || input == TAB || input == NEWLINE);
}

static void strip_space(char* input) {
    char* read_ptr = input;
    char* write_ptr = input;

    while (*read_ptr != '\0') {
        if (!is_spaceish(*read_ptr)) {
            *write_ptr = *read_ptr;
            write_ptr++;
        }
        read_ptr++;
    }
    *write_ptr = '\0';
}

int* load_binds(char* path) {
    // there are 12 keys on the keypad
    int* binds = calloc(12, sizeof(int));
    

    FILE* conf_file = fopen(path, "r");
    
    char str[50] = {0};
    while (fgets(str, sizeof(str), conf_file)) {
        strip_space(str);
        if (!strcmp(str, "")) continue;

        char* token1 = strtok(str, "=");
        char* token2 = strtok(NULL, "=");
        int temp = libevdev_event_code_from_code_name(token2);
        if (temp == -1) {
            // fprintf(stderr, "Unknown key: %s\n", token2);
            print_error("Unknown key: %s\n", token2);
            binds[atoi(token1) - 1] = 0;
        } else {
            binds[atoi(token1) - 1] = temp;
        }
    }

    fclose(conf_file);

    return binds;
}

void reload_binds(int** binds, char* path) {
    int* new_binds = load_binds(path);
    int* temp = *binds;
    *binds = new_binds;
    free(temp);
}