#include <iostream>
#include <cstdint>
#include <cmath>
#include <cstring>
#include "emulate.hh"
#include "3d.hh"
#include "layer.hh"

using namespace std;

typedef struct
{
	uint8_t r;
	uint8_t g;
	uint8_t b;
} dot_t;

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

#define FONT_WIDTH   6
#define FONT_HEIGHT  8
#define TEXT_HEIGHT 10  // 0~9 줄은 텍스트용
#define GLYPH_HEART 1
#define GLYPH_STAR  2

typedef struct {
    char ch;
    uint8_t bitmap[FONT_HEIGHT]; // 각 줄의 비트 (bit5 = x=0, bit0 = x=5)
} glyph_t;

/* 필요한 글자만 정의 (예시는 일부만, 나머지는 네가 채워 넣어도 됨) */
static const glyph_t font_table[] = {
    { ' ', { 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00 } },
    { '0', { 0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0x00 } },
    { '2', { 0x3E,0x63,0x03,0x0E,0x38,0x60,0x7F,0x00 } },
    { '5', { 0x7F,0x60,0x7E,0x03,0x03,0x63,0x3E,0x00 } },
    { 'C', { 0x1E,0x33,0x60,0x60,0x60,0x33,0x1E,0x00 } },
    { 'O', { 0x1E,0x33,0x33,0x33,0x33,0x33,0x1E,0x00 } },
    { 'S', { 0x3E,0x63,0x70,0x3C,0x0E,0x63,0x3E,0x00 } },
    { 'H', { 0x63,0x63,0x63,0x7F,0x63,0x63,0x63,0x00 } },
    { 'W', { 0x63,0x63,0x6B,0x6B,0x6B,0x7F,0x36,0x00 } },
    { 'M', { 0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00 } },
    { 'B', { 0x7E,0x63,0x63,0x7E,0x63,0x63,0x7E,0x00 } },
    { 'I', { 0x3E,0x0C,0x0C,0x0C,0x0C,0x0C,0x3E,0x00 } },
    { 'N', { 0x63,0x73,0x7B,0x6F,0x67,0x63,0x63,0x00 } },
    { 'A', { 0x1C,0x36,0x63,0x63,0x7F,0x63,0x63,0x00 } },
    { 'T', { 0x7F,0x49,0x08,0x08,0x08,0x08,0x1C,0x00 } },
    { '-', { 0x00,0x00,0x00,0x1C,0x1C,0x00,0x00,0x00 } },
    // ♥, ★는 네가 원하는 모양으로 정의하면 돼 (간단 예시)
    { GLYPH_HEART, { 0x00,0x36,0x7F,0x7F,0x7F,0x3E,0x1C,0x00 } },
    { GLYPH_STAR, { 0x00,0x30,0x78,0xFC,0x78,0x30,0x00,0x00 } },
};
static const int FONT_TABLE_SIZE = sizeof(font_table) / sizeof(font_table[0]);
static const glyph_t* find_glyph(char ch)
{
    for (int i = 0; i < FONT_TABLE_SIZE; i++)
    {
        if (font_table[i].ch == ch)
            return &font_table[i];
    }
    return NULL;
}
static const uint8_t SCROLL_TEXT[] = {
    'N','O','I','T','A','N','I','B','M','O','C',
    GLYPH_STAR,
    'W','O','H','S','-','O','C',
    '5','2','0','2',
    GLYPH_HEART,
    0
};

static const int SCROLL_TEXT_LEN = sizeof(SCROLL_TEXT) - 1; // null 제외
#define CHAR_SPACING 1   // 글자 사이 한 칸 비우기
static int get_text_total_width(void)
{
    return SCROLL_TEXT_LEN * (FONT_WIDTH + CHAR_SPACING);
}

