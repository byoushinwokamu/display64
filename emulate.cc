#include <iostream>
#include <cstdint>

using namespace std;

typedef struct
{
	uint8_t r[64];
	uint8_t g[64];
	uint8_t b[64];
} row_t;

void printPixel(int r, int g, int b) {
    // 배경색을 RGB로 설정 (48;2;R;G;B)
    std::cout << "\x1b[48;2;" 
              << r << ";" << g << ";" << b << "m"
              << "  "   // 두 칸짜리 픽셀
              << "\x1b[0m"; // 리셋
}

void printData(row_t rows)
{
	for(int j=63;j>0;j--)
	{
		printPixel(rows.r[j], rows.g[j], rows.b[j]);
	}
	cout<<endl;
}