# Library signature index

Use this appendix to look up spellings, parameters and return types. It lists single-line definitions by source file, including helpers. Class members are indented under their class. A line beginning with extern requires a matching runtime service. Forwarding files are omitted. Consult the application guide for availability and simulated services. Overloads in this index reflect source declarations only.

## lib/app.ms

```text
extern void host_app_quit(i32 code);
extern i32 host_app_run();
extern void host_bind_tick(i32 callback);
extern void host_bind_interval(i32 callback, i32 periodMs);
extern i32 host_has_arg(string arg);
namespace app
    i32 hasArg(string arg)
    void onTick(i32 callback)
    void onInterval(i32 callback, i32 periodMs)
    void quit(i32 code)
    i32 run()
```

## lib/audio.ms

```text
extern i32 play_beep(i32 frequencyHz, i32 durationMs);
namespace audio
    namespace Sound
        const i32 Click = 1
        const i32 Notification = 2
        const i32 Alert = 3
        const i32 Chime = 4
    namespace Channel
        const i32 Master = 0
        const i32 System = 1
        const i32 Media = 2
        const i32 Voice = 3
    i32 beep(i32 frequencyHz, i32 durationMs)
    Result<i32, i32> playSystemSound(i32 soundId)
    Result<i32, i32> setVolume(i32 channel, i32 volume)
    i32 getVolume(i32 channel)
    i32 getLastSound()
```

## lib/fs.ms

```text
extern i32 host_fs_write_text(string path, string content);
extern i32 host_fs_read_into(string path, string buffer, i32 capacity);
extern string host_fs_read_text(string path);
extern i32 host_fs_remove(string path);
extern i32 host_fs_exists(string path);
extern i32 host_fs_list_count(string path);
extern string host_fs_list_item_name(string path, i32 idx);
extern i32 host_fs_list_item_is_dir(string path, i32 idx);
namespace fs
    struct Entry
    Result<i32, i32> writeText(string path, string content)
    i32 readInto(string path, string buffer, i32 capacity)
    Result<string, i32> readText(string path)
    Result<i32, i32> remove(string path)
    i32 listCount(string path)
    string itemName(string path, i32 index)
    i32 itemIsDirectory(string path, i32 index)
    i32 exists(string path)
```

## lib/graphics.ms

```text
extern void draw_rect(i32 x, i32 y, i32 w, i32 h, i32 color);
extern void fill_rect(i32 x, i32 y, i32 w, i32 h, i32 color);
extern void draw_line(i32 x1, i32 y1, i32 x2, i32 y2, i32 color, i32 width);
extern void draw_text(i32 x, i32 y, string text, i32 fg, i32 bg);
extern void display_sync();
namespace graphics
    i32 Color(i32 r, i32 g, i32 b)
    class Canvas
        void clear(i32 color)
        void line(i32 x1, i32 y1, i32 x2, i32 y2, i32 color, i32 width)
        void rect(i32 rx, i32 ry, i32 rw, i32 rh, i32 color)
        void fillRect(i32 rx, i32 ry, i32 rw, i32 rh, i32 color)
        void text(i32 tx, i32 ty, string s, i32 color)
        void fill()
        void onDraw(i32 cb)
        void render()
```

## lib/hardware/i2c.ms

```text
namespace i2c
    class Bus
        void init(i32 p)
        void close()
        i32 isOpen()
        i32 readRegisterByte(i32 dev_addr, i32 reg_addr)
    Result<Bus*, i32> open(i32 port)
```

## lib/lvgl.ms

```text
namespace lvgl
    namespace Align
        const i32 Center = 1
        const i32 TopLeft = 2
        const i32 TopMid = 3
        const i32 TopRight = 4
        const i32 BottomLeft = 5
        const i32 BottomMid = 6
        const i32 BottomRight = 7
        const i32 LeftMid = 8
        const i32 RightMid = 9
    class Obj
        void align(i32 alignment)
        void setSize(i32 width, i32 height)
    class Container
        void align(i32 alignment)
        void setSize(i32 width, i32 height)
    class Label
        void setText(string t)
        void align(i32 alignment)
    Container* Container(Container* root)
    Label* Label(Container* root)
```