static int get_text_pixel(uint8_t x, uint8_t y,
                          uint32_t t,
                          uint8_t *r, uint8_t *g, uint8_t *b)
{
    if (y >= FONT_HEIGHT)
        return 0;

    int total_w = get_text_total_width();

    // 파도랑 반대 방향으로 흐르게: x - scroll
    int scroll = (int)(t / 2);      // 속도 조절용
    int text_x = (int)x - scroll;   // ← 여기 부호가 포인트

    text_x %= total_w;
    if (text_x < 0) text_x += total_w;

    int cell_w = FONT_WIDTH + CHAR_SPACING;
    int char_index = text_x / cell_w;
    int x_in_char  = text_x % cell_w;

    if (x_in_char >= FONT_WIDTH)
        return 0; // 글자 사이 공백

    uint8_t ch = SCROLL_TEXT[char_index];
    const glyph_t *glyph = find_glyph(ch);
    if (!glyph) return 0;

    uint8_t line = glyph->bitmap[y]; // y번째 줄

    // MSB 기준. x=0 -> 0x80, x=1 -> 0x40, ...
		uint8_t bit_index = FONT_WIDTH - 1 - x_in_char;
    // uint8_t mask = (uint8_t)(0x80u >> x_in_char);
		uint8_t mask = 1u << x_in_char;
    int on = (line & mask) != 0;

    if (on)
    {
        // 글자 색 (조금 따뜻한 파스텔 톤)
        *r = 255;
        *g = 240;
        *b = 220;
        return 1;
    }
    return 0;
}

void overlay_text_row(uint8_t y, uint32_t t, row_t *row)
{
    if (y >= TEXT_HEIGHT)
        return;

    for (int x = 0; x < WIDTH; x++)
    {
        uint8_t tr, tg, tb;
        if (get_text_pixel(x, y, t, &tr, &tg, &tb))
        {
            // 텍스트 픽셀인 곳에 색 덮어쓰기
            row->r[x] = tr;
            row->g[x] = tg;
            row->b[x] = tb;

            // 만약 글자를 파도 위에도 반투명하게 얹고 싶다면,
            // 여기서 row 색과 tr/tg/tb를 섞는 블렌딩도 가능.
        }
    }
}

/* y: 현재 그릴 row (0 = top, HEIGHT-1 = bottom)
   t: 프레임 카운터(시간에 따라 증가시키면 파도가 움직임) */
void make_row_wave(uint8_t y, uint32_t t, row_t *row)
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
            uint8_t depth = (uint8_t)((float)y / (HEIGHT-1) * 40.0f);
            row->r[x] = (row->r[x] > depth) ? (row->r[x] - depth) : 0;
            row->g[x] = (row->g[x] > depth) ? (row->g[x] - depth) : 0;
            row->b[x] = (row->b[x] > depth) ? (row->b[x] - depth) : 0;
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
void make_row(uint8_t y, uint32_t t, row_t *row)
{
    // 1. 파도 + 무지개
    make_row_wave(y, t, row);

    // 2. 위쪽 일부는 텍스트 오버레이
    overlay_text_row(y, t, row);
}


int main(int argc, char** argv) {
	row_t rows[64];
	// row 제작 로직
	clearDisplay(rows);
	// draw_verticalline(rows, 10, {255, 255, 0});
	// draw_horizontalline(rows, 20, {0, 126, 255});
	// draw_point(rows, 1,1, {255, 255, 128});

	// cube
	// float ax=0, ay=0;
	// while(1)
	// {
	// 	clear_framebuffer();
	// 	render_cube_frame(ax, ay);
	// 	printFrame(fb);
	// 	ax+=0.04f;
	// 	ay+=0.04f;
	// }

	// layer
	layer_add_random();
	layer_add_random();
	layer_add_random();
	layer_add_random();
	layer_add_random();
	layer_add_random();
	layer_add_random();
	layer_add_random();
	layer_add_random();
	layer_add_random();
	layer_add_random();
	while(1)
	{
		layer_move();
		// for(int i=0; i<7;i++)
		// cout<<(int)layers[0].r[i]<<endl;
		for(int i=0;i<64;i++)
			printData(layer_capture_row(i));
		system("sleep 0.1");
	}

	// 프린트
	// row_t r;
	// for(int i=0;i < 64; i++)
	// {
	// 	// scan row
	// 	make_row(i, atoi(argv[1]), &r);
	// 	// transmit row
	// 	printData(r);
	// }
	return 0;
} 