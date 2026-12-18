#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "../../include/maia_shell/maia_shell.hpp"

static char s_last_out[512];
static void mock_out(const char *s) {
    strncat(s_last_out, s, sizeof(s_last_out) - strlen(s_last_out) - 1);
}

int main() {
    MaiaShell shell;
    shell.init(mock_out);

    // Test 1: Multi-token expr
    s_last_out[0] = '\0';
    int st = shell.execute("expr 2 + 3 '*' 4");
    assert(st == 0);
    assert(strstr(s_last_out, "14\n") != nullptr);

    // Test 2: Parentheses precedence
    s_last_out[0] = '\0';
    st = shell.execute("expr '(' 2 + 3 ')' '*' 4");
    if (st != 0) fprintf(stderr, "parenthesized expr status=%d output=%s\n", st, s_last_out);
    assert(st == 0);
    assert(strstr(s_last_out, "20\n") != nullptr);

    // Test 3: Division by zero
    s_last_out[0] = '\0';
    st = shell.execute("expr 10 / 0");
    assert(st == 2);
    assert(strstr(s_last_out, "division by zero") != nullptr);

    // Test 4: Expr 0 return code
    s_last_out[0] = '\0';
    st = shell.execute("expr 0");
    assert(st == 1);
    assert(strstr(s_last_out, "0\n") != nullptr);

    // Test 5: Command Substitution in assignment
    s_last_out[0] = '\0';
    st = shell.execute("N=$(expr 2 + 3)");
    assert(st == 0);
    assert(strcmp(shell.get_var("N"), "5") == 0);

    // Test 6: Command substitution with expr 0 exit status
    s_last_out[0] = '\0';
    st = shell.execute("N=$(expr 0)");
    assert(st == 1);
    assert(strcmp(shell.get_var("N"), "0") == 0);
    assert(strcmp(shell.get_var("?"), "1") == 0);

    // Test 7: While loop with expr substitution
    s_last_out[0] = '\0';
    st = shell.execute("N=0; while [ $N -lt 5 ]; do N=$(expr $N + 1); done");
    assert(st == 0);
    assert(strcmp(shell.get_var("N"), "5") == 0);

    // Test 8: If/elif/else branching
    s_last_out[0] = '\0';
    shell.execute("VAL=2; if [ $VAL -eq 1 ]; then echo ONE; elif [ $VAL -eq 2 ]; then echo TWO; else echo OTHER; fi");
    assert(strstr(s_last_out, "TWO\n") != nullptr);

    // Test 9: For in loop with break
    s_last_out[0] = '\0';
    shell.execute("for color in red green blue yellow; do if [ $color = blue ]; then echo FOUND_BLUE; break; fi; done");
    assert(strstr(s_last_out, "FOUND_BLUE\n") != nullptr);

    // Test 10: For in loop with if condition match
    s_last_out[0] = '\0';
    shell.execute("for item in foo bar baz; do if [ $item = bar ]; then echo MATCH $item; fi; done");
    printf("Test 10 out: '%s'\n", s_last_out);
    assert(strstr(s_last_out, "MATCH bar\n") != nullptr);

    s_last_out[0] = '\0';
    assert(shell.execute("echo must-fail > /maia-no-such-mount/file.txt") == 1);
    assert(strstr(s_last_out, "cannot open redirection file") != nullptr);

    s_last_out[0] = '\0';
    assert(shell.execute("cat /maia-no-such-mount/file.txt") == 1);
    assert(strstr(s_last_out, "cannot open") != nullptr);

    s_last_out[0] = '\0';
    assert(shell.execute("ls /maia-no-such-mount") == 1);
    assert(strstr(s_last_out, "cannot access") != nullptr);

    char temp_dir[] = "/tmp/maia-shell-XXXXXX";
    assert(mkdtemp(temp_dir) != nullptr);
    char command[256];
    snprintf(command, sizeof(command), "cd %s", temp_dir);
    assert(shell.execute(command) == 0);
    assert(shell.execute("echo ONE > poc.txt") == 0);
    assert(shell.execute("echo TWO >> poc.txt") == 0);
    s_last_out[0] = '\0';
    assert(shell.execute("cat poc.txt") == 0);
    assert(strcmp(s_last_out, "ONE\nTWO\n") == 0);
    s_last_out[0] = '\0';
    assert(shell.execute("ls") == 0);
    assert(strstr(s_last_out, "poc.txt (8 bytes)") != nullptr);

    char transfer_path[256];
    char preserved_path[256];
    char empty_path[256];
    snprintf(transfer_path, sizeof(transfer_path), "%s/transfer.bin", temp_dir);
    snprintf(preserved_path, sizeof(preserved_path), "%s/preserved.bin", temp_dir);
    snprintf(empty_path, sizeof(empty_path), "%s/empty.bin", temp_dir);
    snprintf(command, sizeof(command), "hexwrite %s 4142", transfer_path);
    assert(shell.execute(command) == 0);
    snprintf(command, sizeof(command), "hexwrite -a %s 4344", transfer_path);
    assert(shell.execute(command) == 0);
    FILE *transfer = fopen(transfer_path, "rb");
    assert(transfer != nullptr);
    char transfer_data[4];
    assert(fread(transfer_data, 1, sizeof(transfer_data), transfer) == sizeof(transfer_data));
    assert(fclose(transfer) == 0);
    assert(memcmp(transfer_data, "ABCD", sizeof(transfer_data)) == 0);

    FILE *preserved = fopen(preserved_path, "wb");
    assert(preserved != nullptr);
    assert(fwrite("keep", 1, 4, preserved) == 4);
    assert(fclose(preserved) == 0);
    s_last_out[0] = '\0';
    snprintf(command, sizeof(command), "hexwrite %s 4g", preserved_path);
    assert(shell.execute(command) == 1);
    assert(strstr(s_last_out, "invalid hex data") != nullptr);
    preserved = fopen(preserved_path, "rb");
    assert(preserved != nullptr);
    char preserved_data[4];
    assert(fread(preserved_data, 1, sizeof(preserved_data), preserved) == sizeof(preserved_data));
    assert(fclose(preserved) == 0);
    assert(memcmp(preserved_data, "keep", sizeof(preserved_data)) == 0);

    snprintf(command, sizeof(command), "hexwrite %s --empty", empty_path);
    assert(shell.execute(command) == 0);
    struct stat empty_info;
    assert(stat(empty_path, &empty_info) == 0);
    assert(empty_info.st_size == 0);
    snprintf(command, sizeof(command), "rm %s", transfer_path);
    assert(shell.execute(command) == 0);
    snprintf(command, sizeof(command), "rm %s", preserved_path);
    assert(shell.execute(command) == 0);
    snprintf(command, sizeof(command), "rm %s", empty_path);
    assert(shell.execute(command) == 0);

    assert(shell.execute("mkdir held") == 0);
    shell.execute("if mkdir held; then echo WRONG > poc.txt; fi");
    s_last_out[0] = '\0';
    assert(shell.execute("cat poc.txt") == 0);
    assert(strcmp(s_last_out, "ONE\nTWO\n") == 0);
    assert(shell.execute("rmdir held") == 0);
    assert(shell.execute("rm poc.txt") == 0);
    FILE *source = fopen((std::string(temp_dir) + "/big.txt").c_str(), "wb");
    assert(source != nullptr);
    char payload[1000];
    memset(payload, 'a', sizeof(payload));
    assert(fwrite(payload, 1, sizeof(payload), source) == sizeof(payload));
    assert(fwrite(payload, 1, sizeof(payload), source) == sizeof(payload));
    assert(fclose(source) == 0);
    assert(shell.execute("cat big.txt > large.txt") == 0);
    struct stat file_info;
    assert(stat((std::string(temp_dir) + "/large.txt").c_str(), &file_info) == 0);
    assert(file_info.st_size == 2000);
    source = fopen((std::string(temp_dir) + "/big.txt").c_str(), "ab");
    assert(source != nullptr);
    for (unsigned i = 0; i < 68; ++i)
        assert(fwrite(payload, 1, sizeof(payload), source) == sizeof(payload));
    assert(fclose(source) == 0);
    s_last_out[0] = '\0';
    assert(shell.execute("cat big.txt > large.txt") == 1);
    assert(strstr(s_last_out, "buffer exhausted") != nullptr);
    assert(stat((std::string(temp_dir) + "/large.txt").c_str(), &file_info) == 0);
    assert(file_info.st_size == 2000);
    assert(shell.execute("rm big.txt") == 0);
    assert(shell.execute("rm large.txt") == 0);

    assert(shell.execute("mkdir Temp") == 0);
    for (int i = 0; i < 17; ++i) {
        snprintf(command, sizeof(command), "echo frame-%02d > frame-%02d.jpeg", i, i);
        assert(shell.execute(command) == 0);
    }
    assert(shell.execute("cp *.jpeg missing") == 1);
    assert(stat((std::string(temp_dir) + "/missing").c_str(), &file_info) != 0);
    assert(shell.execute("cp *.jpeg Temp") == 0);
    for (int i = 0; i < 17; ++i) {
        char expected[32];
        snprintf(expected, sizeof(expected), "frame-%02d\n", i);
        snprintf(command, sizeof(command), "cat Temp/frame-%02d.jpeg", i);
        s_last_out[0] = '\0';
        assert(shell.execute(command) == 0);
        assert(strcmp(s_last_out, expected) == 0);
        snprintf(command, sizeof(command), "rm Temp/frame-%02d.jpeg", i);
        assert(shell.execute(command) == 0);
    }
    assert(shell.execute("cp frame-00.jpeg .") == 1);
    assert(shell.execute("cp frame-00.jpeg renamed.jpeg") == 0);
    s_last_out[0] = '\0';
    assert(shell.execute("cat renamed.jpeg") == 0);
    assert(strcmp(s_last_out, "frame-00\n") == 0);
    assert(shell.execute("rm renamed.jpeg") == 0);
    for (int i = 17; i < MSH_MAX_ARGS - 1; ++i) {
        snprintf(command, sizeof(command), "echo extra > frame-%02d.jpeg", i);
        assert(shell.execute(command) == 0);
    }
    s_last_out[0] = '\0';
    assert(shell.execute("cp *.jpeg Temp") == 1);
    assert(strstr(s_last_out, "after wildcard expansion") != nullptr);
    assert(shell.execute("rmdir Temp") == 0);
    for (int i = 0; i < MSH_MAX_ARGS - 1; ++i) {
        snprintf(command, sizeof(command), "rm frame-%02d.jpeg", i);
        assert(shell.execute(command) == 0);
    }

    s_last_out[0] = '\0';
    assert(shell.execute("echo PIPE | cat") == 0);
    assert(strcmp(s_last_out, "PIPE\n") == 0);
    assert(shell.execute("cd /") == 0);
    assert(rmdir(temp_dir) == 0);

    printf("MaiaShell expression/control and storage command tests passed!\n");
    return 0;
}
