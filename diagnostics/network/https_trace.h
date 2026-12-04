#ifndef NUMC3DS_HTTPS_TRACE_H
#define NUMC3DS_HTTPS_TRACE_H

enum DiagnosticHttpsStreamOperation { DIAGNOSTIC_HTTPS_OPEN, DIAGNOSTIC_HTTPS_READ, DIAGNOSTIC_HTTPS_WRITE };

void diagnostic_https_stream_failure(DiagnosticHttpsStreamOperation operation, int socket, int result, int error);

#endif
