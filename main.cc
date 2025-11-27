#include <iostream>
#include <cstdint>

using namespace std;

#define BIT_R "\x1b[48;2;255;0;0m  \x1b[0m"
#define BIT_G "\x1b[48;2;0;255;0m  \x1b[0m"
#define BIT_B "\x1b[48;2;0;0;255m  \x1b[0m"

#define BIT_C "\x1b[48;2;0;255;255m  \x1b[0m"
#define BIT_M "\x1b[48;2;255;0;255m  \x1b[0m"
#define BIT_Y "\x1b[48;2;255;255;0m  \x1b[0m"

#define BIT_W "\x1b[48;2;255;255;255m  \x1b[0m"
#define BIT_K "\x1b[48;2;0;0;0m  \x1b[0m"

typedef struct
{
	uint8_t r[64];
	uint8_t g[64];
	uint8_t b[64];
} row;

void printPixel(int r, int g, int b) {
    // 배경색을 RGB로 설정 (48;2;R;G;B)
    std::cout << "\x1b[48;2;" 
              << r << ";" << g << ";" << b << "m"
              << "  "   // 두 칸짜리 픽셀
              << "\x1b[0m"; // 리셋
}

int main() {
	row rows[64];
	for(int i=0;i<64;i++)
	{
		for(int j=63; j>=0;j--)
		printPixel(rows[i].r[j], rows[i].g[j], rows[i].b[j]);
		cout<<endl;
	}
	return 0;
} 