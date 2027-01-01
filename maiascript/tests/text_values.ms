import maia.text;

i32 main() {
    if (text.byteLength("") != 0 || text.byteLength("ação") != 6) { return 1; }
    if (text.compare("a", "aa") >= 0 || text.compare("á", "z") <= 0) { return 2; }
    if (text.compare("same", "same") != 0) { return 3; }
    if (!text.startsWith("ação", "aç") || !text.startsWith("abc", "")) { return 4; }
    if (text.startsWith("ab", "abc") || text.startsWith("abc", "ac")) { return 5; }
    string missing = 0;
    if (text.compare(missing, "") >= 0 || text.byteLength(missing) != 0) { return 6; }
    if (text.startsWith(missing, "") || text.startsWith("abc", missing)) { return 7; }
    if (strncmp("abc", "abd", 2) != 0 || strncmp("abc", "abd", 3) >= 0) { return 8; }
    return 42;
}
