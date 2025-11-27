#include <iostream>
#include <cstdint>
#include <cstdlib>

#include "emulate.hh"

using namespace std;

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

void printFrame(row_t* rows)
{
	for(int i=0;i<64;i++)
		printData(rows[i]);
	system("sleep 0.1");
}