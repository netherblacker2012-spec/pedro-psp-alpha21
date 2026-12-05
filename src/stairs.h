/* Custom hitboxes for the fire escape in the alley (world coordinates, Flash px).
 * The original level data only has a thin slab at the bottom and one solid block in the middle,
 * so the stairs could not be climbed. These replace the block with platforms and stair bands.
 * Platforms have hatches where the stair flights pass through. */
#ifndef STAIRS_H
#define STAIRS_H
/* area where the level mask is ignored (the old rectangular block) */
#define ST_CLEAR_X0 770.0f
#define ST_CLEAR_X1 1050.0f
#define ST_CLEAR_Y0 225.0f
#define ST_CLEAR_Y1 410.0f
/* platform slabs: x0, y0, x1, y1 */
#define N_ST_RECT 5
static const float ST_RECT[N_ST_RECT][4] = {
    {776.0f,  66.0f,  915.0f,  78.0f},   /* top platform, left part */
    {1012.0f, 66.0f, 1045.0f,  78.0f},   /* top platform, right part (stairs arrive here) */
    {776.0f, 229.0f,  930.0f, 241.0f},   /* middle platform, left part */
    {1019.0f, 229.0f, 1045.0f, 241.0f},  /* middle platform, right part */
    {776.0f, 395.0f, 1045.0f, 407.0f},   /* lower platform */
};
/* stair flights as thin bands along the diagonal: x0,y0 (lower end), x1,y1 (upper end), thickness */
#define N_ST_FLIGHT 2
static const float ST_FLIGHT[N_ST_FLIGHT][5] = {
    {843.0f, 229.0f, 1012.0f,  66.0f, 14.0f},   /* middle -> top platform */
    {857.0f, 395.0f, 1019.0f, 229.0f, 14.0f},   /* lower -> middle platform */
};
#endif
