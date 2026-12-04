#ifndef NUMC3DS_DIAGNOSTIC_SD_WRITER_H
#define NUMC3DS_DIAGNOSTIC_SD_WRITER_H

int sd_writer_signal_create();
void sd_writer_signal_close();
int sd_writer_signal_wait();
void sd_writer_signal_wake();
void sd_writer_sleep(long long nanoseconds);

#endif
