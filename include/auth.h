#ifndef AUTH_H
#define AUTH_H

/* Qwnix multiuser support.
 *
 * Users live in /etc/passwd (one "name:uid:gid:home" line per user).
 * The kernel tracks a single current user (uid/gid/name); the
 * filesystem enforces write permissions against it: root (uid 0) may
 * write anywhere, any other user may only write inside directories
 * they own and files they own. Reads are unrestricted (a simplification
 * documented in the README). `su` switches users; `whoami`/`id`/`users`
 * report identity. */

#define AUTH_MAX_USERS 8
#define AUTH_NAME_MAX  16
#define AUTH_HOME_MAX  64

typedef struct {
    int  used;
    char name[AUTH_NAME_MAX];
    int  uid;
    int  gid;
    char home[AUTH_HOME_MAX];
} auth_user_t;

/* --- lifecycle --- */
void auth_init(void);          /* parse /etc/passwd (call after fs_init) */

/* Seed /etc/passwd with the default users; called by fs_format(). */
void auth_seed_passwd(int etc_dir);

/* --- identity --- */
int  auth_current_uid(void);
int  auth_current_gid(void);
const char *auth_current_name(void);

const auth_user_t *auth_lookup_name(const char *name);
const auth_user_t *auth_lookup_uid(int uid);
int  auth_user_count(void);
const auth_user_t *auth_user_at(int i);

/* Switch to user `name` (su). Returns 0 on success, -1 when unknown.
 * On success the caller should cd to the user's home directory. */
int  auth_switch(const char *name);

#endif /* AUTH_H */