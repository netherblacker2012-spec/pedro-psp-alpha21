#ifndef LEVEL_H
#define LEVEL_H
#define LV_X0 -3000.0f
#define LV_Y0 -200.0f
#define LV_W 3944
#define LV_H 775
#define LV_S 0.68f
#define LV_STRIDE 493
#define LV_TX 8
#define LV_TY 2
static const unsigned char LV_USED[LV_TY][LV_TX]={{1,1,1,1,1,1,1,1},{0,1,1,1,1,1,1,1}};
#define PLAYER_X -1782.35f
#define PLAYER_Y 355.85f
#define N_ENEMIES 11
static const float ENEMY_POS[N_ENEMIES][2]={{-1435.55f,710.45f},{-956.15f,710.45f},{-549.65f,710.45f},{-199.3f,710.45f},{779.95f,729.6f},{931.0f,509.55f},{1697.95f,730.2f},{1538.95f,730.2f},{1952.05f,614.45f},{2501.0f,560.45f},{180.05f,729.3f}};
#endif
