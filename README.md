# dbus-spy

dbus-spy is a debug tool intended for the Venus embedded Linux platform created by
[Victron Energy](http://victronenergy.com).
This is the platform running on the CCGX and venus GX units. This application provides a realtime
view on all properties published to the D-Bus. It is also possible to change the values of those
properties (whenever the application publishing the property allows it).

On startup dbus-spy will present a list of all victron D-Bus services on the system (the one whose
name starts with com.victronenergy. Those services are considered to be compatible with the methods
and signals we need). When activated, all properties within the service, will be shown together with
the current value. The values will be updated in realtime. It is also possible to change the value.
History properties are hidden by default and can be enabled with a command line argument.

## Command line options
* `--dbus <address>`: D-Bus address: `system` (default), `session` or a bus address
* `-h` or `--help`: Show help
* `-i` or `--introspect`: Use introspect to build a tree of the pesky services that do not support GetValue on the root
* `-r` or `--history`: Show items whose path starts with 'History'.
* `-v` or `--version`: Show version
* `--dump`, `--watch`: non-interactive mode, see below.

## Non-interactive mode (--dump / --watch)

With `--dump` or `--watch`, no curses UI is started. Instead, items are printed as plain text
lines of the form `service path value`, which is handy for support logs, scripts, and comparing
a system before and after a change.

```
dbus-spy --dump                          # every item of every service, then exit
dbus-spy --dump system /Dc/Battery       # one service, one subtree
dbus-spy --dump 'battery*' '*/Soc'       # glob patterns
dbus-spy --dump > /data/before.txt       # snapshot to diff later

dbus-spy --watch system /Dc/Battery/Soc  # current value, then one line per change, until ctrl-c
13:04:00.512 com.victronenergy.system /Dc/Battery/Soc 87.3
13:04:01.233 com.victronenergy.system /Dc/Battery/Soc 87.3 -> 87.4
dbus-spy --watch                         # the favorites saved in the UI, in their order
dbus-spy --watch '*'                     # every item of every service
```

* `[service]`: `system` matches `com.victronenergy.system`; `battery` matches every
  `com.victronenergy.battery.*` service. `*` and `?` are wildcards. Default: all services; with
  `--watch`, the favorites saved in the UI, also those under `/History`.
* `[path]`: `/Dc/Battery` matches that path and everything below it; `*` also matches `/`, so
  `*/Soc` matches `/Dc/Battery/Soc`. History paths are left out unless `-r` is given or the
  pattern starts with `/History`. Default: all paths.
* `--text`: print the formatted text (`12.60V`) instead of the raw value (`12.6`).
* `--timeout <seconds>`: how long to wait for the services to load before printing (default 10).
  Services that are still loading after that are reported on stderr.
* `--duration <seconds>`, `--count <n>`: stop watching after this long / this many changes.

A line break in a value is printed as `\n`. In `--watch`, a value that disappears (e.g. the
service stops) is shown as `-`. `--dump` exits with status 1 if nothing matched, and 2 on an
error such as a bad option.

## Keyboard shortcuts

* `right-arrow`: open the selected D-Bus service and show the list of properties
* `left-arrow`: go back to the service list
* `up/down-arrow`, `page up/down`: move up/down (yes, really!)
* `tab`/`shift-tab`: jump to the next/previous group of items relative to where you are (e.g. from
  Settings/DynamicEss/Schedule/23 to Schedule/24), wrapping around at the ends.
* `]`/`[`: same, but always at the top level regardless of how deep you are (e.g. from anywhere
  inside Settings/DynamicEss straight to Settings/SystemSetup), wrapping around at the ends.
* `enter`: edit the value of the current property. A string that holds a JSON object or array
  opens indented in `$EDITOR` (default `nano`), and is written back compact when it is valid and
  changed. Save an empty file to clear the value.
* `t`: switch between property values and text
* `q`: quit the apllication. ctrl-c will do the same job
* `f`: add the current item to the list of favorites. The item will light up after it has been added.
  Press `f` again to remove it from the list.
* `<count>f`, e.g. `5f`: favorite (or un-favorite, matching the current item's state) the next
  `<count>` items starting at the cursor, then move past them.
* `V`: start a range selection at the cursor; move around as usual to extend it (highlighted),
  then press `f` to favorite/un-favorite the whole range (matching the current item's state), or
  `esc` to cancel.
* `g`: get the item from the service (again).
* `F`: switch to/from the favorites list.
* `+`/`-`: in the favorites list, move the current item up/down to reorder it.
* `r`: refresh the screen
* `/`: start searching for a string
* `n`: search for next hit forwards
* `N`: search for next hit backwards

## Compilation

dbus-spy relies on several external libraries:
* Qt4 / Qt5 or Qt6
* libncursesw and libformw5
* veutil (as a submodule)

You will also need the
[venus SDK](https://github.com/victronenergy/venus/wiki/howto-install-and-use-the-sdk).

## Some ceveats

* There is an issue with some of the services that do not fully conform with the Victron
  standard: they will no supply a dictionary of all values when a GetValue method is called on the
  root element. The content if these services will not be shown.
* The application is written in C++ and uses the QT framework for D-Bus communication. However,
  the GUI is done using ncurses. The reason for this odd combination is that dbus-spy started as
  a QT+QML application running on PC linux. Someday I decided that being able to run the application
  on the embedded device itself would be more useful. So I rewrote the GUI and kept the D-Bus code.
* Apart from the JSON syntax, the application does not check a changed value. A string stays a
  string. Other values are sent as a list if the text is in [ ], otherwise as an integer, a
  double or a string, whichever parses first. The receiving application may expect another type
  and may refuse the value. The bottom line then shows its error code or message.
* Changing values on D-Bus services may be dangerous. Only do this if you know what you are doing.
* The screen will not be redrawn when the size of the terminal changes. So chose it wisely before
  starting the application.
