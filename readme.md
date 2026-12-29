# scimitar_se_remapper
A tiny daemon which translates the default 1-12 keys (which print out '1' to '=') on the side keypad to any other key.

## Usage
```
usage: scimitar_remapd [options]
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
```
The daemon needs to be run as root as it accesses the /dev/input files

Alternatively, you can add your user account to the group which owns device files (called input on my system).

## Signals
- USR1: reloads keybinds from the config file
- USR2: prints current keybinds to stdout

## Config
The config file should be at $XDG_CONFIG_HOME/scimitar_se_remapper/binds.conf (this should be /home/username/.config/scimitar_se_remapper/binds.conf by default).
The format consits of key value pairs with the key being the key number on the keypad itself. The value should be a keycode as defined in [linux/input-event-codes.h](https://github.com/torvalds/linux/blob/master/include/uapi/linux/input-event-codes.h)

Example:
```
1=KEY_F14
2=KEY_F15
4=KEY_1
7=KEY_2
8=KEY_Q
9=KEY_MACRO1
```
Any skipped keys will be passed through as normal.

## Todo
- Maybe add some arguments? Custom config file path, quiet mode, different polling interval on reconnect attempts

## Building
You will need cmake, make, pkgconf, libevdev and linux-api-headers.

After cloning the repository, cd into it and run this line.
```
cmake -B build && cd build && make release
```
The resulting program will be called scimitar_remapd and sit in the build directory.
