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
