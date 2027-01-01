import maia.sys;

i32 main() {
    print("Maia");
    println("Script");
    print_int(-42);
    if (puts("ready") < 0) { return 1; }
    i32 bytes = printf("%d %u %x %X %c %s %%\n", -7, 42, 255, 171, 65, "OK");
    if (bytes != 19) { return 2; }
    if (printf("%04d %08X\n", -7, 42) != 14) { return 3; }
    sys.print("count=");
    sys.printInt(bytes);
    sys.println("done");
    return 42;
}
