#include <iostream>
#include <cstdint>
#include <cmath>
#include <cstring>

using namespace std;

typedef struct
{
	uint8_t r[64];
	uint8_t g[64];
	uint8_t b[64];
} row_t;

typedef struct
{
	uint8_t r;
	uint8_t g;
	uint8_t b;
} dot_t;

#include "emulate.hh"

void clearDisplay(row_t* rv)
{
	for(int i=0;i<64;i++) for(int j=0;j<64;j++) rv[i].r[j] = rv[i].g[j] = rv[i].b[j] = 0;
}

void draw_point(row_t *rv, int r, int c, dot_t col)
{
	rv[r].r[63-c] = col.r;
	rv[r].g[63-c] = col.g;
	rv[r].b[63-c] = col.b;
}

void draw_verticalline(row_t* rv, int c, dot_t col)
{
	for(int i = 0; i<64; i++) 
	{
		rv[i].r[63-c] = col.r;
		rv[i].g[63-c] = col.g;
		rv[i].b[63-c] = col.b;
	}
}

void draw_horizontalline(row_t* rv, int r, dot_t col)
{
	for(int i = 0; i<64; i++) 
	{
		rv[r].r[63-i] = col.r;
		rv[r].g[63-i] = col.g;
		rv[r].b[63-i] = col.b;
	}
}

#define WIDTH   64
#define HEIGHT  64

/* 기본 무지개 (쨍한 색) */
static void color_wheel(uint8_t pos, uint8_t *r, uint8_t *g, uint8_t *b)
{
    if (pos < 85)
    {
        *r = (uint8_t)(255 - pos * 3);
        *g = (uint8_t)(pos * 3);
        *b = 0;
    }
    else if (pos < 170)
    {
        pos -= 85;
        *r = 0;
        *g = (uint8_t)(255 - pos * 3);
        *b = (uint8_t)(pos * 3);
    }
    else
    {
        pos -= 170;
        *r = (uint8_t)(pos * 3);
        *g = 0;
        *b = (uint8_t)(255 - pos * 3);
    }
}

/* 대각선 + 파스텔 무지개
   - x, y, t에 따라 대각선 방향으로 무지개가 흐름
   - y가 작을수록(위쪽일수록) 더 많이 하얀색이 섞여서 파스텔톤 */
static void pastel_rainbow(uint8_t x, uint8_t y, uint32_t t,
                           uint8_t *out_r, uint8_t *out_g, uint8_t *out_b)
{
    uint8_t base_r, base_g, base_b;

    /* 무지개 위치: x, y, t를 섞어서 대각선 느낌 + 시간에 따라 흘러감
       64*4 = 256이므로 x*4 + y*4면 화면 전체에 딱 한 바퀴 */
    uint16_t idx = (uint16_t)x * 4u + (uint16_t)y * 4u + (uint16_t)(t & 0xFF);
    uint8_t wheel_pos = (uint8_t)idx;

    color_wheel(wheel_pos, &base_r, &base_g, &base_b);

    /* 파스텔화:
       - y=0일 때는 sat_n가 작아서(=채도가 낮아서) 흰색에 가깝고
       - y=HEIGHT-1일 때는 sat_n가 255에 가까워서 원래 색에 가까움 */
    // sat_n: 0~255 (대략 100~255 범위로 사용)
    uint16_t sat_n = 60u + (uint16_t)y * (140u) / (HEIGHT - 1); // 100~255

    uint16_t inv_sat_n = 255u - sat_n;

    // out = base * sat + white * (1 - sat)
    // white = 255
    uint16_t r16 = (uint16_t)base_r * sat_n + 255u * inv_sat_n;
    uint16_t g16 = (uint16_t)base_g * sat_n + 255u * inv_sat_n;
    uint16_t b16 = (uint16_t)base_b * sat_n + 255u * inv_sat_n;

    *out_r = (uint8_t)(r16 / 255u);
    *out_g = (uint8_t)(g16 / 255u);
    *out_b = (uint8_t)(b16 / 255u);
}

/* y: 현재 그릴 row (0 = top, HEIGHT-1 = bottom)
   t: 프레임 카운터(시간에 따라 증가시키면 파도가 움직임) */
void make_row(uint8_t y, uint32_t t, row_t *row)
{
    // 파도 파라미터
    const float wave_base   = HEIGHT * 0.6f;   // 파도의 “평균 높이”
    const float wave_amp    = HEIGHT * 0.18f;  // 파도 진폭
    const float wave_count  = 1.3f;            // 화면 안에 사인파 주기 개수
    const float phase_speed = 0.10f;           // 시간에 따른 위상 변화 속도

    float phase = (float)t * phase_speed;

    for (int x = 0; x < WIDTH; x++)
    {
        float nx      = (float)x / (float)WIDTH; // 0~1 정규화 x
        float angle   = nx * 2.0f * (float)M_PI * wave_count + phase;
        float wave_yf = wave_base + sinf(angle) * wave_amp;
        int   wave_y  = (int)(wave_yf + 0.5f);   // 반올림

        if (wave_y < 0)       wave_y = 0;
        if (wave_y >= HEIGHT) wave_y = HEIGHT - 1;

        if (y >= wave_y)
        {
            // 파도 아래: 파스텔 무지개
            pastel_rainbow((uint8_t)x, y, t,
                           &row->r[x], &row->g[x], &row->b[x]);

            // 필요하면 깊이에 따라 살짝 어둡게 (옵션)
            // uint8_t depth = (uint8_t)((float)y / (HEIGHT-1) * 40.0f);
            // row->r[x] = (row->r[x] > depth) ? (row->r[x] - depth) : 0;
            // row->g[x] = (row->g[x] > depth) ? (row->g[x] - depth) : 0;
            // row->b[x] = (row->b[x] > depth) ? (row->b[x] - depth) : 0;
        }
        else
        {
            // 파도 위쪽: 배경 (검정)
            row->r[x] = 0;
            row->g[x] = 0;
            row->b[x] = 0;
        }
    }
}

int main(int argc, char** argv) {
	row_t rows[64];
	// row 제작 로직
	// clearDisplay(rows);
	draw_verticalline(rows, 10, {255, 255, 0});
	draw_horizontalline(rows, 20, {0, 126, 255});
	draw_point(rows, 1,1, {255, 255, 128});

	// 프린트
	row_t r;
	for(int i=0;i < 64; i++)
	{
		// scan row
		make_row(i, atoi(argv[1]), &r);
		// transmit row
		printData(r);
	}
	return 0;
} 