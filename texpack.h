#ifndef TEXPACK_H
#define TEXPACK_H

#include <stdint.h>

#define TEXPACK_MAX        32
#define TEXPACK_LABEL_MAX  40

void TexPack_Init(void);
int  TexPack_Register(const char *file, uint32_t fallback_color);
int  TexPack_Rescan(void);
int  TexPack_Refresh(void);
int  TexPack_Count(void);
int  TexPack_Current(void);
const char *TexPack_Label(int index);
int  TexPack_Select(int index);
int  TexPack_Step(int delta);

#endif