## lib/maia/buffer.ms

```text
extern u8* memcpy(u8* dst, u8* src, u32 count);
extern u8* memmove(u8* dst, u8* src, u32 count);
extern u8* memset(u8* dst, i32 value, u32 count);
extern i32 memcmp(u8* left, u8* right, u32 count);
namespace buffer
    i32 fits(u8* data, i32 capacity, i32 count)
    i32 fill(u8* dst, i32 capacity, i32 value, i32 count)
    i32 copy(u8* dst, i32 space, u8* src, i32 available, i32 count)
    i32 move(u8* dst, i32 space, u8* src, i32 available, i32 count)
    i32 equal(u8* left, i32 leftSize, u8* right, i32 rightSize)
```

## lib/maia/controls.ms

```text
namespace ui
    class Bar
        void setPosition(i32 x, i32 y)
        void setSize(i32 width, i32 height)
        i32 getValue() const
        void setValue(i32 value)
        void render()
    Bar* Bar(Window* win)
    class Switch
        void setPosition(i32 x, i32 y)
        i32 isChecked() const
        void onToggle(i32 cb)
        void render()
        void setChecked(i32 value)
        void toggle()
        void handlePointer(PointerEvent* e)
    Switch* Switch(Window* win, i32 initial)
```

## lib/maia/keyboard.ms

```text
namespace ui
    class ButtonMatrix
        void setPosition(i32 left, i32 top)
        void onSelect(i32 cb)
        void setLabels(i32 cb)
        i32 hit(PointerEvent* e)
        void paint(i32 index, string label, i32 accent)
        void render()
        i32 track(PointerEvent* e)
        void handlePointer(PointerEvent* e)
    ButtonMatrix* ButtonMatrix(Window* win, i32 cols, i32 rows, i32 pitch, i32 height)
    class Keyboard
        void setPosition(i32 left, i32 top)
        void onKey(i32 cb)
        i32 code(i32 index)
        void paintKey(i32 index)
        void paintAction(i32 index)
        void render()
        void handlePointer(PointerEvent* e)
        void dispose()
    Keyboard* Keyboard(Window* win)
```

## lib/maia/kv.ms

```text
extern i32 host_kv_set_text(string key, string value);
extern string host_kv_get_text(string key);
extern i32 host_kv_last_get_error();
extern void host_kv_free_text(string value);
extern i32 host_kv_delete_text(string key);
extern i32 host_kv_contains_text(string key);
namespace kv
    Result<i32, i32> set(string key, string value)
    Result<string, i32> get(string key)
    Result<i32, i32> remove(string key)
    Result<i32, i32> contains(string key)
    void freeText(string value)
```

## lib/maia/meters.ms

```text
namespace ui
    i32 dialSin(i32 angle)
    i32 percent(i32 level)
    void disk(i32 x, i32 y, i32 radius, i32 color)
    class Arc
        void setCenter(i32 cx, i32 cy)
        i32 getValue() const
        void onChange(i32 cb)
        void render()
        void setValue(i32 level)
        void handlePointer(PointerEvent* e)
    Arc* Arc(Window* win, i32 radius, i32 initial)
    class LED
        void setCenter(i32 cx, i32 cy)
        i32 getBrightness() const
        void render()
        void setBrightness(i32 level)
    LED* LED(Window* win, i32 radius, i32 color)
    class Spinner
        void setCenter(i32 cx, i32 cy)
        void start()
        void stop()
        i32 isRunning() const
        i32 getPhase() const
        void render()
        void advance()
    Spinner* Spinner(Window* win, i32 radius)
    class Scale
        void setPosition(i32 left, i32 top)
        i32 getValue() const
        void render()
        void setValue(i32 level)
    Scale* Scale(Window* win, i32 width)
```

## lib/maia/pointer.ms

```text
extern void host_bind_pointer(i32 callback);
void dispatchPointer(i32 phase, i32 x, i32 y)
namespace pointer
    void bind(ui.Window* win)
    void unbind()
```

## lib/maia/selectors.ms

