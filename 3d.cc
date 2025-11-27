#include "3d.hh"
#include "emulate.hh"
#include <cmath>

row_t fb[SCREEN_H];   // frame buffer

//==================== 3D/2D 벡터 정의 ====================//

typedef struct {
    float x, y, z;
} vec3f_t;

typedef struct {
    int16_t x, y;  // screen 좌표
    float   z;     // 깊이(카메라 공간 z, painter용)
} vertex_proj_t;

//==================== 큐브 정점/면 정의 ====================//

// -1 ~ 1 범위의 정규화된 큐브
static const vec3f_t cube_vertices[8] = {
    {-1.0f, -1.0f, -1.0f},
    { 1.0f, -1.0f, -1.0f},
    { 1.0f,  1.0f, -1.0f},
    {-1.0f,  1.0f, -1.0f},

    {-1.0f, -1.0f,  1.0f},
    { 1.0f, -1.0f,  1.0f},
    { 1.0f,  1.0f,  1.0f},
    {-1.0f,  1.0f,  1.0f}
};

typedef struct {
    uint8_t idx[4];   // 면을 구성하는 정점 인덱스 4개
    uint8_t r, g, b;  // 면 색상
} face_t;

// 앞/뒤/좌/우/위/아래 6면
static const face_t cube_faces[6] = {
    {{0, 1, 2, 3}, 255,   0,   0}, // 앞면 - 빨강
    {{4, 5, 6, 7},   0, 255,   0}, // 뒷면 - 초록
    {{0, 3, 7, 4},   0,   0, 255}, // 왼쪽 - 파랑
    {{1, 2, 6, 5}, 255, 255,   0}, // 오른쪽 - 노랑
    {{3, 2, 6, 7},   0, 255, 255}, // 위 - 시안
    {{0, 1, 5, 4}, 255,   0, 255}  // 아래 - 마젠타
};

// 큐브 각 면의 노멀(모델 공간)
static const vec3f_t face_normals_model[6] = {
    { 0.0f,  0.0f, -1.0f}, // 앞
    { 0.0f,  0.0f,  1.0f}, // 뒤
    {-1.0f,  0.0f,  0.0f}, // 왼
    { 1.0f,  0.0f,  0.0f}, // 오
    { 0.0f,  1.0f,  0.0f}, // 위
    { 0.0f, -1.0f,  0.0f}, // 아래
};

//==================== 픽셀/프레임 버퍼 유틸 ====================//

void clear_framebuffer(void)
{
    for (int y = 0; y < SCREEN_H; y++) {
        for (int x = 0; x < SCREEN_W; x++) {
            fb[y].r[x] = 0;
            fb[y].g[x] = 0;
            fb[y].b[x] = 0;
        }
    }
}

static inline void put_pixel(int x, int y,
                             uint8_t r, uint8_t g, uint8_t b)
{
    if (x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H) return;
    fb[y].r[x] = r;
    fb[y].g[x] = g;
    fb[y].b[x] = b;
}

//==================== 삼각형 채우기 ====================//

typedef struct {
    int16_t x, y;
} vec2i_t;

static inline int edge_function(vec2i_t a, vec2i_t b, vec2i_t c)
{
    // (c - a) x (b - a)
    return (c.x - a.x) * (b.y - a.y) - (c.y - a.y) * (b.x - a.x);
}

static inline int min3(int a, int b, int c)
{
    int m = (a < b) ? a : b;
    return (m < c) ? m : c;
}

static inline int max3(int a, int b, int c)
{
    int m = (a > b) ? a : b;
    return (m > c) ? m : c;
}

static void fill_triangle(vec2i_t v0, vec2i_t v1, vec2i_t v2,
                          uint8_t r, uint8_t g, uint8_t b)
{
    int minX = min3(v0.x, v1.x, v2.x);
    int maxX = max3(v0.x, v1.x, v2.x);
    int minY = min3(v0.y, v1.y, v2.y);
    int maxY = max3(v0.y, v1.y, v2.y);

    if (minX < 0)        minX = 0;
    if (minY < 0)        minY = 0;
    if (maxX >= SCREEN_W) maxX = SCREEN_W - 1;
    if (maxY >= SCREEN_H) maxY = SCREEN_H - 1;

    int area = edge_function(v0, v1, v2);
    if (area == 0) return; // degenerate triangle

    for (int y = minY; y <= maxY; y++) {
        for (int x = minX; x <= maxX; x++) {
            vec2i_t p = { (int16_t)x, (int16_t)y };

            int w0 = edge_function(v1, v2, p);
            int w1 = edge_function(v2, v0, p);
            int w2 = edge_function(v0, v1, p);

            // 모두 같은 부호이면 inside
            if ((w0 >= 0 && w1 >= 0 && w2 >= 0) ||
                (w0 <= 0 && w1 <= 0 && w2 <= 0)) {
                put_pixel(x, y, r, g, b);
            }
        }
    }
}

// quad(4점 면)을 삼각형 2개로 나눠서 채우기
static void fill_face(const vertex_proj_t *proj,
                      const face_t *face,
                      uint8_t r, uint8_t g, uint8_t b)
{
    const vertex_proj_t *v0 = &proj[face->idx[0]];
    const vertex_proj_t *v1 = &proj[face->idx[1]];
    const vertex_proj_t *v2 = &proj[face->idx[2]];
    const vertex_proj_t *v3 = &proj[face->idx[3]];

    vec2i_t p0 = { v0->x, v0->y };
    vec2i_t p1 = { v1->x, v1->y };
    vec2i_t p2 = { v2->x, v2->y };
    vec2i_t p3 = { v3->x, v3->y };

    fill_triangle(p0, p1, p2, r, g, b);
    fill_triangle(p0, p2, p3, r, g, b);
}

