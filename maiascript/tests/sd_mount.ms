// Run only with the temporary fixture created by sd_mount.py.
import maia.fs;
import maia.sys;
import string;

i32 main() {
    if (!fs.exists("/sd")) { return 11; }
    i32 count = fs.listCount("/sd");
    i32 dirs = 0;
    i32 files = 0;
    // Mounted cards can contain additional host metadata files.
    for (i32 i = 0; i < count; i++) {
        string name = fs.itemName("/sd", i);
        if (strings.eq(name, "data") && fs.itemIsDirectory("/sd", i)) { dirs++; }
        if (strings.eq(name, "input.txt") && !fs.itemIsDirectory("/sd", i)) { files++; }
    }
    if (dirs != 1 || files != 1) { return 12; }
    if (fs.exists("/sd/../outside") || fs.exists("/sdx/input.txt")) { return 14; }
    string input = "/sd/input.txt";
    Result<string, i32> result = fs.readText(input);
    if (result.isError()) { return 15; }
    string original = result.value();
    if (original[0] != 65 || original[5] != 70) { return 16; }
    string buf = malloc(4);
    if (!buf) { return 17; }
    if (fs.readInto(input, buf, 4) != 3 || buf[2] != 67 || buf[3] != 0) { return 18; }
    if (fs.readInto("/sd/missing", buf, 4) != 0 || buf[0] != 0) { return 19; }
    free(buf);
    string dest = "/sd/data/file.txt";
    Result<i32, i32> saved = fs.writeText(dest, "hello");
    if (saved.isError()) {
        Result<i32, i32> denied = fs.remove(input);
        if (denied.isError() && fs.exists(input)) { return 43; }
        return 20;
    }
    if (saved.value() != 5 || !fs.exists(dest)) { return 21; }
    Result<i32, i32> removed = fs.remove(dest);
    if (removed.isError() || fs.exists(dest)) { return 22; }
    if (original[0] != 65) { return 23; }
    return 42;
}
