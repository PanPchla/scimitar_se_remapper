#include <stdlib.h>
#include <stdio.h>

#include <dirent.h>
#include <string.h>

#include <fcntl.h>
#include <unistd.h>

#include <linux/input.h>
#include <linux/input-event-codes.h>
#include <libevdev/libevdev.h>
#include <libevdev/libevdev-uinput.h>

#include <signal.h>

#include <getopt.h>
#include <errno.h>
#include <limits.h>

#include "binds.h"
#include "path.h"
#include "log.h"

// Input device ID: bus 0x3 vendor 0x1b1c product 0x2b00 version 0x111
#define SCIMITAR_WIRELESS_VENDOR 0x1b1c
#define SCIMITAR_WIRELESS_PRODUCT 0x2b00
#define SCIMITAR_WIRELESS_VERSION 0x111

// Input device ID: bus 0x3 vendor 0x1b1c product 0x2b22 version 0x111
#define SCIMITAR_WIRED_VENDOR 0x1b1c
#define SCIMITAR_WIRED_PRODUCT 0x2b22
#define SCIMITAR_WIRED_VERSION 0x111

// Input device ID: bus 0x5 vendor 0x1b1c product 0x2b22 version 0x708
#define SCIMITAR_BLUETOOTH_VENDOR 0x1b1c
#define SCIMITAR_BLUETOOTH_PRODUCT 0x2b22
#define SCIMITAR_BLUETOOTH_VERSION 0x708

const char* const USAGE = R"""(usage: scimitar_remapd [options]
  -h
    print this text and exit

  -v
    print version string and exit

  -q
    quiet mode (prevent all terminal output)

  -c path/to/config/file
    change config file path (default is $XDG_CONFIG_HOME/scimitar_se_remapper/binds.conf)

  -p number
    change the time between polls when trying to recover from mouse disconnect (default is 1 second)

  -l path/to/logfile
    specifies a file to log to (anything written to the terminal will additionally be written to this file)
    neutralized by -q regardless of argument order

  -o
    causes the program to exit if the mouse isn't found at startup (old behavior)
)""";

char* config_path = NULL;
int* BINDS;
struct libevdev_uinput* uidev;
unsigned int reconnect_retry_interval = 1;

int match_device(char* file_path) {
    int ret = 0;

    int file = open(file_path, O_RDONLY);
    struct libevdev* dev = libevdev_new();
    libevdev_set_fd(dev, file);

    // very sketchy but there are two keypads exposed and I can't figure out what the second one is
    // on the actual mouse
    // only difference I could find is that the correct one has a couple EV_LED codes
    // so I'll use that
    if (libevdev_get_id_vendor(dev) == SCIMITAR_WIRELESS_VENDOR
        && libevdev_get_id_product(dev) == SCIMITAR_WIRELESS_PRODUCT
        && libevdev_get_id_version(dev) == SCIMITAR_WIRELESS_VERSION
        && libevdev_has_event_code(dev, EV_KEY, KEY_A)
        && libevdev_has_event_code(dev, EV_LED, LED_NUML)) {
            ret = 1;
    } else if (libevdev_get_id_vendor(dev) == SCIMITAR_WIRED_VENDOR
        && libevdev_get_id_product(dev) == SCIMITAR_WIRED_PRODUCT
        && libevdev_get_id_version(dev) == SCIMITAR_WIRED_VERSION
        && libevdev_has_event_code(dev, EV_KEY, KEY_A)
        && libevdev_has_event_code(dev, EV_LED, LED_NUML)) {
            ret = 1;
    } else if (libevdev_get_id_vendor(dev) == SCIMITAR_BLUETOOTH_VENDOR
        && libevdev_get_id_product(dev) == SCIMITAR_BLUETOOTH_PRODUCT
        && libevdev_get_id_version(dev) == SCIMITAR_BLUETOOTH_VERSION
        && libevdev_has_event_code(dev, EV_KEY, KEY_A)
        && libevdev_has_event_code(dev, EV_LED, LED_NUML)) {
            ret = 1;
    }

    libevdev_free(dev);
    close(file);
    return ret;
}

int try_get_keypad_fd() {
    int ret = -1;

    struct dirent **file_list;
    int file_no = scandir("/dev/input", &file_list, NULL, NULL);

    for(int i = 0; i < file_no; i++){
       char abs_path[sizeof "/dev/input/" + strlen(file_list[i]->d_name)];
       sprintf(abs_path, "%s%s", "/dev/input/", file_list[i]->d_name);

        if (file_list[i]->d_type != 4) { // 4 means directory (d_type is not posix, FIX LATER)
            if (match_device(abs_path)) {
                ret = open(abs_path, O_RDONLY);
                break;
            }
        }
    }

    for(int i = 0; i < file_no; i++) {
        free(file_list[i]);
    }
    free(file_list);

    return ret;
}

// I think this makes sense to inline?
// !!!return to this later future me!!!
inline int get_keypad_fd() {
    int fd = -1;
    while (fd == -1) {
            fd = try_get_keypad_fd();
            if (reconnect_retry_interval > 0) {
                sleep(reconnect_retry_interval);
            }
        }

    return fd;
}