```text
namespace ui
    class Dropdown
        void setPosition(i32 left, i32 top)
        void onSelect(i32 cb)
        i32 getSelected() const
        i32 isOpen() const
        void render()
        void handlePointer(PointerEvent* e)
    Dropdown* Dropdown(Window* win, i32 count, i32 provider)
    class Roller
        void setPosition(i32 left, i32 top)
        void onSelect(i32 cb)
        i32 getSelected() const
        void render()
        void setSelected(i32 index)
        void handlePointer(PointerEvent* e)
    Roller* Roller(Window* win, i32 count, i32 provider)
    class SpinBox
        void setPosition(i32 left, i32 top)
        void onChange(i32 cb)
        i32 getValue() const
        void render()
        void setValue(i32 next)
        void handlePointer(PointerEvent* e)
    SpinBox* SpinBox(Window* win, i32 low, i32 high, i32 initial)
```

## lib/maia/text.ms

```text
extern u8* strncpy(u8* dst, string src, u32 count);
extern u32 strlen(string value);
extern i32 strcmp(string left, string right);
extern i32 strncmp(string left, string right, u32 count);
namespace text
    i32 copy(u8* dst, i32 capacity, string src)
    u32 byteLength(string value)
    i32 compare(string left, string right)
    i32 startsWith(string value, string prefix)
```

## lib/maia/touch.ms

```text
extern i32 touch_poll();
extern i32 touch_x();
extern i32 touch_y();
namespace touch
    i32 read()
    i32 getX()
    i32 getY()
```

## lib/math.ms

```text
extern f32 powf(f32 base, f32 exponent);
namespace math
    f32 power(f32 base, f32 exponent)
    i32 abs(i32 v)
    f32 fabs(f32 v)
    i32 min(i32 a, i32 b)
    i32 max(i32 a, i32 b)
    i32 clamp(i32 v, i32 lo, i32 hi)
    f32 fclamp(f32 v, f32 lo, f32 hi)
    f32 sqrt(f32 x)
    i32 pow(i32 base, i32 exp)
    f32 fpow(f32 base, i32 exp)
    f32 pi()
    f32 e()
    f32 wrapAngle(f32 rad)
    f32 sin(f32 rad)
    f32 cos(f32 rad)
    f32 tan(f32 rad)
    f32 exp(f32 x)
    f32 ln(f32 x)
    f32 log10(f32 x)
```

## lib/net/wifi.ms

```text
namespace wifi
    namespace Auth
        const i32 Open = 0
        const i32 WEP = 1
        const i32 WPA_PSK = 2
        const i32 WPA2_PSK = 3
        const i32 WPA_WPA2_PSK = 4
        const i32 WPA3_PSK = 5
    class Network
        void set(string s, i32 r, i32 a)
        string getSsid()
        i32 getRssi()
    class ScanResult
        void clear()
        void add(Network* n)
        i32 getCount()
        Network* get(i32 idx)
    i32 scan(ScanResult* res)
    i32 isConnected()
```

## lib/storage.ms

```text
namespace storage
    class StorageResult
        void set(i32 s, string msg)
        i32 isOk()
        string getMessage()
    class Device
        void init(string dev_id, string lbl, string mnt, i32 cap, i32 mnt_status)
        string getId()
        string getLabel()
        i32 isMounted()
    StorageResult* mount(string deviceId, string mountPoint)
    StorageResult* unmount(string deviceId)
    i32 getDeviceCount()
```

## lib/str.ms

```text
namespace str
    i32 len(string s)
    i32 cmp(string a, string b)
    i32 eq(string a, string b)
    i32 charAt(string s, i32 idx)
    i32 indexOf(string s, i32 ch)
```

## lib/string.ms

```text
namespace strings
    i32 len(string s)
    i32 charAt(string s, i32 idx)
    i32 cmp(string a, string b)
    i32 eq(string a, string b)
    i32 indexOf(string s, i32 ch)
    i32 startsWith(string s, string prefix)
    i32 copy(string dst, string src, i32 maxLen)
```

## lib/sys.ms

```text
extern void print(string value);
extern void println(string value);
extern void print_int(i32 value);
extern i32 printf(string fmt, ...);
extern i32 puts(string s);
extern u32 cycles();
extern u32 rdcycle();
extern void sleep_ms(i32 ms);
extern u32 millis();
extern i32* malloc(i32 size);
extern void free(i32* ptr);
namespace sys
    i32 uptimeSeconds()
    void print(string s)
    void println(string s)
    void printInt(i32 n)
    void printFloat(f32 val)
    u32 getCycles()
    void sleepMs(i32 ms)
    u32 elapsedMillis(u32 start)
    u32 getMillis()
```

