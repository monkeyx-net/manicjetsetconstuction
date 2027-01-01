#define B_LEVEL   1
#define B_NPC     2
#define B_WILLY   4

#define TILE2PIXEL(t)   (((t & 992) << 6) | ((t & 31) << 3))
#define YALIGN(y)       (4 | ((y & 4) >> 1) | (y & 2) | ((y & 1) << 1))

void video_draw_sprite(int, u16 *);
void video_draw_npc(int, u16 *);
int video_draw_miner(int, u16 *);
void video_draw_tile(int, u8 *);
void video_draw_arrow(int, int);
void video_draw_rope_seg(int);
int video_get_pixel(int);