struct libevdev_uinput* get_outdev() {
    struct libevdev* template = libevdev_new();
    libevdev_set_name(template, "Scimitar Keypad Remapped");

    for (int i = 0; i < 12; i++) {
        if (BINDS[i] != 0) {
            libevdev_enable_event_code(template, EV_KEY, BINDS[i], NULL);
        } else {
            libevdev_enable_event_code(template, EV_KEY, i + 2, NULL);
        }
    }

    struct libevdev_uinput* outdev;

    if (libevdev_uinput_create_from_device(template, LIBEVDEV_UINPUT_OPEN_MANAGED, &outdev)) {
        print_error("%s", "failed to create virtual output\n");
        return NULL;
    }

    libevdev_free(template);

    return outdev;
}

void reload_handler(int sig) {
    reload_binds(&BINDS, config_path);
    libevdev_uinput_destroy(uidev);
    uidev = get_outdev();
}

void print_binds_handler(int sig) {
    for (int i = 0; i < 12; i++) {
        if (BINDS[i] == 0) {
            const char* temp = libevdev_event_code_get_name(EV_KEY, i + 2);
            print_normal("%d: %s\n", i + 1, temp);
        } else {
            const char* temp = libevdev_event_code_get_name(EV_KEY, BINDS[i]);
            print_normal("%d: %s\n", i + 1, temp);
        }
    }
}

int main(int argc, char** argv) {
    int option;
    int old_behavior = 0;

    while((option = getopt(argc, argv, ":hvc:qp:l:o")) != -1) {
        switch (option) {
            case 'c':
                config_path = strdup(optarg);
                break;
            case 'q':
                disable_log();
                break;
            case 'p':
                errno = 0;
                long temp = strtol(optarg, NULL, 10);
                if (errno == 0 && temp >= 0) {
                    reconnect_retry_interval = (unsigned int)(temp & UINT_MAX);
                } else {
                    print_error("%s", "error: invalid interval number\n");
                    exit(EXIT_FAILURE);
                }
                break;
            case 'l':
                if (write_to_file(optarg)) {
                    print_error("%s", "error: failed to open log file\n");
                    exit(EXIT_FAILURE);
                }
                break;
            case 'o':
                old_behavior = 1;
                break;
            case 'h':
                print_normal("%s", USAGE);
                exit(EXIT_SUCCESS);
            case 'v':
                print_normal("%s%c", VERSION_STRING, '\n');
                exit(EXIT_SUCCESS);
            case ':':
                print_error("error: missing argument for option \"%s\"\nUse -h to get help\n", argv[optind - 1]);
                exit(EXIT_FAILURE);
            case '?':
                print_error("error: unknown argument \"%s\"\nUse -h to get help\n", argv[optind - 1]);
                exit(EXIT_FAILURE);
        }
    }

    // what are the odds there's no input devices attached?
    if (access("/dev/input/event0", R_OK | W_OK)) {
        print_error("%s", "permission error, are you root?\n");
        return EXIT_FAILURE;
    }
    
    if (config_path == NULL) {
        config_path = get_config_filepath();
    }

    if (access(config_path, R_OK)) {
        print_error("failed to read config file (looked at %s)\n", config_path);
        return -1;
    }
    BINDS = load_binds(config_path);

    
    int fd = -1;

    if (old_behavior) {
        fd = try_get_keypad_fd();
        if (fd == -1) {
            print_error("%s", "failed to find mouse :(\n");
            return EXIT_FAILURE;
        }
    } else {
        fd = get_keypad_fd();
    }

    struct libevdev* dev;
    libevdev_new_from_fd(fd, &dev);
    libevdev_grab(dev, LIBEVDEV_GRAB);

    uidev = get_outdev();

    signal(SIGUSR1, reload_handler);
    signal(SIGUSR2, print_binds_handler);

    // main loop
    struct input_event* event = malloc(sizeof(struct input_event));
    while (1) {
        if (libevdev_next_event(dev, LIBEVDEV_READ_FLAG_BLOCKING, event) == -ENODEV) {
            signal(SIGUSR1, SIG_DFL);
            libevdev_free(dev);
            libevdev_uinput_destroy(uidev);
            fd = get_keypad_fd();
            libevdev_new_from_fd(fd, &dev);
            libevdev_grab(dev, LIBEVDEV_GRAB);
            uidev = get_outdev();
            signal(SIGUSR1, reload_handler);
            continue;
        }

        if (event->type == EV_KEY && BINDS[event->code - 2] == 0) {
            libevdev_uinput_write_event(uidev, EV_KEY, event->code, event->value);
        } else if (event->type == EV_KEY) {
            libevdev_uinput_write_event(uidev, EV_KEY, BINDS[event->code - 2], event->value);
        }
        libevdev_uinput_write_event(uidev, EV_SYN, SYN_REPORT, 1);
    }



    // cleanup
    log_terminate();
    free(config_path);
    free(BINDS);
    libevdev_uinput_destroy(uidev);
    free(event);
    libevdev_grab(dev, LIBEVDEV_UNGRAB);
    libevdev_free(dev);

    return EXIT_SUCCESS;
}