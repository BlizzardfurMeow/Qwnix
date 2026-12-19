struct P {
    int x;
    char c;
};

int main() {
    struct P p;
    char buf[32];
    int n;
    int fd;

    p.x = 40;
    p.c = 'A';
    p.x = p.x + 2;

    n = strlen("hello");
    if (strcmp("abc", "abd") < 0) n = 1;
    if (strncmp("hello", "hallo", 2) == 0) n += 10;

    sprintf(buf, "x=%d c=%c n=%d\n", p.x, p.c, n);
    strcat(buf, "ok\n");

    fd = sys_open("/tmp/cc_lib.txt", 1 | 0x400);
    sys_write(fd, buf, strlen(buf));
    sys_close(fd);
    return 0;
}