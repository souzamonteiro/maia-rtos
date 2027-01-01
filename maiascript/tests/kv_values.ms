import maia.kv;

i32 main() {
    Result<i32, i32> invalid = kv.set("", "invalid");
    if (invalid.isOk() || invalid.error() != 1) { return 1; }
    Result<i32, i32> saved = kv.set("empty", "");
    if (saved.isError()) { return 2; }
    Result<i32, i32> present = kv.contains("empty");
    if (present.isError() || present.value() != 1) { return 3; }
    Result<string, i32> empty = kv.get("empty");
    if (empty.isError()) { return 4; }
    string first = empty.value();
    if (first == 0 || first[0] != 0) { return 5; }
    Result<i32, i32> changed = kv.set("empty", "changed");
    if (changed.isError() || first[0] != 0) { return 6; }
    kv.freeText(first);
    for (i32 i = 0; i < 10000; i++) {
        Result<string, i32> next = kv.get("empty");
        if (next.isError()) { return 7; }
        string value = next.value();
        delete next;
        if (value[0] != 99 || value[7] != 0) { return 8; }
        kv.freeText(value);
    }
    return 42;
}
