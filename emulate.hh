#ifndef _EMUL_H_
#define _EMUL_H_

#ifndef _ROW_T_
#define _ROW_T_
typedef struct
{
	uint8_t r[64];
	uint8_t g[64];
	uint8_t b[64];
} row_t;
#endif

void printData(row_t rows);
void printFrame(row_t* rows);

#endif