#ifndef RTC_H
#define RTC_H

/* Read the CMOS real-time clock (QEMU provides one automatically).
 * Fills in the calendar fields; returns 0 on success, -1 if the
 * RTC is not running or never updates. */
int rtc_read(int *year, int *month, int *day,
             int *hour, int *minute, int *second);

#endif /* RTC_H */