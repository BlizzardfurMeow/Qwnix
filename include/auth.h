#ifndef AUTH_H
#define AUTH_H

/* Qwnix multiuser support.
 *
 * Users live in /etc/passwd (one "name:uid:gid:home:passwordhash" line
 * per user; the password is an FNV-1a hash, 8 hex chars). The kernel
 * tracks a single current user (uid/gid/name); the filesystem enforces
 * owner/group/other rwx permissions against it: root (uid 0) bypasses
 * every check, everyone else is bound by the mode bits. `su` verifies
 * the password before switching; `whoami`/`id`/`users` report identity.
 * /etc/passwd itself is seeded mode 0600 so only root can read it. */

#define AUTH_MAX_USERS 8
#define AUTH_NAME_MAX  16
#define AUTH_HOME_MAX  64
#define AUTH_PASS_MAX  16        /* hash text: 8 hex chars + slack */

typedef struct {
    int  used;
    char name[AUTH_NAME_MAX];
    int  uid;
    int  gid;
    char home[AUTH_HOME_MAX];
    char pass[AUTH_PASS_MAX];   /* hashed password ("" = no password) */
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
 * Callers must verify the password first (auth_verify); on success the
 * caller should cd to the user's home directory. */
int  auth_switch(const char *name);

/* Password handling. auth_hash() writes an 8-hex-char FNV-1a hash of
 * `pw` into `out` (9 bytes incl. NUL). auth_verify() returns 1 when
 * `pw` matches the stored hash for `name`, 0 otherwise (unknown user
 * or no stored password never matches). */
void auth_hash(const char *pw, char *out);
int  auth_verify(const char *name, const char *pw);

#endif /* AUTH_H */