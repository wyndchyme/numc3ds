#ifndef NUMC3DS_LIGHT_AUDIT_H
#define NUMC3DS_LIGHT_AUDIT_H

/* flags light reads under full skylight at/above the heightmap (overworld should be fully lit there)
   counts + one sample per report go to a "NuMC3DS light-audit" line w/ SD logging on */
void light_audit_check(const void *chunk, const int *position, unsigned sky);
void light_audit_report();

#endif
