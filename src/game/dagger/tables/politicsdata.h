#ifndef GFALL_POLITICSDATA_H
#define GFALL_POLITICSDATA_H

/*
 * Tables of faction_politics_update and region_flag_set that FALL.EXE keeps in code and data (docs: world-economy-politics.md).
 * region_neighbours is FALL.EXE's 0x1B5C68 file offset (0x17C668 in memory): 11 region numbers a region, REGION_NEIGHBOUR_END (62) ending a short row and the zeros after it padding
 * (the original reads the zero padding as region 0, so any region with a short row borders region 0; faction_regions_border here takes a 0 only when region 0's own row lists the region, and
 * stops at the end mark).
 */
#define REGION_NEIGHBOURS 11
#define REGION_NEIGHBOUR_END 62
static const unsigned char g_region_neighbours[62][REGION_NEIGHBOURS] = {
    {44, 45, 47, 21, 56, 48, 49, 2, 55, 12, 57},
    {1, 49, 55, 12, 54, 53, 52, 50, 23, 10, 0},
    {22, 40, 39, 17, 38, 37, 10, 0, 0, 0, 0},
    {6, 37, 36, 35, 34, 24, 51, 23, 2, 0, 0},
    {1, 55, 2, 0, 0, 0, 0, 0, 0, 0, 0},
    {24, 53, 58, 51, 0, 0, 0, 0, 0, 0, 0},
    {39, 6, 38, 36, 35, 34, 27, 24, 58, 0, 0},
    {20, 59, 19, 43, 61, 0, 0, 0, 0, 0, 0},
    {18, 59, 60, 33, 61, 0, 0, 0, 0, 0, 0},
    {18, 59, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {47, 1, 56, 48, 62, 0, 0, 0, 0, 0, 0},
    {43, 42, 40, 6, 0, 0, 0, 0, 0, 0, 0},
    {2, 50, 52, 51, 10, 0, 0, 0, 0, 0, 0},
    {16, 58, 17, 27, 34, 10, 53, 51, 0, 0, 0},
    {17, 34, 24, 0, 0, 0, 0, 0, 0, 0, 0},
    {60, 19, 61, 41, 0, 0, 0, 0, 0, 0, 0},
    {10, 35, 17, 27, 24, 0, 0, 0, 0, 0, 0},
    {10, 36, 17, 34, 0, 0, 0, 0, 0, 0, 0},
    {10, 37, 38, 17, 35, 0, 0, 0, 0, 0, 0},
    {10, 6, 38, 36, 0, 0, 0, 0, 0, 0, 0},
    {37, 6, 17, 36, 0, 0, 0, 0, 0, 0, 0},
    {41, 40, 6, 17, 0, 0, 0, 0, 0, 0, 0},
    {22, 42, 41, 39, 6, 0, 0, 0, 0, 0, 0},
    {33, 61, 42, 40, 39, 0, 0, 0, 0, 0, 0},
    {22, 43, 61, 41, 40, 0, 0, 0, 0, 0, 0},
    {18, 61, 42, 22, 0, 0, 0, 0, 0, 0, 0},
    {45, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {44, 46, 47, 1, 0, 0, 0, 0, 0, 0, 0},
    {45, 47, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {46, 45, 1, 21, 0, 0, 0, 0, 0, 0, 0},
    {21, 56, 1, 49, 62, 0, 0, 0, 0, 0, 0},
    {48, 1, 2, 62, 0, 0, 0, 0, 0, 0, 0},
    {2, 52, 23, 0, 0, 0, 0, 0, 0, 0, 0},
    {10, 23, 52, 53, 16, 24, 0, 0, 0, 0, 0},
    {23, 50, 2, 53, 51, 0, 0, 0, 0, 0, 0},
    {51, 52, 2, 16, 58, 24, 0, 0, 0, 0, 0},
    {2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 12, 2, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 21, 48, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {24, 17, 16, 53, 0, 0, 0, 0, 0, 0, 0},
    {18, 19, 60, 20, 0, 0, 0, 0, 0, 0, 0},
    {33, 19, 59, 0, 0, 0, 0, 0, 0, 0, 0},
    {18, 19, 33, 41, 42, 43, 0, 0, 0, 0, 0},
    {21, 48, 49, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};
/*
 * D_0017C912: the temple order of a region (faction id, 0 for none): whose power its plague and persecution move, and whose god a quest's %god names outside a temple. The
 * original's entry for region 17 is 8, a Daedra prince (Hermaeus Mora, the only entry that is no temple order: a slip); it is 0 here, so Daggerfall's plague moves no temple.
 * %god in that region is Kynareth's on the user's word (politics_region_temple, politics.h).
 */
static const short g_temple_by_region[62] = {
106, 82, 0, 0, 0, 98, 0, 0, 0, 92, 0, 106, 0, 0, 0, 84, 36, 0, 84, 88, 82, 88, 98, 92, 0, 0, 82, 0, 0, 0, 0, 0, 88, 94, 36, 94, 106, 84, 106, 106, 88, 98, 82, 98, 84, 94, 36, 88, 94, 36, 98, 84, 106, 88, 106, 88, 92, 84, 98, 88, 82, 94
};
/* region_event_flag_groups (0x178E58): the group of each of the 29 region flags; a flag set clears the others of its group. */
static const unsigned char g_flag_group[29] = { 0,0,0,0, 1,1,1, 2,2,2, 6, 7, 8, 9, 3,3,3,3, 10, 4,4, 11, 12, 13, 5,5, 0,0,0 };
/* The countdown ranges of the flags (0x178EAF): written when a flag is set and read by nothing, kept for the save as the original has them. */
static const unsigned char g_flag_duration[29][2] = {
    {5,10},{5,10},{5,10},{5,10},{5,30},{5,30},{5,30},{5,30},{5,30},{5,30},{5,10},{1,10},{10,100},{10,20},{1,20},{1,1},{1,1},{1,1},{10,100},{10,20},{10,20},{1,1},{1,1},{1,1},{5,30},{1,1},{0,0},{0,0},{0,0}
};
#endif
