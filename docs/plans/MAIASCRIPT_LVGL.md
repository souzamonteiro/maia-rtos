# MaiaScript and LVGL on native Tab5

**Source and binary inventory · 2026-12-29 · firmware 0540767**

The desktop applications use [maia.ui](../../maiascript/lib/ui.ms).
Its drawing operations go through [the native host adapter](../../components/exec/legacy_host_compat.c).
The separate [maia.lvgl](../../maiascript/lib/lvgl.ms) library stores
fields for Obj, Container and Label. Container assigns the literal handle
1001. These objects have no LVGL renderer or native lifetime management.
The [graphics guide](../../maiascript/docs/MaiaScript_Native_Graphics_UI_User_Guide_v0_1.md)
is a design proposal. Keep existing imports and callbacks working during integration.

## Desktop test application

The [Widget Gallery](../../maiascript/desktop/README.md) exercises the
current controls with the same RV32 application sources on macOS.
Use these tests as the compatibility baseline for future backends.
The Tk adapter consumes drawing primitives and dispatches callbacks.
The [C++ host VM](../../maiascript/desktop/README.md#native-rv32-vm)
runs SciCalc, Alarm, the [Widget Gallery](../../maiascript/desktop/README.md#widget-gallery-in-the-lvgl-vm)
and [Selectors, Meters, Keys and Notes](../../maiascript/desktop/README.md#selectors-meters-keys-and-notes)
with LVGL labels, buttons, lines and rectangles on SDL2. The gallery
receives pointer phases through the existing host API. Its higher-level
controls still run in MaiaScript. The Tab5 widget inventory and firmware
are unchanged.

## Widget families

The [vendored source](../../platforms/tab5/dependencies/lvgl/lv_version.h)
is LVGL 9.2.2. The [reference configuration](../../platforms/tab5/lv_conf.h)
enables 31 of the 32 families below. Lottie is disabled. The native
Studio and default SMP images link zero LVGL widget families. The
following are functional comparisons with current MaiaScript controls.

| LVGL family | Existing MaiaScript behavior |
| --- | --- |
| WIN | Window draws a frame. The host checks the close target. |
| LABEL | Label draws text. |
| BUTTON | Button.onClick binds a host touch target. Dispatch occurs on the first press. |
| SLIDER | Slider handles captured drags and calls onChange when the level changes. |
| CHECKBOX | CheckBox toggles on a press inside its box or label and calls onToggle. |
| BAR | Bar displays a clamped percentage from 0 through 100. |
| SWITCH | Switch toggles on press and calls onToggle when its state changes. |
| TEXTAREA | TextArea draws supplied text. Notes manages its own cursor, editing and keyboard input. |
| LIST | ListView supports immediate rows and a virtual source with drag scrolling and tap selection. |
| DROPDOWN | Dropdown opens a single-choice menu in reserved space and cancels on an outside press. |
| ROLLER | Roller uses three rows with bounded drag and tap selection. |
| SPINBOX | SpinBox supports signed integer steps and bounded values. Direct entry is pending. |
| MSGBOX | confirm draws Yes and No buttons. Dialog.triggerResult invokes the callback manually. |
| CANVAS | graphics.Canvas offers drawing primitives and synchronous onDraw. |
| LINE | Canvas.line draws a primitive without a separate line object. |
| ARC | Arc draws a fixed 270-degree sweep with drag input and an integer percentage. |
| LED | LED scales a circular RGB565 indicator by brightness. |
| SCALE | Scale draws major and minor horizontal ticks and a percentage marker. The app supplies labels. |
| SPINNER | Spinner supports sixteen phases driven by an application timer with pause and resume. |
| BUTTONMATRIX | ButtonMatrix draws equal cells, highlights a press and selects on release in the same cell. |
| KEYBOARD | Keyboard provides ASCII text, one-shot Shift, symbols and editing keys via onKey. Notes shares its physical keyboard handler. |
| CALENDAR, CHART, TABLE, MENU, TABVIEW, TILEVIEW | No matching UI constructors. |
| ANIMIMG, IMAGE, IMAGEBUTTON, LOTTIE, SPAN | No matching UI constructors. |

The inventory uses one family per [widget source directory](../../platforms/tab5/dependencies/lvgl/src/widgets)
except property metadata and objx_templ. Calendar headers and menu
components belong to their parent family. The base object, flex and grid
are separate. Row and Column place children directly. No LVGL state,
flag, style, focus group or layout API is bound to these controls.

## Events

The [event header](../../platforms/tab5/dependencies/lvgl/src/misc/lv_event.h)
declares the following 62 event codes, shown without the LV_EVENT_ prefix.
ALL is a filter, LAST a sentinel and PREPROCESS a flag. No native LVGL
event subscription is exposed. This list separates application input
from events that require renderer or display ownership.

| Group | Codes |
| --- | --- |
| Press | PRESSED, PRESSING, PRESS_LOST, SHORT_CLICKED, LONG_PRESSED, LONG_PRESSED_REPEAT, CLICKED, RELEASED |
| Motion | SCROLL_BEGIN, SCROLL_THROW_BEGIN, SCROLL_END, SCROLL, GESTURE, HOVER_OVER, HOVER_LEAVE |
| Input and focus | KEY, ROTARY, FOCUSED, DEFOCUSED, LEAVE, HIT_TEST, INDEV_RESET |
| Drawing | COVER_CHECK, REFR_EXT_DRAW_SIZE, DRAW_MAIN_BEGIN, DRAW_MAIN, DRAW_MAIN_END, DRAW_POST_BEGIN, DRAW_POST, DRAW_POST_END, DRAW_TASK_ADDED |
| Widget | VALUE_CHANGED, INSERT, REFRESH, READY, CANCEL |
| Object tree | CREATE, DELETE, CHILD_CHANGED, CHILD_CREATED, CHILD_DELETED |
| Screen | SCREEN_UNLOAD_START, SCREEN_LOAD_START, SCREEN_LOADED, SCREEN_UNLOADED |
| Geometry | SIZE_CHANGED, STYLE_CHANGED, LAYOUT_CHANGED, GET_SELF_SIZE |
| Display | INVALIDATE_AREA, RESOLUTION_CHANGED, COLOR_FORMAT_CHANGED, REFR_REQUEST, REFR_START, REFR_READY, RENDER_START, RENDER_READY, FLUSH_START, FLUSH_FINISH, FLUSH_WAIT_START, FLUSH_WAIT_FINISH, VSYNC |

The optional maia.pointer adapter forwards Down, Move during contact and
Up to Window.onPointer. The gallery routes these to controls explicitly.
The Mac tests cover mouse input and the Tab5 self-test injects events at
the window boundary. Physical touch on Tab5 is pending. Window.onKey still requires explicit dispatch.
[Notes](../../maiascript/apps/notes/main.ms), [Alarm](../../maiascript/apps/alarm/main.ms)
and [SciCalc](../../maiascript/apps/scicalc/main.ms) bind keys directly
through host_bind_key. Alarm uses host_bind_tick. Preserve button press
timing and avoid firing a second callback on release.

## Binary inventory at 0540767 and proposed LVGL integration test

Inspected both maia_m0.map files and ran the following on the default
SMP and Studio builds with GCC 14.2.0. Only tjpgd.c.obj appeared under
the LVGL path. Both images defined jd_prepare, jd_decomp, legacy_bind_key
and legacy_bind_button. Neither image defined an lv_ symbol.

```sh
grep '^LOAD .*lvgl/' maia_m0.map
riscv32-esp-elf-nm --defined-only maia_m0.elf | awk '$3 ~ /^(lv_|jd_prepare$|jd_decomp$|legacy_bind_(key|button)$)/'
```

**Proposed first test.** Measure the flash and RAM cost of a minimal
native LVGL build with a label and button before extending the module
ABI. Test one press, release, drag away, window close and a stale
callback after teardown. Keep the desktop in control of display and
input. Verify that closing the test window returns to the desktop and
that Notes, Alarm and SciCalc still receive their original events.
No widget implementation or hardware interaction test was performed
as part of this inventory.
