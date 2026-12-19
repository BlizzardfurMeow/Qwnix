struct Q {
    unsigned char b;
};

int main() {
    unsigned u;
    unsigned char c;
    struct Q q;
    char buf[40];
    int n;
    int fd;

    n = 0;
    u = 5;
    u = u - 20;
    if (u > 0) n += 1;

    u = -1;
    u = u >> 1;
    if (u == 2147483647) n += 2;

    c = 200;
    if (c == 200) n += 4;

    q.b = 250;
    if (q.b == 250) n += 8;

    sprintf(buf, "u=%d n=%d\n", u, n);

    fd = sys_open("/tmp/cc_u.txt", 1 | 0x400);
    sys_write(fd, buf, strlen(buf));
    sys_close(fd);
    return 0;
}