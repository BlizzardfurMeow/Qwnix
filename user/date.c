/* date - print the current date/time from the RTC clock. */
#include "qwnix.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    char buf[64];
    if (sys_date(buf, (int)sizeof(buf)) != 0) {
        uerr("date", "", "RTC unavailable");
        return 1;
    }
    sys_write(1, buf, ulen(buf));
    sys_write(1, "\n", 1);
    return 0;
}