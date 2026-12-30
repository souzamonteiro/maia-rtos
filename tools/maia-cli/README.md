# USB diagnostics for native MaiaScript apps

Use a firmware build that exports `host_has_arg` and install the matching
app modules. Launching SciCalc or Alarm from a desktop icon keeps their
event logging off. To follow one session from a terminal, close the
desktop with X, then run one of these commands from the repository root.

```sh
python3 tools/maia-cli/maia.py debug /sd/apps/scicalc.mobj
python3 tools/maia-cli/maia.py debug /sd/apps/alarm.mobj
```

Use the Tab5 controls normally. SciCalc prints an expression and result on
Calculate. Alarm prints time additions, firing and cancellation. Close
the app on the Tab5 to return to the shell and end the reader. Launch
`desktop.mobj` again from the device shell to return to the desktop.

The CLI runs the module with `--debug-usb` and streams the serial console.
Keep the reader connected while debugging. Ctrl+C stops the reader but
leaves the app running, and synchronous output may then stall the app.
Debug output can contain user input. This command provides event logging.
Breakpoints, stepping and variable inspection are outside its scope.

## Launching a graphical module over the desktop

When the native desktop is active, the USB console executes a module
synchronously inside the desktop keyboard poll. The desktop cannot
service a second command until the child returns. For an interactive
session use the streaming reader above, or provide a long enough timeout
when running `exec`. A CLI timeout can leave the module running.

On Studio firmware with serial screen restoration, the first direct
draw of a USB child saves the parent frame using the wallpaper cache.
A successful return logs `[DISPLAY] Serial overlay restored` before the
prompt. The normal desktop icon path redraws its own background. The
next wallpaper request after a serial overlay reloads the image from
storage. The wallpaper loader cannot replace a saved frame while that
overlay is active. No image is sent to the host.

## Adding optional logs to an app

```c
extern i32 host_has_arg(string arg);
extern i32 printf(string fmt, ...);

void reportValue(i32 value) {
    if (host_has_arg("--debug-usb")) {
        printf("[Demo] value=%d\n", value);
    }
}
```

Declare `printf` only if the imported libraries do not already declare it.
The loader checks complete arguments after the module name. Each invocation
has independent arguments. The flag does not change ordinary `printf` calls.

## Desktop startup diagnostics

Before resetting a board that stayed at the shell, run the following from
the repository root with the USB cable connected.

```sh
python3 tools/maia-cli/maia.py exec bootlog -t 6
python3 tools/maia-cli/maia.py exec mem
```

The first read freezes the current boot log. Resetting the board loses
that evidence. The CLI adds a separate echo marker for the exact
`bootlog` command because the captured text may contain older prompts.
Look for SDMMC initialization, FatFs mount, `[INIT]` messages and the
desktop module entry point in that order. The desktop also services USB
commands, so a USB prompt alone does not identify the foreground app.
