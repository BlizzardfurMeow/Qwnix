#include "auth.h"
#include "fs.h"
#include "string.h"

/* Current identity. Defaults to root before auth_init() runs (the
 * filesystem format phase creates everything as root anyway). */
static auth_user_t users[AUTH_MAX_USERS];
static int cur_uid = 0;
static int cur_gid = 0;
static char cur_name[AUTH_NAME_MAX] = "root";

int auth_current_uid(void) { return cur_uid; }
int auth_current_gid(void) { return cur_gid; }
const char *auth_current_name(void) { return cur_name; }

static void auth_add(const char *name, int uid, int gid, const char *home,
                     const char *pass)
{
    for (int i = 0; i < AUTH_MAX_USERS; i++) {
        if (users[i].used)
            continue;
        users[i].used = 1;
        strncpy(users[i].name, name, AUTH_NAME_MAX - 1);
        users[i].name[AUTH_NAME_MAX - 1] = 0;
        users[i].uid = uid;
        users[i].gid = gid;
        strncpy(users[i].home, home ? home : "/", AUTH_HOME_MAX - 1);
        users[i].home[AUTH_HOME_MAX - 1] = 0;
        strncpy(users[i].pass, pass ? pass : "", AUTH_PASS_MAX - 1);
        users[i].pass[AUTH_PASS_MAX - 1] = 0;
        return;
    }
}

void auth_hash(const char *pw, char *out)
{
    /* FNV-1a, 32-bit: small, fast, good enough for a toy OS. Not
     * cryptographic - the README documents this simplification. */
    uint32_t h = 2166136261u;
    for (const char *p = pw; *p; p++) {
        h ^= (uint8_t)*p;
        h *= 16777619u;
    }
    static const char hex[] = "0123456789abcdef";
    for (int i = 7; i >= 0; i--) {
        out[i] = hex[h & 0xF];
        h >>= 4;
    }
    out[8] = 0;
}

int auth_verify(const char *name, const char *pw)
{
    const auth_user_t *u = auth_lookup_name(name);
    if (!u || u->pass[0] == 0 || !pw)
        return 0;
    char h[AUTH_PASS_MAX];
    auth_hash(pw, h);
    return strcmp(h, u->pass) == 0;
}

static int auth_atoi(const char *s)
{
    int v = 0;
    int neg = 0;
    if (*s == '-') { neg = 1; s++; }
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s - '0');
        s++;
    }
    return neg ? -v : v;
}

void auth_init(void)
{
    memset(users, 0, sizeof(users));

    int pf = fs_resolve("/etc/passwd", 0);
    if (pf <= 0) {
        /* No passwd file: single root user. */
        auth_add("root", 0, 0, "/root", "");
        return;
    }

    static char buf[512];
    int n = fs_read_file(pf, buf, (int)sizeof(buf) - 1);
    if (n <= 0) {
        auth_add("root", 0, 0, "/root", "");
        return;
    }
    buf[n] = 0;

    /* Lines of "name:uid:gid:home:passwordhash"; tolerate blank lines
     * and malformed trailing fields. A missing password field means no
     * password is set, which never verifies. */
    char *p = buf;
    while (*p) {
        char *nl = strchr(p, '\n');
        if (nl)
            *nl = 0;

        char *field[5];
        int f = 0;
        char *c = p;
        while (f < 5 && *c) {
            field[f++] = c;
            c = strchr(c, ':');
            if (!c)
                break;
            *c = 0;
            c++;
        }
        if (f >= 3 && field[0][0])
            auth_add(field[0], auth_atoi(field[1]), auth_atoi(field[2]),
                     (f >= 4 && field[3][0]) ? field[3] : "/",
                     (f >= 5) ? field[4] : "");

        if (!nl)
            break;
        p = nl + 1;
    }

    if (auth_user_count() == 0)
        auth_add("root", 0, 0, "/root", "");
}

const auth_user_t *auth_lookup_name(const char *name)
{
    for (int i = 0; i < AUTH_MAX_USERS; i++)
        if (users[i].used && strcmp(users[i].name, name) == 0)
            return &users[i];
    return (const auth_user_t *)0;
}

const auth_user_t *auth_lookup_uid(int uid)
{
    for (int i = 0; i < AUTH_MAX_USERS; i++)
        if (users[i].used && users[i].uid == uid)
            return &users[i];
    return (const auth_user_t *)0;
}

int auth_user_count(void)
{
    int n = 0;
    for (int i = 0; i < AUTH_MAX_USERS; i++)
        if (users[i].used)
            n++;
    return n;
}

const auth_user_t *auth_user_at(int i)
{
    int n = 0;
    for (int k = 0; k < AUTH_MAX_USERS; k++) {
        if (!users[k].used)
            continue;
        if (n == i)
            return &users[k];
        n++;
    }
    return (const auth_user_t *)0;
}

int auth_switch(const char *name)
{
    const auth_user_t *u = auth_lookup_name(name);
    if (!u)
        return -1;
    cur_uid = u->uid;
    cur_gid = u->gid;
    strncpy(cur_name, u->name, AUTH_NAME_MAX - 1);
    cur_name[AUTH_NAME_MAX - 1] = 0;
    return 0;
}

void auth_seed_passwd(int etc_dir)
{
    /* Default accounts with known demo passwords (root/"root",
     * user/"user"), stored as FNV-1a hashes. */
    char hr[AUTH_PASS_MAX], hu[AUTH_PASS_MAX];
    auth_hash("root", hr);
    auth_hash("user", hu);

    char pw[128];
    int len = 0;
    const char *fmt1 = "root:0:0:/root:";
    const char *fmt2 = "user:1000:1000:/home/user:";
    for (const char *f = fmt1; *f; f++)
        pw[len++] = *f;
    for (const char *f = hr; *f; f++)
        pw[len++] = *f;
    pw[len++] = '\n';
    for (const char *f = fmt2; *f; f++)
        pw[len++] = *f;
    for (const char *f = hu; *f; f++)
        pw[len++] = *f;
    pw[len++] = '\n';
    pw[len] = 0;

    int f = fs_create_file(etc_dir, "passwd");
    if (f > 0) {
        fs_write_file(f, pw, len, 0);
        fs_set_mode(f, 0600);      /* only root may read passwords */
    }
}