## lib/ui.ms

```text
extern void draw_window(i32 x, i32 y, i32 w, i32 h, string title, i32 accent);
extern void draw_text(i32 x, i32 y, string text, i32 fg, i32 bg);
extern void draw_button(i32 x, i32 y, i32 w, i32 h, string label, i32 bg, i32 fg, i32 pressed);
extern void draw_rect(i32 x, i32 y, i32 w, i32 h, i32 color);
extern void fill_rect(i32 x, i32 y, i32 w, i32 h, i32 color);
extern void draw_line(i32 x1, i32 y1, i32 x2, i32 y2, i32 color, i32 width);
extern void display_sync();
extern void delay_ms(i32 ms);
extern void host_bind_button(i32 x, i32 y, i32 cb);
extern void host_bind_key(i32 cb);
namespace ui
    class KeyEvent
    class PointerEvent
    namespace Key
        const i32 Escape = 27
        const i32 Enter = 13
        const i32 Backspace = 8
        const i32 Tab = 9
        const i32 Space = 32
    namespace Pointer
        const i32 Down = 1
        const i32 Up = 2
        const i32 Move = 3
    class Window
        void show()
        void close()
        void onKey(i32 cb)
        void onPointer(i32 cb)
        void triggerKey(i32 pressed, i32 key)
        void triggerPointer(i32 type, i32 px, i32 py)
        i32 getX() const
        i32 getY() const
        i32 getW() const
        i32 getH() const
    Window* Window(string title, i32 w, i32 h)
    class Column
        void setPadding(i32 p)
        void setGap(i32 g)
        i32 allocHeight(i32 child_h)
        i32 getX() const
        i32 getY() const
        i32 getW() const
        i32 getH() const
    Column* Column(Window* win)
    class Row
        void setItemWidth(i32 width)
        void setPadding(i32 p)
        void setGap(i32 g)
        i32 allocWidth(i32 child_w)
        i32 getX() const
        i32 getY() const
        i32 getW() const
        i32 getH() const
    Row* Row(Column* col)
    class Label
        void setPosition(i32 x, i32 y)
        void setText(string t)
        void setFontSize(i32 sz)
    Label* Label(Window* win, string text)
    class Button
        void setPosition(i32 x, i32 y)
        void setSize(i32 bw, i32 bh)
        void onClick(i32 cb)
        void triggerClick()
        void render(i32 pressed)
    Button* Button(Window* win, string label)
    Button* Button(Row* row, string label)
    class Slider
        void setPosition(i32 x, i32 y)
        void setSize(i32 sw, i32 sh)
        void handlePointer(PointerEvent* e)
        void onChange(i32 cb)
        i32 getValue() const
        void setValue(i32 val)
        void render()
    Slider* Slider(Window* win, i32 min, i32 max, i32 initial)
    class CheckBox
        void setPosition(i32 x, i32 y)
        void handlePointer(PointerEvent* e)
        void onToggle(i32 cb)
        i32 isChecked() const
        void setChecked(i32 chk)
        void toggle()
        void render()
    CheckBox* CheckBox(Window* win, string label, i32 initial)
    class TextArea
        void setText(string t)
        string text()
        void setExpand(i32 exp)
        void render()
    TextArea* TextArea(Column* col, i32 multiline)
    TextArea* TextArea(Window* win, i32 multiline)
    class ListView
        i32 getSelected() const
        void onSelect(i32 cb)
        i32 getFirst() const
        void renderRows()
        void setSource(i32 size, i32 provider)
        void scrollTo(i32 index)
        void handlePointer(PointerEvent* e)
        void clear()
        void add(string item)
        void fill()
    ListView* ListView(Window* win)
    class Dialog
        void onResult(i32 cb)
        void triggerResult(i32 res)
    Dialog* confirm(string msg)
    void notify(string msg)
    graphics.Canvas* Canvas(Window* win)
```
