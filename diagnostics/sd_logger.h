#ifndef NUMC3DS_SD_LOGGER_H
#define NUMC3DS_SD_LOGGER_H

int sd_logger_enabled();
unsigned sd_logger_generation();
void sd_logger_set_enabled(int enabled);
void sd_logger_init();
int sd_logger_busy();
void sd_logger_flush();
void sd_logger_request_flush();
/* waits for the first flushed record, then describes the SD path or initialization failure */
void sd_logger_status_text(char *text, unsigned capacity);

#endif
