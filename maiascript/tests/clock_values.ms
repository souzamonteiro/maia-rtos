import maia.sys;
extern void delay_ms(i32 ms);

i32 main() {
    u32 first = sys.getCycles();
    i32 sum = 0;
    for (i32 i = 0; i < 20; i++) { sum += i; }
    u32 work = rdcycle() - first;
    if (sum != 190 || work == 0) { return 1; }
    sys.sleepMs(-1);
    sleep_ms(0);
    delay_ms(0);
    u32 start = sys.getMillis();
    sys.sleepMs(40);
    u32 waited = sys.elapsedMillis(start);
    u32 next = millis();
    delay_ms(30);
    u32 delayed = millis() - next;
    printf("work=%u sleep=%u delay=%u\n", work, waited, delayed);
    if (waited == 0 || delayed == 0) { return 2; }
    return 42;
}
