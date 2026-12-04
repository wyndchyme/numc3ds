#ifndef NUMC3DS_COMMAND_REGION_H
#define NUMC3DS_COMMAND_REGION_H

struct CommandRegion {
    int minimum[3];
    int maximum[3];
    int volume;
};

int command_region_from_bounds(const int first[3], const int second[3], int limit, CommandRegion *out);
int command_region_destination(const CommandRegion *region, const int destination[3], int maximum[3]);

#endif