//==================== 깊이 정렬(Painter) ====================//

typedef struct {
    uint8_t face_index;
    float   depth;  // 이 면의 평균 z
} face_order_t;

static void sort_faces_by_depth(face_order_t *order, int count)
{
    // 면 6개라 그냥 버블 정렬로 충분
    for (int i = 0; i < count - 1; i++) {
        for (int j = 0; j < count - 1 - i; j++) {
            // 더 먼(더 큰 z) 면을 앞쪽에 배치
            if (order[j].depth < order[j + 1].depth) {
                face_order_t tmp = order[j];
                order[j] = order[j + 1];
                order[j + 1] = tmp;
            }
        }
    }
}

//==================== 회전 + 투영 ====================//

void render_cube_frame(float angleX, float angleY)
{
    vertex_proj_t proj[8];

    // 회전행렬 요소 (Y -> X 순으로 회전)
    float cx = cosf(angleX);
    float sx = sinf(angleX);
    float cy = cosf(angleY);
    float sy = sinf(angleY);

    // 간단한 카메라/투영 세팅
    float camera_z = 3.5f;     // 카메라와 큐브 중심 거리 (앞으로 이동)
    float scale    = 33.0f;    // 화면 확대 배율

    for (int i = 0; i < 8; i++) {
        vec3f_t v = cube_vertices[i];

        // Y축 회전
        float x1 =  v.x * cy + v.z * sy;
        float z1 = -v.x * sy + v.z * cy;
        float y1 =  v.y;

        // X축 회전
        float y2 =  y1 * cx - z1 * sx;
        float z2 =  y1 * sx + z1 * cx;
        float x2 =  x1;

        // 카메라 기준으로 앞으로 이동 (z가 0 근처가 되지 않게 offset)
        float z_cam = z2 + camera_z;

        // 퍼스펙티브 투영
        float invz = 1.0f / z_cam;
        float xp = x2 * invz * scale;
        float yp = y2 * invz * scale;

        int16_t sx_i = (int16_t)(SCREEN_W  / 2 + xp);
        int16_t sy_i = (int16_t)(SCREEN_H / 2 - yp);

        proj[i].x = sx_i;
        proj[i].y = sy_i;
        proj[i].z = z_cam; // painter용 깊이
    }

    // 각 면의 평균 깊이 계산 후 정렬
    face_order_t order[6];
    for (int i = 0; i < 6; i++) {
        const face_t *f = &cube_faces[i];
        float zsum = 0.0f;
        for (int k = 0; k < 4; k++) {
            zsum += proj[f->idx[k]].z;
        }
        order[i].face_index = (uint8_t)i;
        order[i].depth      = zsum * 0.25f;
    }

		// 회전된 노멀 (카메라 공간)
		vec3f_t face_normals_cam[6];

		for (int i = 0; i < 6; i++) {
				vec3f_t n = face_normals_model[i];

				// Y축 회전
				float x1 =  n.x * cy + n.z * sy;
				float z1 = -n.x * sy + n.z * cy;
				float y1 =  n.y;

				// X축 회전
				float y2 =  y1 * cx - z1 * sx;
				float z2 =  y1 * sx + z1 * cx;
				float x2 =  x1;

				face_normals_cam[i].x = x2;
				face_normals_cam[i].y = y2;
				face_normals_cam[i].z = z2;
		}
		vec3f_t light_dir = { 0.3f, 0.7f, -1.0f }; // 약간 대각선에서 비추는 느낌
		// 정규화(한 번만)
		float len = sqrtf(light_dir.x*light_dir.x +
											light_dir.y*light_dir.y +
											light_dir.z*light_dir.z);
		light_dir.x /= len;
		light_dir.y /= len;
		light_dir.z /= len;

		uint8_t shaded_r[6], shaded_g[6], shaded_b[6];

		for (int i = 0; i < 6; i++) {
				vec3f_t n = face_normals_cam[i];

				// 노멀도 대충 정규화 (정확히 안해도 큐브라 큰 문제는 없음)
				float nlen = sqrtf(n.x*n.x + n.y*n.y + n.z*n.z);
				if (nlen > 0.0f) {
						n.x /= nlen;
						n.y /= nlen;
						n.z /= nlen;
				}

				// 조명 세기: n · L
				float intensity = n.x * light_dir.x +
													n.y * light_dir.y +
													n.z * light_dir.z;

				if (intensity < 0.0f) intensity = 0.0f;  // 뒤돌아선 면은 까맣게
				// 기본 밝기 0.3 + 최대 0.7까지
				float k = 0.3f + 0.7f * intensity;

				const face_t *f = &cube_faces[i];

				shaded_r[i] = (uint8_t)(f->r * k);
				shaded_g[i] = (uint8_t)(f->g * k);
				shaded_b[i] = (uint8_t)(f->b * k);
		}


    sort_faces_by_depth(order, 6);

    // 먼 면부터 차례대로 채우기
    for (int i = 0; i < 6; i++) {
			int idx = order[i].face_index;
			const face_t *f = &cube_faces[idx];
			fill_face(proj, f, shaded_r[idx],
                     shaded_g[idx],
                     shaded_b[idx]);
    }
}