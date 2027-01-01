import maia.sys;

f32 half(f32 x) { return x / 2.0; }

i32 main() {
    sys.printFloat(1.25);
    if (printf("%d %.2f %s %.1f\n", -17, half(5.0), "ok", -3.5) != 17) { return 1; }
    printf("%.1f %.1f %.1f %d %.2f %s\n", 1.0, 2.0, 3.0, 4, 5.25, "end");
    printf("%d %d %d %d %d %.1f %d\n", 1, 2, 3, 4, 5, 6.5, 7);
    printf("%.1f %.1f %.1f %.1f %.1f %.1f %.1f\n", 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5);
    return 42;
}
